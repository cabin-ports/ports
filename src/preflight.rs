//! Local preflight, the gate in front of any remote mutation:
//! materialize every conversion, publish it into a temporary file
//! registry in publication order, and build every port *from that
//! registry* through a generated probe package, so the build consumes
//! the registry artifact rather than the scratch tree it was packaged
//! from.  A probe's source is the port's committed consumer test, or an
//! empty `main`.  A port's `executable` targets, which no probe links,
//! are built by `cabin install` from the same registry.  A dry-run
//! also runs every probe, and builds and runs the port's probe
//! packages, the directories of its `tests/` that hold a manifest.  A
//! plan builds no probe package and runs nothing: a probe package can
//! have a build script of its own, and nothing of `tests/` runs outside
//! a dry-run.  An upload builds none: a build can run a port's build
//! script, which must not happen beside the upload job's OIDC token.

use std::fmt;
use std::fs;
use std::io::{self, Write as _};
use std::num::NonZeroUsize;
use std::path::{Path, PathBuf};
use std::process::{Command, ExitStatus};
use std::sync::{Mutex, MutexGuard, PoisonError, mpsc};
use std::thread;
use std::time::{Duration, Instant};

use anyhow::{Context, Result, bail};
use cabin_core::{ConditionContext, Dependency, DependencyKind, DependencySource, TargetPlatform};
use cabin_publish::{RegistryPublishWorkflow, upstream};

use crate::plan::PortConversion;

/// Preflight inputs.
#[derive(Debug)]
pub struct PreflightRequest<'a> {
    /// Publication-ordered conversions from [`crate::plan`].
    pub conversions: &'a [PortConversion],
    /// Cabin cache root; upstream archives are cached under
    /// `<cache>/ports`.
    pub cache_dir: &'a Path,
    /// Scratch root.  The preflight owns (and clears) exactly the
    /// `run/` directory beneath it.
    pub work_dir: &'a Path,
    /// `cabin` binary used for the preflight builds.
    pub cabin: &'a Path,
    pub probes: Probes,
}

/// What the preflight does with each staged port's probe.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Probes {
    /// Nothing: the port is only staged, and no `cabin` process starts.
    Skip,
    Build,
    /// Build, then run.
    Run,
}

/// Where the preflight left its outputs.
#[derive(Debug)]
pub struct PreflightReport {
    /// Temporary file registry holding every published package.
    pub registry_dir: PathBuf,
    /// Scratch package directory per port, in publication order
    /// (parallel to the request's `conversions`).
    pub package_dirs: Vec<PathBuf>,
    /// The staged archive's checksum per port (`sha256:<hex>`),
    /// parallel to `package_dirs`: the bytes an upload of that
    /// directory sends.
    pub checksums: Vec<String>,
}

/// Run the full local preflight.  This thread stages each conversion
/// in publication order and hands it to a pool of one probe worker per
/// CPU, which builds (and, with [`Probes::Run`], runs) its probe as soon
/// as the port is staged: its dependencies are staged before it.  A
/// newer version staged meanwhile may also satisfy one; the probe then
/// resolves it, as a consumer of the published registry would.  With
/// [`Probes::Skip`] the pool is empty.
///
/// # Errors
/// Returns the failure of the earliest failing port in publication
/// order, staging or probe.  Work past the earliest failure seen so far
/// is skipped; work before it always finishes.
#[allow(clippy::too_many_lines)] // one stager feeding one probe pool through shared failure state
pub fn preflight(request: &PreflightRequest<'_>) -> Result<PreflightReport> {
    // A reused work dir must not trip the file registry's
    // duplicate-version guard or leak a previous run's packages.
    let run_dir = request.work_dir.join("run");
    if run_dir.exists() {
        fs::remove_dir_all(&run_dir).with_context(|| format!("clearing {}", run_dir.display()))?;
    }
    let registry_dir = run_dir.join("registry");
    let sources_dir = run_dir.join("src");
    let ports_cache = request.cache_dir.join("ports");
    let started = Instant::now();
    let workers = match request.probes {
        Probes::Skip => 0,
        Probes::Build | Probes::Run => thread::available_parallelism().map_or(1, NonZeroUsize::get),
    };
    println!(
        "preflight: staging into {} with {workers} probe workers",
        registry_dir.display()
    );

    // The earliest failing port in publication order, and its error.
    let failure: Mutex<Option<(usize, anyhow::Error)>> = Mutex::new(None);
    let failed_before = |index| {
        lock(&failure)
            .as_ref()
            .is_some_and(|(first, _)| *first < index)
    };
    let fail = |index, err| {
        let mut failure = lock(&failure);
        if failure.as_ref().is_none_or(|(first, _)| index < *first) {
            *failure = Some((index, err));
        }
    };
    let timings = Mutex::new(vec![PortTimings::default(); request.conversions.len()]);
    let (queue, inbox) = mpsc::channel::<usize>();
    let inbox = Mutex::new(inbox);

    let staged: Vec<(PathBuf, String)> = thread::scope(|scope| {
        // Owned by this closure, so leaving it - by any path - closes
        // the queue and lets the workers drain and exit.
        let queue = queue;
        let (failed_before, timings, fail, inbox) = (&failed_before, &timings, &fail, &inbox);
        let (run_dir, registry_dir) = (&run_dir, &registry_dir);
        for worker in 0..workers {
            // Concurrent Cabin processes must not share a source
            // cache: one extracting a package can remove the tree
            // another is still adopting.
            let cache_dir = run_dir.join("cache").join(worker.to_string());
            scope.spawn(move || {
                loop {
                    let next = lock(inbox).recv();
                    let Ok(index) = next else { break };
                    if failed_before(index) {
                        continue;
                    }
                    let conversion = &request.conversions[index];
                    match build_probe_against_registry(
                        request,
                        conversion,
                        run_dir,
                        registry_dir,
                        &cache_dir,
                    ) {
                        Ok((build, run)) => {
                            let timing = &mut lock(timings)[index];
                            timing.build = build;
                            timing.run = run;
                        }
                        Err(err) => fail(index, err),
                    }
                }
            });
        }

        let mut staged = Vec::with_capacity(request.conversions.len());
        for (index, conversion) in request.conversions.iter().enumerate() {
            if failed_before(index) {
                break;
            }
            match stage(conversion, &ports_cache, &sources_dir, registry_dir) {
                Ok((package_dir, report, timing)) => {
                    for warning in &report.warnings {
                        eprintln!("warning: {warning}");
                    }
                    println!(
                        "preflight: staged {} {} ({timing})",
                        conversion.scoped_name.as_str(),
                        conversion.published_version
                    );
                    lock(timings)[index] = timing;
                    staged.push((package_dir, report.checksum.to_string()));
                    // Cannot fail: `inbox` outlives the scope.
                    let _ = queue.send(index);
                }
                Err(err) => {
                    fail(index, err);
                    break;
                }
            }
        }
        staged
    });
    let (package_dirs, checksums) = staged.into_iter().unzip();

    if let Some((_, err)) = failure.into_inner().unwrap_or_else(PoisonError::into_inner) {
        return Err(err);
    }
    report_timings(
        request.conversions,
        &timings.into_inner().unwrap_or_else(PoisonError::into_inner),
        started.elapsed(),
    );
    Ok(PreflightReport {
        registry_dir,
        package_dirs,
        checksums,
    })
}

/// A worker that panicked while holding a lock already fails the
/// whole preflight when the scope rejoins it, so a poisoned lock's
/// data is still fine to read.
fn lock<T>(mutex: &Mutex<T>) -> MutexGuard<'_, T> {
    mutex.lock().unwrap_or_else(PoisonError::into_inner)
}

/// Wall time each preflight phase took for one port.
#[derive(Debug, Clone, Copy, Default)]
struct PortTimings {
    /// Cached-archive verification, or the download on a miss.
    fetch: Duration,
    /// Extraction, `strip-prefix`, copy steps, and patches.
    materialize: Duration,
    /// Packaging and the file-registry write.
    publish: Duration,
    /// Every `cabin build`, and the `cabin install`.
    build: Duration,
    /// The probe's `cabin run`s (dry-run only).
    run: Duration,
}

impl PortTimings {
    fn total(&self) -> Duration {
        self.fetch + self.materialize + self.publish + self.build + self.run
    }
}

impl fmt::Display for PortTimings {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        let phases = [
            ("fetch", self.fetch),
            ("materialize", self.materialize),
            ("publish", self.publish),
            ("build", self.build),
            ("run", self.run),
        ];
        let mut sep = "";
        for (name, duration) in phases {
            if !duration.is_zero() {
                write!(f, "{sep}{name} {:.2}s", duration.as_secs_f64())?;
                sep = ", ";
            }
        }
        Ok(())
    }
}

/// Print the wall time, each phase summed over every port, and the
/// slowest ports - where the next preflight speedup has to come from.
fn report_timings(conversions: &[PortConversion], timings: &[PortTimings], elapsed: Duration) {
    let summed = timings
        .iter()
        .fold(PortTimings::default(), |sum, timing| PortTimings {
            fetch: sum.fetch + timing.fetch,
            materialize: sum.materialize + timing.materialize,
            publish: sum.publish + timing.publish,
            build: sum.build + timing.build,
            run: sum.run + timing.run,
        });
    println!(
        "preflight: {} ports in {:.1}s; summed over ports: {summed}",
        conversions.len(),
        elapsed.as_secs_f64()
    );
    let mut slowest: Vec<(&PortConversion, &PortTimings)> =
        conversions.iter().zip(timings).collect();
    slowest.sort_by_key(|(_, timing)| std::cmp::Reverse(timing.total()));
    println!("preflight: slowest ports:");
    for (conversion, timing) in slowest.into_iter().take(10) {
        println!(
            "preflight:   {} {}: {timing}",
            conversion.scoped_name.as_str(),
            conversion.published_version
        );
    }
}

/// Materialize one conversion through Cabin's shared staging step
/// (`cabin_publish::upstream`), which Cabin's own `cabin-ports/*`
/// fixtures also use, and publish it into the file registry.
fn stage(
    conversion: &PortConversion,
    ports_cache: &Path,
    sources_dir: &Path,
    registry_dir: &Path,
) -> Result<(PathBuf, cabin_publish::RegistryPublishReport, PortTimings)> {
    let package = upstream::UpstreamPackage {
        name: &conversion.scoped_name,
        version: &conversion.published_version,
        upstream: &conversion.upstream,
        committed_dir: &conversion.committed_dir,
        manifest: &conversion.manifest,
    };
    let started = Instant::now();
    let archive = retry_download(DOWNLOAD_RETRY_PAUSE, || {
        upstream::resolve_archive(
            &package,
            ports_cache,
            upstream::ArchiveFetch::CacheOrDownload,
        )
    })?;
    let fetched = started.elapsed();
    let package_dir = sources_dir
        .join(conversion.scoped_name.base_name())
        .join(conversion.published_version.to_string());
    upstream::materialize(&package, &archive, &package_dir)?;
    let materialized = started.elapsed();
    let report = cabin_publish::publish_to_file_registry(RegistryPublishWorkflow {
        manifest_path: &package_dir.join("cabin.toml"),
        registry_dir,
        resolved_project: None,
        workspace_dep_requirements: cabin_core::WorkspaceDepRequirements::default(),
        // The preflight stages into a fresh registry, so every publish
        // is a first revision.
        new_revision: false,
    })
    .with_context(|| {
        format!(
            "publishing {} {} into the file registry",
            conversion.scoped_name.as_str(),
            conversion.published_version
        )
    })?;
    let timing = PortTimings {
        fetch: fetched,
        materialize: materialized.saturating_sub(fetched),
        publish: started.elapsed().saturating_sub(materialized),
        ..PortTimings::default()
    };
    Ok((package_dir, report, timing))
}

const DOWNLOAD_ATTEMPTS: u32 = 3;
const DOWNLOAD_RETRY_PAUSE: Duration = Duration::from_secs(5);

/// Call `fetch` up to [`DOWNLOAD_ATTEMPTS`] times, retrying only a
/// failed download: upstream hosts such as downloads.xiph.org
/// intermittently drop connections, while a checksum mismatch or a
/// cache I/O error would fail the same way again.  Retrying is publish
/// orchestration, not Cabin's: one host's dropped connection should not
/// fail a run over every port, while an interactive `cabin` command
/// leaves retrying to its user.
fn retry_download<T>(
    pause: Duration,
    mut fetch: impl FnMut() -> Result<T, upstream::UpstreamStageError>,
) -> Result<T, upstream::UpstreamStageError> {
    let mut attempt = 1;
    loop {
        match fetch() {
            Err(err @ upstream::UpstreamStageError::Download { .. })
                if attempt < DOWNLOAD_ATTEMPTS =>
            {
                attempt += 1;
                eprintln!("warning: {err}; retrying (attempt {attempt} of {DOWNLOAD_ATTEMPTS})");
                thread::sleep(pause);
            }
            result => return result,
        }
    }
}

/// Build the port from the preflight registry through a generated
/// probe package and then, in a dry-run, the port's own probe packages,
/// and return how long the builds and the probe runs took.  `--offline` enforces that
/// the file registry and the run-local cache satisfy every build.  Each
/// port's output prints as one block once it finishes.
fn build_probe_against_registry(
    request: &PreflightRequest<'_>,
    conversion: &PortConversion,
    run_dir: &Path,
    registry_dir: &Path,
    cache_dir: &Path,
) -> Result<(Duration, Duration)> {
    let probe_dir = run_dir
        .join("probes")
        .join(conversion.scoped_name.base_name())
        .join(conversion.published_version.to_string());
    fs::create_dir_all(&probe_dir).with_context(|| format!("creating {}", probe_dir.display()))?;
    fs::write(probe_dir.join("cabin.toml"), probe_manifest(conversion))
        .with_context(|| format!("writing probe manifest into {}", probe_dir.display()))?;
    for consumer in probe_consumers(conversion) {
        fs::write(
            probe_dir.join(consumer.source),
            probe_source(conversion, consumer.source)?,
        )
        .with_context(|| format!("writing probe source into {}", probe_dir.display()))?;
    }

    let (mut stdout, mut stderr) = (Vec::new(), Vec::new());
    let packages = match request.probes {
        Probes::Run => stage_probe_packages(conversion, &probe_dir, &mut stdout)?,
        _ => Vec::new(),
    };
    let mut cabin = |command: &mut Command| -> Result<ExitStatus> {
        let output = command
            .output()
            .with_context(|| format!("running {command:?}"))?;
        stdout.extend(output.stdout);
        stderr.extend(output.stderr);
        Ok(output.status)
    };
    let over = |package: &Path, arguments: &[&str]| {
        probe_command(request.cabin, package, registry_dir, cache_dir, arguments)
    };
    let started = Instant::now();
    let probed = (|| {
        let named = packages.iter().map(|package| {
            let name = package.file_name().unwrap().to_string_lossy();
            (package, format!(" in probe package `{name}`"))
        });
        let mut builds: Vec<(Command, String)> = std::iter::once((&probe_dir, String::new()))
            .chain(named)
            .map(|(package, whose)| (over(package, &["build"]), whose))
            .collect();
        if conversion.has_executable {
            let install = install(request.cabin, conversion, &probe_dir, cache_dir)?;
            builds.push((install, " in `cabin install`".to_owned()));
        }
        for (mut build, whose) in builds {
            let status = cabin(&mut build)?;
            if !status.success() {
                bail!(
                    "preflight build of {} {} against the generated registry failed{whose} \
                     ({status})",
                    conversion.scoped_name.as_str(),
                    conversion.published_version
                );
            }
        }
        let built = started.elapsed();
        if request.probes != Probes::Run {
            return Ok((built, Duration::ZERO));
        }
        let consumers = probe_consumers(conversion);
        let generated = consumers.iter().map(|consumer| {
            let run = vec!["run", "--bin", consumer.target];
            (&probe_dir, consumer.target.to_owned(), run)
        });
        // A probe package's one executable.
        let committed = packages.iter().map(|package| {
            let name = package.file_name().unwrap().to_string_lossy();
            (package, name.into_owned(), vec!["run"])
        });
        for (package, name, run) in generated.chain(committed) {
            let status = cabin(&mut over(package, &run))?;
            if !status.success() {
                bail!(
                    "preflight probe `{name}` of {} {} failed ({status})",
                    conversion.scoped_name.as_str(),
                    conversion.published_version
                );
            }
        }
        Ok((built, started.elapsed().saturating_sub(built)))
    })();

    // Both locks, stdout first everywhere, so no other probe's block
    // lands inside this one.  A failed write loses only log text.
    let (mut out, mut err) = (io::stdout().lock(), io::stderr().lock());
    let _ = out.write_all(&stdout);
    let _ = out.flush();
    let _ = err.write_all(&stderr);
    let _ = err.flush();
    if let Ok((build, run)) = probed {
        let timing = PortTimings {
            build,
            run,
            ..PortTimings::default()
        };
        let _ = writeln!(
            out,
            "preflight: built {} {} from the preflight registry ({timing})",
            conversion.scoped_name.as_str(),
            conversion.published_version
        );
    }
    probed
}

/// `cabin <arguments>` over a probe's package, against the staged
/// registry.
fn probe_command(
    cabin: &Path,
    package: &Path,
    registry_dir: &Path,
    cache_dir: &Path,
    arguments: &[&str],
) -> Command {
    let mut command = Command::new(cabin);
    command
        .args(arguments)
        .arg("--manifest-path")
        .arg(package.join("cabin.toml"))
        .arg("--index-path")
        .arg(registry_dir)
        .arg("--cache-dir")
        .arg(cache_dir)
        .arg("--build-dir")
        .arg(package.join("build"))
        .arg("--offline")
        // One worker per CPU, each at Ninja's default of CPUs + 2,
        // would run that many heavy C++ compilations at once; two
        // per probe still splits the late, largest ports' builds.
        .args(["--jobs", "2"]);
    command
}

/// `cabin install` of the port from the staged registry into
/// `<probe_dir>/root`, as its users get its programs.  The generated
/// probe links libraries only, so nothing else builds an `executable`
/// target.
fn install(
    cabin: &Path,
    conversion: &PortConversion,
    probe_dir: &Path,
    cache_dir: &Path,
) -> Result<Command> {
    // `cabin install` has no `--index-path`: a config file names the
    // registry, relative to itself (`<run>/probes/<name>/<version>/`).
    let config = probe_dir.join("install.toml");
    fs::write(&config, "[registry]\nindex-path = \"../../../registry\"\n")
        .with_context(|| format!("writing {}", config.display()))?;
    let mut command = Command::new(cabin);
    command
        .arg("install")
        .arg(format!(
            "{}@={}",
            conversion.scoped_name.as_str(),
            conversion.published_version
        ))
        .arg("--root")
        .arg(probe_dir.join("root"))
        .arg("--offline")
        .env("CABIN_CONFIG", config)
        // Set, it would have Cabin read no config file at all.
        .env_remove("CABIN_NO_CONFIG")
        .env("CABIN_CACHE_DIR", cache_dir)
        // The probe builds' `--jobs 2`.
        .env("CABIN_BUILD_JOBS", "2");
    Ok(command)
}

/// A probe consumer's source: the port's committed consumer test for
/// that language when one exists, an empty `main` otherwise.
fn probe_source(conversion: &PortConversion, source: &str) -> Result<Vec<u8>> {
    let test = conversion.committed_dir.join("tests").join(source);
    match fs::read(&test) {
        Err(err) if err.kind() == io::ErrorKind::NotFound => {
            Ok(b"int main() { return 0; }\n".to_vec())
        }
        read => read.with_context(|| format!("reading {}", test.display())),
    }
}

/// Copy the probe packages of `conversion` that are for this platform
/// under `probe_dir`, since Cabin writes a lockfile beside the manifest
/// it builds, and name in `log` those that are not.
fn stage_probe_packages(
    conversion: &PortConversion,
    probe_dir: &Path,
    log: &mut Vec<u8>,
) -> Result<Vec<PathBuf>> {
    let mut packages = Vec::new();
    for package in probe_packages(conversion)? {
        let name = package.file_name().unwrap();
        let on_port = entries_on_port(&package, conversion)?;
        if !probes_on(&on_port, &TargetPlatform::current()) {
            let _ = writeln!(
                log,
                "preflight: probe package `{}` of {} {} is not for this platform",
                name.to_string_lossy(),
                conversion.scoped_name.as_str(),
                conversion.published_version
            );
            continue;
        }
        let copy = probe_dir.join("packages").join(name);
        copy_dir(&package, &copy)
            .with_context(|| format!("copying {} to {}", package.display(), copy.display()))?;
        packages.push(copy);
    }
    Ok(packages)
}

/// The probe packages a port commits: the directories of its `tests/`
/// that hold a `cabin.toml`, by name.
fn probe_packages(conversion: &PortConversion) -> Result<Vec<PathBuf>> {
    let tests_dir = conversion.committed_dir.join("tests");
    let entries = match fs::read_dir(&tests_dir) {
        Err(err) if err.kind() == io::ErrorKind::NotFound => return Ok(Vec::new()),
        entries => entries.with_context(|| format!("reading {}", tests_dir.display()))?,
    };
    let mut packages = Vec::new();
    for entry in entries {
        let entry = entry.with_context(|| format!("reading {}", tests_dir.display()))?;
        // Dotfiles are no part of a port's tests.
        let hidden = entry.file_name().to_string_lossy().starts_with('.');
        if !hidden && entry.path().join("cabin.toml").is_file() {
            packages.push(entry.path());
        }
    }
    packages.sort();
    Ok(packages)
}

/// Copy the directory `from`, and all beneath it, to `to`.
fn copy_dir(from: &Path, to: &Path) -> io::Result<()> {
    fs::create_dir_all(to)?;
    for entry in fs::read_dir(from)? {
        let entry = entry?;
        let to = to.join(entry.file_name());
        if entry.file_type()?.is_dir() {
            copy_dir(&entry.path(), &to)?;
        } else {
            fs::copy(entry.path(), to)?;
        }
    }
    Ok(())
}

/// The dependency entries the probe package at `package` has on
/// `conversion` that a build can take: one leaves `[dev-dependencies]`
/// out.
fn entries_on_port(package: &Path, conversion: &PortConversion) -> Result<Vec<Dependency>> {
    let manifest_path = package.join("cabin.toml");
    let manifest = fs::read_to_string(&manifest_path)
        .with_context(|| format!("reading {}", manifest_path.display()))?;
    let parsed = cabin_manifest::parse_manifest_str(&manifest)
        .with_context(|| format!("parsing {}", manifest_path.display()))?;
    let dependencies = parsed.package.map(|package| package.dependencies);
    Ok(dependencies
        .into_iter()
        .flatten()
        .filter(|dep| dep.name == conversion.scoped_name && dep.kind != DependencyKind::Dev)
        .collect())
}

/// Whether a probe package with the entries `on_port` on `conversion`
/// requires it and no other version of it: another one staged beside it
/// would be built in its place without a word.
fn requires_exactly(on_port: &[Dependency], conversion: &PortConversion) -> Result<bool> {
    let exact = semver::VersionReq::parse(&format!("={}", conversion.published_version))?;
    Ok(!on_port.is_empty()
        && on_port
            .iter()
            .all(|dep| matches!(&dep.source, DependencySource::Version(req) if *req == exact)))
}

/// Whether a build for `platform` of a probe package with the entries
/// `on_port` on its port takes the port: Cabin leaves a dependency out
/// of a build whose platform does not meet the condition of the table
/// it sits in.
fn probes_on(on_port: &[Dependency], platform: &TargetPlatform) -> bool {
    let platform = ConditionContext::platform_only(platform);
    on_port.iter().any(|dep| {
        dep.condition
            .as_ref()
            .is_none_or(|condition| condition.evaluate(&platform))
    })
}

/// The platforms pull-request CI dry-runs on (`docs/maintaining.md`,
/// "CI"), each as a build on it sees itself: a probe package none of
/// them builds is tested nowhere.
fn checked_platforms() -> Vec<TargetPlatform> {
    [
        "x86_64-unknown-linux-gnu",
        "aarch64-apple-darwin",
        "x86_64-pc-windows-msvc",
    ]
    .into_iter()
    .filter_map(|triple| TargetPlatform::from_triple(triple).ok())
    .map(|mut platform| {
        // `TargetPlatform::current` names its machine so, not by a triple.
        platform.target = format!("{}-{}-{}", platform.arch, platform.family, platform.os);
        platform
    })
    .collect()
}

/// Every entry of a port's `tests/` directory must be a source one of
/// its probe consumers compiles, or a probe package that requires
/// exactly the port where CI checks: a misnamed or wrong-language test
/// would otherwise fall back to the empty `main` without a word, and a
/// probe package under a misspelled condition be built nowhere.
///
/// # Errors
/// Returns an error naming the first unused entry, or an unreadable
/// `tests/` directory.
pub fn ensure_consumer_tests_used(conversions: &[PortConversion]) -> Result<()> {
    for conversion in conversions {
        let tests_dir = conversion.committed_dir.join("tests");
        let entries = match fs::read_dir(&tests_dir) {
            Err(err) if err.kind() == io::ErrorKind::NotFound => continue,
            entries => entries.with_context(|| format!("reading {}", tests_dir.display()))?,
        };
        let sources: Vec<&str> = probe_consumers(conversion)
            .into_iter()
            .map(|consumer| consumer.source)
            .collect();
        for entry in entries {
            let entry = entry.with_context(|| format!("reading {}", tests_dir.display()))?;
            let name = entry.file_name();
            let name = name.to_string_lossy();
            // Finder's `.DS_Store` and editor dotfiles are not tests.
            if name.starts_with('.') {
                continue;
            }
            if entry.path().join("cabin.toml").is_file() {
                let on_port = entries_on_port(&entry.path(), conversion)?;
                let checked = checked_platforms()
                    .iter()
                    .any(|platform| probes_on(&on_port, platform));
                if !requires_exactly(&on_port, conversion)? {
                    bail!(
                        "{} is not a probe package of this port: every dependency entry it \
                         has on `{}` must require `={}`, and it must have one",
                        entry.path().display(),
                        conversion.scoped_name.as_str(),
                        conversion.published_version
                    );
                }
                if !checked {
                    bail!(
                        "{} is a probe package no checked platform builds: no platform CI \
                         dry-runs on meets a condition its entries on `{}` sit under",
                        entry.path().display(),
                        conversion.scoped_name.as_str()
                    );
                }
            } else if !sources.contains(&name.as_ref()) {
                bail!(
                    "{} is not a consumer test this port's probe compiles: expected \
                     tests/main.cc, or tests/main.c for a target declaring an \
                     `interface-c-standard` other than \"none\" or \
                     `interface-cxx-standard = \"none\"`, or a directory holding a probe \
                     package's `cabin.toml`",
                    entry.path().display()
                );
            }
        }
    }
    Ok(())
}

/// One generated probe consumer: the target it is emitted as, the
/// language its source is written in, and the probed targets it
/// links.
struct ProbeConsumer<'a> {
    target: &'static str,
    source: &'static str,
    keys: Vec<&'a str>,
}

/// Split the probed targets across the consumers that can link them
/// ([`crate::plan::ProbeStandards`]).  A package with no library-like
/// targets keeps the C++ consumer, leaving the dependency
/// resolve-and-fetch-only.
fn probe_consumers(conversion: &PortConversion) -> Vec<ProbeConsumer<'_>> {
    let standards = &conversion.probe_standards;
    let listed = |list: &[String], key: &str| list.iter().any(|k| k == key);
    let keys = conversion
        .library_like_target_keys
        .iter()
        .map(String::as_str);
    let cxx: Vec<&str> = keys
        .clone()
        .filter(|key| !listed(&standards.c_targets, key))
        .collect();
    let c: Vec<&str> = keys
        .filter(|key| listed(&standards.c_targets, key) || listed(&standards.dual_targets, key))
        .collect();
    let mut consumers = Vec::new();
    if !cxx.is_empty() || c.is_empty() {
        consumers.push(ProbeConsumer {
            target: "port-probe",
            source: "main.cc",
            keys: cxx,
        });
    }
    if !c.is_empty() {
        consumers.push(ProbeConsumer {
            target: "port-probe-c",
            source: "main.c",
            keys: c,
        });
    }
    consumers
}

/// The probe package's manifest, requiring the exact published
/// version.  A sole library-like target is referenced through the
/// bare-package shorthand consumers use; several need explicit
/// `package:target` selectors.
fn probe_manifest(conversion: &PortConversion) -> String {
    let exact = conversion.published_version.clone();
    let scoped = conversion.scoped_name.as_str();
    let sole_target = conversion.sole_library_target;
    // The lowest standard the linked targets accept, or `c11` /
    // `c++17` when none is declared.  cl.exe has no `/std:` flag below
    // C11 / C++14 and Cabin refuses to stand another standard in, so
    // an MSVC host probes a lower declared floor at C11 / C++14.
    let msvc = cfg!(target_env = "msvc");
    let c = conversion
        .probe_standards
        .c
        .map_or(cabin_core::CStandard::C11, |c| {
            if msvc {
                c.max(cabin_core::CStandard::C11)
            } else {
                c
            }
        })
        .as_str();
    let consumers = probe_consumers(conversion);
    // A package with no C++-consumable target forbids the C++ edge, so
    // it gets no `cxx-standard`.
    let cxx = if consumers
        .iter()
        .any(|consumer| consumer.source == "main.cc")
    {
        let cxx = conversion
            .probe_standards
            .cxx
            .map_or(cabin_core::CxxStandard::Cxx17, |cxx| {
                if msvc {
                    cxx.max(cabin_core::CxxStandard::Cxx14)
                } else {
                    cxx
                }
            })
            .as_str();
        format!("cxx-standard = \"{cxx}\"\n")
    } else {
        String::new()
    };
    let targets: Vec<String> = consumers
        .iter()
        .map(|consumer| {
            let deps: Vec<String> = consumer
                .keys
                .iter()
                .map(|key| {
                    if sole_target {
                        format!("\"{scoped}\"")
                    } else {
                        format!("\"{scoped}:{key}\"")
                    }
                })
                .collect();
            format!(
                "\n[target.{}]\ntype = \"executable\"\nsources = [\"{}\"]\ndeps = [{}]\n",
                consumer.target,
                consumer.source,
                deps.join(", ")
            )
        })
        .collect();
    format!(
        "[package]\nname = \"port-probe\"\nversion = \"0.0.0\"\nc-standard = \
         \"{c}\"\n{cxx}\n[dependencies]\n\"{scoped}\" = \"={exact}\"\n{}",
        targets.concat()
    )
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::plan::{PortConversion, PortDependencyEdge};

    fn conversion(target_keys: &[&str]) -> PortConversion {
        PortConversion {
            probe_standards: crate::plan::ProbeStandards::default(),
            committed_dir: PathBuf::from("ports/zl/zlib/1.3.1"),
            upstream: Box::new(
                cabin_core::UpstreamProvenance::new(
                    "https://ports.invalid/zlib-1.3.1.tar.gz",
                    &format!("sha256:{}", "a".repeat(64)),
                    "tar.gz",
                    None,
                    Vec::new(),
                    Vec::new(),
                )
                .unwrap(),
            ),
            scoped_name: cabin_core::PackageName::new("cabin-ports/zlib").unwrap(),
            published_version: semver::Version::new(1, 3, 1),
            manifest: String::new(),
            dependencies: Vec::<PortDependencyEdge>::new(),
            declared_requirements: Vec::<crate::plan::DeclaredRequirement>::new(),
            library_like_target_keys: target_keys.iter().map(|k| (*k).to_owned()).collect(),
            sole_library_target: target_keys.len() == 1,
            has_executable: false,
        }
    }

    fn probe_sources(conversion: &PortConversion) -> Vec<&'static str> {
        probe_consumers(conversion)
            .iter()
            .map(|consumer| consumer.source)
            .collect()
    }

    /// The committed consumer test replaces the empty `main` for its
    /// language only.
    #[test]
    fn a_committed_consumer_test_replaces_the_empty_main() {
        let dir = assert_fs::TempDir::new().unwrap();
        let mut conversion = conversion(&["z"]);
        conversion.committed_dir = dir.path().join("ports/zl/zlib/1.3.1");
        fs::create_dir_all(conversion.committed_dir.join("tests")).unwrap();
        fs::write(
            conversion.committed_dir.join("tests/main.cc"),
            "// zlib test\n",
        )
        .unwrap();

        assert_eq!(
            probe_source(&conversion, "main.cc").unwrap(),
            b"// zlib test\n"
        );
        assert_eq!(
            probe_source(&conversion, "main.c").unwrap(),
            b"int main() { return 0; }\n"
        );
    }

    /// A C test beside a port probed only from C++ fails the preflight.
    #[test]
    fn an_unused_consumer_test_is_refused() {
        let dir = assert_fs::TempDir::new().unwrap();
        let mut conversion = conversion(&["z"]);
        conversion.committed_dir = dir.path().join("ports/zl/zlib/1.3.1");
        let tests = conversion.committed_dir.join("tests");
        fs::create_dir_all(&tests).unwrap();
        fs::write(tests.join("main.cc"), "").unwrap();
        let conversions = [conversion];
        ensure_consumer_tests_used(&conversions).unwrap();

        fs::write(tests.join("main.c"), "").unwrap();
        let err = ensure_consumer_tests_used(&conversions).unwrap_err();
        let unused = tests.join("main.c").display().to_string();
        assert!(err.to_string().contains(&unused), "{err}");
    }

    /// The dry-run leaves out what this machine's own platform does not
    /// build, so a checked platform must be that one where CI runs.
    /// Any other machine has nothing to compare.
    #[test]
    fn a_checked_platform_is_what_its_machine_reports() {
        let here = TargetPlatform::current();
        let checked = checked_platforms();
        assert_eq!(checked.len(), 3);
        let same =
            |platform: &&TargetPlatform| platform.os == here.os && platform.arch == here.arch;
        if let Some(checked) = checked.iter().find(same) {
            assert_eq!(*checked, here);
        }
    }

    #[test]
    fn probe_uses_the_bare_shorthand_for_a_sole_library_target() {
        let manifest = probe_manifest(&conversion(&["z"]));
        assert!(
            manifest.contains("\"cabin-ports/zlib\" = \"=1.3.1\""),
            "{manifest}"
        );
        assert!(
            manifest.contains("deps = [\"cabin-ports/zlib\"]"),
            "{manifest}"
        );
    }

    #[test]
    fn probe_qualifies_every_target_when_the_shorthand_is_ambiguous() {
        let manifest = probe_manifest(&conversion(&["z", "zextra"]));
        assert!(
            manifest.contains("deps = [\"cabin-ports/zlib:z\", \"cabin-ports/zlib:zextra\"]"),
            "{manifest}"
        );
    }

    #[test]
    fn probe_without_library_targets_still_depends_on_the_package() {
        let manifest = probe_manifest(&conversion(&[]));
        assert!(
            manifest.contains("\"cabin-ports/zlib\" = \"=1.3.1\""),
            "{manifest}"
        );
        assert!(manifest.contains("deps = []"), "{manifest}");
    }

    #[test]
    fn probe_qualifies_its_target_when_a_gated_sibling_publishes_too() {
        let mut conversion = conversion(&["z"]);
        conversion.sole_library_target = false;
        let manifest = probe_manifest(&conversion);
        assert!(
            manifest.contains("deps = [\"cabin-ports/zlib:z\"]"),
            "{manifest}"
        );
    }

    #[test]
    fn probe_splits_a_mixed_target_set_across_two_consumers() {
        let mut conversion = conversion(&["z", "zxx"]);
        conversion.probe_standards.c_targets = vec!["z".to_owned()];
        let manifest = probe_manifest(&conversion);
        assert!(
            manifest.contains(
                "[target.port-probe]\ntype = \"executable\"\nsources = \
                 [\"main.cc\"]\ndeps = [\"cabin-ports/zlib:zxx\"]\n"
            ),
            "{manifest}"
        );
        assert!(
            manifest.contains(
                "[target.port-probe-c]\ntype = \"executable\"\nsources = \
                 [\"main.c\"]\ndeps = [\"cabin-ports/zlib:z\"]\n"
            ),
            "{manifest}"
        );
        assert_eq!(probe_sources(&conversion), ["main.cc", "main.c"]);
    }

    #[test]
    fn probe_for_a_c_only_package_declares_no_cxx_standard() {
        let mut conversion = conversion(&["z"]);
        conversion.probe_standards.c_targets = vec!["z".to_owned()];
        let manifest = probe_manifest(&conversion);
        assert!(!manifest.contains("cxx-standard"), "{manifest}");
        assert!(
            manifest.contains(
                "[target.port-probe-c]\ntype = \"executable\"\nsources = \
                 [\"main.c\"]\ndeps = [\"cabin-ports/zlib\"]\n"
            ),
            "{manifest}"
        );
        assert_eq!(probe_sources(&conversion), ["main.c"]);
    }

    /// A target declaring both interfaces is linked by both consumers, so
    /// its committed C test is compiled rather than refused.
    #[test]
    fn a_dual_language_target_is_linked_by_both_consumers() {
        let dir = assert_fs::TempDir::new().unwrap();
        let mut conversion = conversion(&["z"]);
        conversion.probe_standards.dual_targets = vec!["z".to_owned()];
        let manifest = probe_manifest(&conversion);
        for (target, source) in [("port-probe", "main.cc"), ("port-probe-c", "main.c")] {
            assert!(
                manifest.contains(&format!(
                    "[target.{target}]\ntype = \"executable\"\nsources = \
                     [\"{source}\"]\ndeps = [\"cabin-ports/zlib\"]\n"
                )),
                "{manifest}"
            );
        }

        conversion.committed_dir = dir.path().join("ports/zl/zlib/1.3.1");
        let tests = conversion.committed_dir.join("tests");
        fs::create_dir_all(&tests).unwrap();
        fs::write(tests.join("main.cc"), "").unwrap();
        fs::write(tests.join("main.c"), "").unwrap();
        ensure_consumer_tests_used(&[conversion]).unwrap();
    }

    #[test]
    fn a_failed_download_is_retried_up_to_the_attempt_limit() {
        let mut calls = 0;
        let fetched: Result<(), _> = retry_download(Duration::ZERO, || {
            calls += 1;
            Err(upstream::UpstreamStageError::Download(
                cabin_index_http::upstream::UpstreamFetchError::Transport {
                    message: "https://ports.invalid/zlib-1.3.1.tar.gz: Unexpected EOF".to_owned(),
                },
            ))
        });
        assert!(
            matches!(fetched, Err(upstream::UpstreamStageError::Download { .. })),
            "{fetched:?}"
        );
        assert_eq!(calls, DOWNLOAD_ATTEMPTS);
    }
}
