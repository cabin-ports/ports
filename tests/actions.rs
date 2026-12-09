//! Tests for the workflow glue in `.github/scripts/`.  Each script runs
//! under `bash`, as a workflow step runs it, in a temporary directory,
//! with its inputs set explicitly and a fake `gh` first on `PATH`.

use std::path::Path;
use std::process::{Command, Output};

use assert_fs::TempDir;
use assert_fs::fixture::ChildPath;
use assert_fs::prelude::*;

const REV: &str = "0123456789abcdef0123456789abcdef01234567";
const OTHER_REV: &str = "89abcdef0123456789abcdef0123456789abcdef";
const PIN_ERROR: &str = "::error::.github/cabin-rev must hold one full cabinpkg/cabin commit id";

/// Runs `.github/scripts/<name>` with `args` in `cwd`, with `dir/bin`
/// first on `PATH`, the runner variables the scripts read cleared (the
/// runner running these tests sets some), and `env` set.  Setting
/// `PATH` also makes Windows look `bash` up through it, as a runner's
/// `shell: bash` does, instead of in System32 first.
fn run(name: &str, args: &[&str], cwd: &Path, dir: &TempDir, env: &[(&str, &str)]) -> Output {
    let script = Path::new(env!("CARGO_MANIFEST_DIR"))
        .join(".github")
        .join("scripts")
        .join(name);
    let path = std::env::var_os("PATH").unwrap_or_default();
    let path = std::env::join_paths(
        std::iter::once(dir.child("bin").to_path_buf()).chain(std::env::split_paths(&path)),
    )
    .unwrap();
    let mut command = Command::new("bash");
    command
        .arg(script)
        .args(args)
        .current_dir(cwd)
        .env("PATH", path);
    for var in [
        "ENABLED",
        "GITHUB_ENV",
        "GITHUB_EVENT_NAME",
        "GITHUB_OUTPUT",
        "GROUP_BASE",
        "GROUP_HEAD",
        "INPUT",
        "NEW_REVISION",
        "PORTS_CHANGED_SINCE",
        "PORTS_RETRY_FAILED",
        "PR_HEAD",
        "PUBLISH",
    ] {
        command.env_remove(var);
    }
    command.envs(env.iter().copied()).output().unwrap()
}

fn stdout(output: &Output) -> String {
    String::from_utf8_lossy(&output.stdout).into_owned()
}

fn stderr(output: &Output) -> String {
    String::from_utf8_lossy(&output.stderr).into_owned()
}

/// An empty file, as the runner creates `$GITHUB_OUTPUT` and `$GITHUB_ENV`.
fn command_file(dir: &TempDir, name: &str) -> ChildPath {
    let file = dir.child(name);
    file.write_str("").unwrap();
    file
}

fn read(file: &ChildPath) -> String {
    std::fs::read_to_string(file).unwrap()
}

/// A fake `gh` that prints `reply` and exits with `status` when called
/// with exactly the arguments `call`, and fails on any other call.
fn fake_gh(dir: &TempDir, call: &str, reply: &str, status: u8) {
    let gh = dir.child("bin/gh");
    gh.write_str(&format!(
        "#!/bin/sh\n\
         [ \"$*\" = '{call}' ] || {{ echo \"unexpected: gh $*\" >&2; exit 64; }}\n\
         echo '{reply}'\nexit {status}\n"
    ))
    .unwrap();
    #[cfg(unix)]
    {
        use std::os::unix::fs::PermissionsExt as _;
        std::fs::set_permissions(gh.path(), std::fs::Permissions::from_mode(0o755)).unwrap();
    }
}

/// The `gh` call that compares `REV` with Cabin's main.
fn compare_call() -> String {
    format!("api repos/cabinpkg/cabin/compare/{REV}...main --jq .status")
}

/// Runs `cabin-rev.sh args` where `.github/cabin-rev` holds `pin`, with
/// a `gh` replying `reply` with `status`, returning the run and what it
/// wrote to `$GITHUB_OUTPUT`.
fn cabin_rev(args: &[&str], pin: &str, reply: &str, status: u8) -> (Output, String) {
    let dir = TempDir::new().unwrap();
    dir.child(".github/cabin-rev").write_str(pin).unwrap();
    fake_gh(&dir, &compare_call(), reply, status);
    let output_file = command_file(&dir, "output");
    let output = run(
        "cabin-rev.sh",
        args,
        dir.path(),
        &dir,
        &[("GITHUB_OUTPUT", output_file.to_str().unwrap())],
    );
    (output, read(&output_file))
}

const PINNED: &str = "0123456789abcdef0123456789abcdef01234567\n";

/// The `pin` job's check: a commit `rev...main` reports as `identical`
/// or `ahead` is an ancestor of Cabin's main, so it is printed and
/// becomes the job's `cabin-rev` output.
#[test]
fn cabin_rev_outputs_a_pin_on_cabins_main() {
    for reply in ["identical", "ahead"] {
        let (output, written) = cabin_rev(&["--on-main"], PINNED, reply, 0);
        assert!(output.status.success(), "{reply}: {}", stderr(&output));
        assert_eq!(stdout(&output), format!("{REV}\n"), "{reply}");
        assert_eq!(written, format!("cabin-rev={REV}\n"), "{reply}");
    }
}

/// CONTRIBUTING.md's local use: without `--on-main` the script never
/// calls `gh` (here it would fail), and prints the commit without a
/// `$GITHUB_OUTPUT`, also from a Windows checkout's CRLF file.
#[test]
fn cabin_rev_without_on_main_reads_only_the_pin() {
    for pin in [PINNED, &PINNED.replace('\n', "\r\n")] {
        let dir = TempDir::new().unwrap();
        dir.child(".github/cabin-rev").write_str(pin).unwrap();
        fake_gh(&dir, &compare_call(), "identical", 1);
        let output = run("cabin-rev.sh", &[], dir.path(), &dir, &[]);
        assert!(output.status.success(), "{}", stderr(&output));
        assert_eq!(stdout(&output), format!("{REV}\n"));
    }
}

/// Anything but one full commit id fails before `gh` is asked (it
/// would answer `identical`) and outputs nothing.
#[test]
fn cabin_rev_rejects_anything_but_one_full_commit() {
    for (case, pin) in [
        ("nothing", ""),
        ("an abbreviated commit", "0123456\n"),
        ("a branch", "main\n"),
        ("upper case", "0123456789ABCDEF0123456789ABCDEF01234567\n"),
        ("two commits", &format!("{REV}\n{OTHER_REV}\n")),
        ("a comment", &format!("# pin\n{REV}\n")),
    ] {
        let (output, written) = cabin_rev(&["--on-main"], pin, "identical", 0);
        assert_eq!(output.status.code(), Some(1), "{case}");
        assert!(
            stderr(&output).contains(PIN_ERROR),
            "{case}: {}",
            stderr(&output)
        );
        assert_eq!(stdout(&output), "", "{case}");
        assert_eq!(written, "", "{case}");
    }
}

/// A commit that is not on Cabin's main fails, and so does a failed
/// `gh` call, whatever it printed.
#[test]
fn cabin_rev_rejects_a_commit_off_cabins_main() {
    for (reply, status) in [("behind", 0), ("diverged", 0), ("identical", 1)] {
        let (output, written) = cabin_rev(&["--on-main"], PINNED, reply, status);
        assert!(!output.status.success(), "{reply} {status}");
        if status == 0 {
            let error =
                format!("::error::{REV} is not on cabinpkg/cabin's main (compare: {reply})");
            assert!(
                stderr(&output).contains(&error),
                "{reply}: {}",
                stderr(&output)
            );
        }
        assert_eq!(stdout(&output), "", "{reply} {status}");
        assert_eq!(written, "", "{reply} {status}");
    }
}

/// A misspelled `--on-main` must not skip the check it asks for.
#[test]
fn cabin_rev_rejects_unknown_arguments() {
    for args in [&["--on-mian"][..], &["--on-main", "--on-main"]] {
        let (output, written) = cabin_rev(args, PINNED, "identical", 0);
        assert_eq!(output.status.code(), Some(2), "{args:?}");
        assert_eq!(stdout(&output), "", "{args:?}");
        assert_eq!(written, "", "{args:?}");
    }
}

/// Run `git` in a fixture repository, isolated from the developer's own
/// Git configuration, returning its trimmed output.
fn git(repo: &Path, args: &[&str]) -> String {
    let output = Command::new("git")
        .current_dir(repo)
        .env("GIT_CONFIG_GLOBAL", repo.with_file_name("gitconfig"))
        .env("GIT_CONFIG_NOSYSTEM", "1")
        .args(["-c", "user.name=t", "-c", "user.email=t@ports.invalid"])
        .args(args)
        .output()
        .unwrap();
    assert!(
        output.status.success(),
        "git {args:?}: {}",
        String::from_utf8_lossy(&output.stderr)
    );
    String::from_utf8(output.stdout).unwrap().trim().to_owned()
}

/// A repository at `dir/repo` whose `HEAD` is a pull request's test
/// merge: `(repo, HEAD, first parent, second parent)`.
fn test_merge(dir: &TempDir) -> (ChildPath, String, String, String) {
    let repo = dir.child("repo");
    repo.create_dir_all().unwrap();
    git(repo.path(), &["init", "-q"]);
    git(
        repo.path(),
        &["commit", "-q", "--allow-empty", "-m", "base"],
    );
    git(repo.path(), &["checkout", "-q", "-b", "pr"]);
    git(repo.path(), &["commit", "-q", "--allow-empty", "-m", "pr"]);
    git(repo.path(), &["checkout", "-q", "-"]);
    git(
        repo.path(),
        &["commit", "-q", "--allow-empty", "-m", "main"],
    );
    git(repo.path(), &["merge", "-q", "--no-ff", "--no-edit", "pr"]);
    let head = git(repo.path(), &["rev-parse", "HEAD"]);
    let first = git(repo.path(), &["rev-parse", "HEAD^1"]);
    let second = git(repo.path(), &["rev-parse", "HEAD^2"]);
    (repo, head, first, second)
}

/// Runs `dry-run-base.sh` in `repo` for `event` with `env`, returning
/// the run and what it wrote to `$GITHUB_ENV`.
fn dry_run_base(dir: &TempDir, repo: &Path, event: &str, env: &[(&str, &str)]) -> (Output, String) {
    let env_file = command_file(dir, "env");
    let mut vars = vec![
        ("GITHUB_EVENT_NAME", event),
        ("GITHUB_ENV", env_file.to_str().unwrap()),
    ];
    vars.extend_from_slice(env);
    let output = run("dry-run-base.sh", &[], repo, dir, &vars);
    (output, read(&env_file))
}

/// A pull request's test merge whose second parent is the pull
/// request's head narrows the dry-run to the change since the first
/// parent.
#[test]
fn dry_run_base_is_a_verified_test_merges_first_parent() {
    let dir = TempDir::new().unwrap();
    let (repo, _, first, second) = test_merge(&dir);
    let (output, env) = dry_run_base(&dir, &repo, "pull_request", &[("PR_HEAD", &second)]);
    assert!(output.status.success(), "{}", stderr(&output));
    assert_eq!(env, format!("PORTS_CHANGED_SINCE={first}\n"));
    assert!(
        !stdout(&output).contains("::warning::"),
        "{}",
        stdout(&output)
    );
}

/// A merge group whose head is checked out narrows the dry-run to the
/// change since the group's base, which the event names (not a parent).
#[test]
fn dry_run_base_is_a_verified_merge_groups_base() {
    let dir = TempDir::new().unwrap();
    let (repo, head, _, _) = test_merge(&dir);
    let base = "b".repeat(40);
    let (output, env) = dry_run_base(
        &dir,
        &repo,
        "merge_group",
        &[("GROUP_HEAD", &head), ("GROUP_BASE", &base)],
    );
    assert!(output.status.success(), "{}", stderr(&output));
    assert_eq!(env, format!("PORTS_CHANGED_SINCE={base}\n"));
    assert!(
        !stdout(&output).contains("::warning::"),
        "{}",
        stdout(&output)
    );
}

/// Event metadata that does not match the checked-out commit, or is
/// missing, sets no base: the dry-run then checks every port, never
/// none.
#[test]
fn dry_run_base_without_verified_metadata_checks_every_port() {
    let dir = TempDir::new().unwrap();
    let (repo, head, first, second) = test_merge(&dir);
    let linear = dir.child("linear");
    linear.create_dir_all().unwrap();
    git(linear.path(), &["init", "-q"]);
    git(
        linear.path(),
        &["commit", "-q", "--allow-empty", "-m", "only"],
    );
    let only = git(linear.path(), &["rev-parse", "HEAD"]);
    let base = "b".repeat(40);
    let full = |case: &str, cwd: &Path, event: &str, env: &[(&str, &str)]| {
        let (output, written) = dry_run_base(&dir, cwd, event, env);
        assert!(output.status.success(), "{case}: {}", stderr(&output));
        assert_eq!(written, "", "{case}");
        let warning =
            format!("::warning::HEAD does not match the {event} event; every port is verified");
        assert!(
            stdout(&output).contains(&warning),
            "{case}: {}",
            stdout(&output)
        );
    };
    let pr = "pull_request";
    full("no pull request head", &repo, pr, &[("PR_HEAD", "")]);
    full("the first parent", &repo, pr, &[("PR_HEAD", &first)]);
    full("the merge itself", &repo, pr, &[("PR_HEAD", &head)]);
    full("no second parent", &linear, pr, &[("PR_HEAD", &only)]);
    let group = "merge_group";
    full(
        "no group head",
        &repo,
        group,
        &[("GROUP_HEAD", ""), ("GROUP_BASE", &base)],
    );
    full(
        "another group head",
        &repo,
        group,
        &[("GROUP_HEAD", &first), ("GROUP_BASE", &base)],
    );
    full(
        "no group base",
        &repo,
        group,
        &[("GROUP_HEAD", &head), ("GROUP_BASE", "")],
    );
    let all = [
        ("PR_HEAD", second.as_str()),
        ("GROUP_HEAD", &head),
        ("GROUP_BASE", &base),
    ];
    full("another event", &repo, "push", &all);
    full("no event", &repo, "", &all);
}

/// Runs `publish-mode.sh` for `event` with `env`, returning the run and
/// what it wrote to `$GITHUB_OUTPUT`.
fn publish_mode(event: &str, env: &[(&str, &str)]) -> (Output, String) {
    let dir = TempDir::new().unwrap();
    let output_file = command_file(&dir, "output");
    let mut vars = vec![
        ("GITHUB_EVENT_NAME", event),
        ("GITHUB_OUTPUT", output_file.to_str().unwrap()),
    ];
    vars.extend_from_slice(env);
    let output = run("publish-mode.sh", &[], dir.path(), &dir, &vars);
    (output, read(&output_file))
}

/// A scheduled run is `new` only while both variables are exactly
/// `true` (expressions compare case-insensitively); any other value
/// turns it off with a notice, which is no failure.
#[test]
fn publish_mode_schedules_new_only_while_exactly_enabled() {
    let (output, written) = publish_mode(
        "schedule",
        &[("ENABLED", "true"), ("PUBLISH", "true"), ("INPUT", "")],
    );
    assert!(output.status.success(), "{}", stderr(&output));
    assert_eq!(written, "mode=new\n");
    for enabled in ["TRUE", " true", "", "false"] {
        let (output, written) = publish_mode(
            "schedule",
            &[("ENABLED", enabled), ("PUBLISH", "true"), ("INPUT", "all")],
        );
        assert!(output.status.success(), "{enabled:?}: {}", stderr(&output));
        assert_eq!(written, "mode=off\n", "{enabled:?}");
        assert!(
            stdout(&output).contains("::notice::PORTS_AUTO_PUBLISH is not exactly 'true'"),
            "{enabled:?}: {}",
            stdout(&output)
        );
    }
    let (output, written) = publish_mode("schedule", &[("ENABLED", "true"), ("INPUT", "")]);
    assert!(output.status.success(), "{}", stderr(&output));
    assert_eq!(written, "mode=off\n");
    assert!(
        stdout(&output).contains("::notice::PORTS_PUBLISH_ENABLED is not exactly 'true'"),
        "{}",
        stdout(&output)
    );
}

/// A dispatch of `all` or `new` fails, uploading nothing, unless
/// `PORTS_PUBLISH_ENABLED` is exactly `true`; `plan` uploads nothing and
/// needs no variable.
#[test]
fn publish_mode_uploads_only_while_publishing_is_exactly_enabled() {
    for mode in ["all", "new"] {
        for publish in [None, Some(""), Some("True"), Some(" true"), Some("false")] {
            let mut env = vec![("ENABLED", "true"), ("INPUT", mode)];
            env.extend(publish.map(|value| ("PUBLISH", value)));
            let (output, written) = publish_mode("workflow_dispatch", &env);
            assert_eq!(output.status.code(), Some(1), "{mode} {publish:?}");
            assert_eq!(written, "", "{mode} {publish:?}");
            assert!(
                stdout(&output).contains("::error::PORTS_PUBLISH_ENABLED is not exactly 'true'"),
                "{mode} {publish:?}: {}",
                stdout(&output)
            );
        }
    }
    let (output, written) = publish_mode("workflow_dispatch", &[("INPUT", "plan")]);
    assert!(output.status.success(), "{}", stderr(&output));
    assert_eq!(written, "mode=plan\n");
}

/// A dispatch runs the mode it names, whatever `PORTS_AUTO_PUBLISH`
/// says, and fails on anything else.
#[test]
fn publish_mode_dispatches_the_named_mode() {
    for mode in ["all", "new", "plan"] {
        let (output, written) = publish_mode(
            "workflow_dispatch",
            &[("ENABLED", ""), ("PUBLISH", "true"), ("INPUT", mode)],
        );
        assert!(output.status.success(), "{mode}: {}", stderr(&output));
        assert_eq!(written, format!("mode={mode}\n"));
    }
    for mode in ["", "New", "off"] {
        let (output, written) =
            publish_mode("workflow_dispatch", &[("ENABLED", "true"), ("INPUT", mode)]);
        assert_eq!(output.status.code(), Some(1), "{mode:?}");
        assert_eq!(written, "", "{mode:?}");
        assert!(
            stdout(&output).contains(&format!("::error::unknown mode '{mode}'")),
            "{mode:?}: {}",
            stdout(&output)
        );
    }
}

/// `require-ci.sh` with a `gh` that counts `reply` successful
/// `required` check runs on `REV` and exits with `status`.
fn require_ci(reply: &str, status: u8) -> Output {
    let dir = TempDir::new().unwrap();
    fake_gh(
        &dir,
        &format!(
            "api repos/o/r/commits/{REV}/check-runs?check_name=required --jq \
             [.check_runs[] | select(.conclusion == \"success\")] | length"
        ),
        reply,
        status,
    );
    run(
        "require-ci.sh",
        &[],
        dir.path(),
        &dir,
        &[("GITHUB_REPOSITORY", "o/r"), ("GITHUB_SHA", REV)],
    )
}

/// An unattended upload needs at least one successful `required` run on
/// its commit; none, or a failed `gh` call, fails it.
#[test]
fn require_ci_needs_a_successful_required_run() {
    for reply in ["1", "2"] {
        let output = require_ci(reply, 0);
        assert!(output.status.success(), "{reply}: {}", stderr(&output));
    }
    let output = require_ci("0", 0);
    assert_eq!(output.status.code(), Some(1));
    let error = format!("::error::{REV} has no successful 'required' check run");
    assert!(stdout(&output).contains(&error), "{}", stdout(&output));
    for (reply, status) in [("1", 1), ("", 0)] {
        let output = require_ci(reply, status);
        assert!(!output.status.success(), "{reply:?} {status}");
    }
}

/// `require-needs.sh`, the `required` job's check.  The CI workflow runs
/// it on Linux only.
#[cfg(unix)]
mod require_needs {
    use serde_json::json;

    use super::*;

    const NEEDED: [&str; 5] = ["pin", "lint", "check-linux", "check-macos", "check-windows"];

    /// Runs the script with `needs` as the `needs` context and a `gh`
    /// that answers the run attempt's job list with `reply` and `status`.
    fn check(needs: &serde_json::Value, reply: &serde_json::Value, status: u8) -> Output {
        let dir = TempDir::new().unwrap();
        fake_gh(
            &dir,
            "api repos/o/r/actions/runs/7/attempts/2/jobs?per_page=100",
            &reply.to_string(),
            status,
        );
        run(
            "require-needs.sh",
            &[],
            dir.path(),
            &dir,
            &[
                ("GITHUB_REPOSITORY", "o/r"),
                ("GITHUB_RUN_ID", "7"),
                ("GITHUB_RUN_ATTEMPT", "2"),
                ("NEEDS", &needs.to_string()),
            ],
        )
    }

    /// A run green but for `job`, whose `needs` result is `result` and
    /// which the job list holds once per entry of `conclusions` (`None`
    /// for a job without a conclusion yet).  The list also holds the
    /// unfinished `required` job, as it does when the script runs.
    fn deviating(job: &str, result: &str, conclusions: &[Option<&str>]) -> Output {
        let needs: serde_json::Map<_, _> = NEEDED
            .iter()
            .map(|&needed| {
                let result = if needed == job { result } else { "success" };
                (needed.to_owned(), json!({"result": result, "outputs": {}}))
            })
            .collect();
        let mut jobs = vec![json!({"name": "required", "conclusion": null})];
        for needed in NEEDED {
            let listed: &[Option<&str>] = if needed == job {
                conclusions
            } else {
                &[Some("success")]
            };
            jobs.extend(
                listed
                    .iter()
                    .map(|conclusion| json!({"name": needed, "conclusion": conclusion})),
            );
        }
        let reply = json!({"total_count": jobs.len(), "jobs": jobs});
        check(&needs.into(), &reply, 0)
    }

    /// Every needed job succeeded by both witnesses: the only green.
    #[test]
    fn passes_when_every_needed_job_succeeded() {
        let output = deviating("pin", "success", &[Some("success")]);
        assert!(output.status.success(), "{}", stderr(&output));
    }

    /// A needed job that failed, was cancelled, was skipped, or reports
    /// anything else fails the check, whichever witness says so: a
    /// `needs` result alone has hidden a leg no runner picked up.
    #[test]
    fn fails_unless_both_witnesses_say_success() {
        for job in NEEDED {
            let output = deviating(job, "failure", &[Some("failure")]);
            assert_eq!(output.status.code(), Some(1), "{job}");
        }
        let job = "check-macos";
        for bad in ["failure", "cancelled", "skipped", "", "success success"] {
            for conclusions in [&[Some(bad)][..], &[Some("success")], &[]] {
                let output = deviating(job, bad, conclusions);
                let case = format!("needs {bad:?}, job {conclusions:?}");
                assert_eq!(output.status.code(), Some(1), "{case}");
            }
        }
        for conclusions in [
            &[Some("failure")][..],
            &[Some("cancelled")],
            &[Some("skipped")],
            &[Some("timed_out")],
            &[None],
            &[],
            &[Some("success"), Some("success")],
        ] {
            let output = deviating(job, "success", conclusions);
            assert_eq!(output.status.code(), Some(1), "job {conclusions:?}");
            let error = "::error::not every needed job succeeded";
            assert!(stdout(&output).contains(error), "{}", stdout(&output));
        }
    }

    /// Nothing to judge is no success: an empty `needs`, one that is no
    /// object, a failed `gh` call, a reply that is no job list, or a list
    /// cut short by paging, whose other pages may repeat a job's name.
    #[test]
    fn fails_without_needs_or_the_whole_job_list() {
        let pin = json!({"name": "pin", "conclusion": "success"});
        let listed = json!({"total_count": 1, "jobs": [pin]});
        let needs = json!({"pin": {"result": "success"}});
        assert!(check(&needs, &listed, 0).status.success());
        assert!(!check(&json!({}), &listed, 0).status.success());
        let indexed = json!({"total_count": 1, "jobs": [{"name": 0, "conclusion": "success"}]});
        let array = json!([{"result": "success"}]);
        assert!(!check(&array, &indexed, 0).status.success());
        assert!(!check(&needs, &listed, 1).status.success());
        let paged = json!({"total_count": 2, "jobs": [pin]});
        assert!(!check(&needs, &paged, 0).status.success());
        assert!(
            !check(&needs, &json!({"message": "Not Found"}), 0)
                .status
                .success()
        );
    }
}

/// `receipts.sh` against a bare `origin.git` reached through a `file://`
/// URL.  The publish workflow runs it on Linux only.
#[cfg(unix)]
mod receipts {
    use std::os::unix::fs::PermissionsExt as _;

    use super::*;

    const BRANCH: &str = "publish-receipts";
    const LOG: &str =
        "{\"name\":\"cabin-ports/zlib\",\"version\":\"1.3.1\",\"outcome\":\"uploaded\"}\n";

    fn executable(file: &ChildPath, text: &str) {
        file.write_str(text).unwrap();
        std::fs::set_permissions(file.path(), std::fs::Permissions::from_mode(0o755)).unwrap();
    }

    /// The runner's view of a repository whose receipts branch, unless
    /// absent, starts as one commit of `files`.  Its `gh` fails on any
    /// call until a test fakes one.
    struct Repo {
        dir: TempDir,
    }

    impl Repo {
        fn new(files: &[(&str, &str)]) -> Self {
            let dir = TempDir::new().unwrap();
            git(dir.path(), &["init", "-q", "--bare", "origin.git"]);
            if !files.is_empty() {
                let seed = dir.child("seed");
                seed.create_dir_all().unwrap();
                git(seed.path(), &["init", "-q"]);
                for (name, text) in files {
                    seed.child(name).write_str(text).unwrap();
                }
                git(seed.path(), &["add", "."]);
                git(seed.path(), &["commit", "-q", "-m", "seed"]);
                let push = format!("HEAD:refs/heads/{BRANCH}");
                git(seed.path(), &["push", "-q", "../origin.git", &push]);
            }
            dir.child("runner").create_dir_all().unwrap();
            fake_gh(&dir, "nothing", "", 64);
            Self { dir }
        }

        /// Runs `receipts.sh args` as attempt 1 of the dispatched run 111,
        /// with `env` on top, returning the run and its `$GITHUB_OUTPUT`.
        fn run(&self, args: &[&str], env: &[(&str, &str)]) -> (Output, String) {
            let output_file = command_file(&self.dir, "output");
            let server = format!("file://{}", self.dir.path().display());
            let runner = self.dir.child("runner");
            let gitconfig = self.dir.child("gitconfig");
            let mut vars = vec![
                ("GITHUB_SERVER_URL", server.as_str()),
                ("GITHUB_REPOSITORY", "origin.git"),
                ("RECEIPTS_BRANCH", BRANCH),
                ("RUNNER_TEMP", runner.to_str().unwrap()),
                ("GITHUB_OUTPUT", output_file.to_str().unwrap()),
                ("GITHUB_EVENT_NAME", "workflow_dispatch"),
                ("GITHUB_RUN_ID", "111"),
                ("GITHUB_RUN_ATTEMPT", "1"),
                ("GITHUB_SHA", REV),
                ("GH_TOKEN", "token"),
                ("RECEIPTS", "true"),
                ("GIT_CONFIG_GLOBAL", gitconfig.to_str().unwrap()),
                ("GIT_CONFIG_NOSYSTEM", "1"),
            ];
            vars.extend_from_slice(env);
            let output = super::run("receipts.sh", args, self.dir.path(), &self.dir, &vars);
            (output, read(&output_file))
        }

        /// `git args` in `origin.git`.
        fn origin(&self, args: &[&str]) -> String {
            git(self.dir.child("origin.git").path(), args)
        }

        fn tip(&self) -> String {
            self.origin(&["rev-parse", &format!("refs/heads/{BRANCH}")])
        }

        /// The tip's `file`, if it has one.
        fn show(&self, file: &str) -> Option<String> {
            let output = Command::new("git")
                .current_dir(self.dir.child("origin.git").path())
                .args(["show", &format!("{BRANCH}:{file}")])
                .output()
                .unwrap();
            output
                .status
                .success()
                .then(|| String::from_utf8(output.stdout).unwrap())
        }

        fn runs(&self) -> String {
            format!(
                "file://{}/origin.git/actions/runs",
                self.dir.path().display()
            )
        }

        /// Makes `origin.git` refuse every push.
        fn refuse_pushes(&self) {
            executable(
                &self.dir.child("origin.git/hooks/pre-receive"),
                "#!/bin/sh\necho refused >&2\nexit 1\n",
            );
        }
    }

    fn lock(run: &str) -> String {
        format!("{run}\n")
    }

    #[test]
    fn probe_and_read_find_the_log() {
        let repo = Repo::new(&[("receipts.jsonl", LOG)]);
        for mode in ["all", "new", "plan"] {
            let (output, written) = repo.run(&["probe"], &[("MODE", mode)]);
            assert!(output.status.success(), "{mode}: {}", stderr(&output));
            assert_eq!(written, "receipts=true\n", "{mode}");
        }
        let file = repo.dir.child("receipts.jsonl");
        let (output, _) = repo.run(&["read", file.to_str().unwrap()], &[]);
        assert!(output.status.success(), "{}", stderr(&output));
        assert_eq!(read(&file), LOG);
    }

    /// Only an `all` run may go on without the receipts branch, and only
    /// when Git can tell that the branch does not exist.
    #[test]
    fn probe_without_the_log_passes_only_all() {
        let repo = Repo::new(&[]);
        let (output, written) = repo.run(&["probe"], &[("MODE", "all")]);
        assert!(output.status.success(), "{}", stderr(&output));
        assert_eq!(written, "");
        let notice = "::notice::no publish-receipts branch: this run's receipts are not recorded";
        assert!(stdout(&output).contains(notice), "{}", stdout(&output));
        let error = "::error::cannot read the publish-receipts branch";
        for mode in ["new", "plan"] {
            let (output, written) = repo.run(&["probe"], &[("MODE", mode)]);
            assert_eq!(output.status.code(), Some(1), "{mode}");
            assert_eq!(written, "", "{mode}");
            assert!(
                stdout(&output).contains(error),
                "{mode}: {}",
                stdout(&output)
            );
        }
        let (output, written) = repo.run(
            &["probe"],
            &[("MODE", "all"), ("GITHUB_REPOSITORY", "missing.git")],
        );
        assert_eq!(output.status.code(), Some(1));
        assert_eq!(written, "");
        assert!(stdout(&output).contains(error), "{}", stdout(&output));
    }

    /// The lock commit goes on top of the tip it read: a fast-forward
    /// that names this run and attempt and keeps the log.
    #[test]
    fn acquire_takes_a_free_lock() {
        let repo = Repo::new(&[("receipts.jsonl", LOG)]);
        let before = repo.tip();
        let (output, written) = repo.run(&["acquire"], &[("GITHUB_RUN_ATTEMPT", "2")]);
        assert!(output.status.success(), "{}", stderr(&output));
        assert_eq!(written, "locked=true\ngo=true\n");
        assert_eq!(repo.show("lock"), Some(lock("111 2")));
        assert_eq!(repo.show("receipts.jsonl").as_deref(), Some(LOG));
        assert_eq!(repo.origin(&["rev-parse", &format!("{BRANCH}^")]), before);
        assert_eq!(
            repo.origin(&["log", "-1", "--format=%s", BRANCH]),
            format!("Lock for {}/111", repo.runs())
        );
    }

    #[test]
    fn acquire_without_a_log_takes_no_lock() {
        let repo = Repo::new(&[("receipts.jsonl", LOG)]);
        let before = repo.tip();
        let (output, written) = repo.run(&["acquire"], &[("RECEIPTS", "")]);
        assert!(output.status.success(), "{}", stderr(&output));
        assert_eq!(written, "go=true\n");
        assert_eq!(repo.tip(), before);
    }

    /// A running run's lock skips a scheduled run and fails a dispatch;
    /// a finished run's lock, or an earlier attempt's of this run (never
    /// inherited, so `gh` is not asked), fails both until reconciled.
    #[test]
    fn acquire_leaves_another_lock_in_place() {
        let repo = Repo::new(&[("receipts.jsonl", LOG), ("lock", &lock("222 1"))]);
        let before = repo.tip();
        let call = "api repos/origin.git/actions/runs/222 --jq .status";
        fake_gh(&repo.dir, call, "in_progress", 0);
        let running = format!(
            "{}/222 is publishing; this run uploads nothing",
            repo.runs()
        );
        let (output, written) = repo.run(&["acquire"], &[("GITHUB_EVENT_NAME", "schedule")]);
        assert!(output.status.success(), "{}", stderr(&output));
        assert_eq!(written, "");
        let notice = format!("::notice::{running} and a later one resumes");
        assert!(stdout(&output).contains(&notice), "{}", stdout(&output));
        let (output, written) = repo.run(&["acquire"], &[]);
        assert_eq!(output.status.code(), Some(1));
        assert_eq!(written, "");
        let error = format!("::error::{running}, dispatch again later");
        assert!(stdout(&output).contains(&error), "{}", stdout(&output));

        fake_gh(&repo.dir, call, "completed", 0);
        let stale = format!(
            "::error::{}/222 (attempt 1) ended without recording all its uploads",
            repo.runs()
        );
        for event in ["schedule", "workflow_dispatch"] {
            let (output, written) = repo.run(&["acquire"], &[("GITHUB_EVENT_NAME", event)]);
            assert_eq!(output.status.code(), Some(1), "{event}");
            assert_eq!(written, "", "{event}");
            assert!(
                stdout(&output).contains(&stale),
                "{event}: {}",
                stdout(&output)
            );
        }
        assert_eq!(repo.tip(), before);

        let repo = Repo::new(&[("receipts.jsonl", LOG), ("lock", &lock("111 1"))]);
        let (output, written) = repo.run(&["acquire"], &[("GITHUB_RUN_ATTEMPT", "2")]);
        assert_eq!(output.status.code(), Some(1));
        assert_eq!(written, "");
        let earlier = format!("::error::{}/111 (attempt 1) ended without", repo.runs());
        assert!(stdout(&output).contains(&earlier), "{}", stdout(&output));
    }

    /// Run 222 takes the lock between this run's fetch and push (a `git`
    /// shim runs its whole `acquire` first), so this run's push is a real
    /// non-fast-forward: a scheduled run skips, a dispatch fails, and the
    /// branch holds only run 222's lock.
    #[test]
    fn acquire_loses_a_race_without_taking_the_lock() {
        let script = Path::new(env!("CARGO_MANIFEST_DIR")).join(".github/scripts/receipts.sh");
        let path = std::env::var_os("PATH").unwrap();
        let real_git = std::env::split_paths(&path)
            .map(|dir| dir.join("git"))
            .find(|git| git.is_file())
            .unwrap();
        for (event, status) in [("schedule", 0), ("workflow_dispatch", 1)] {
            let repo = Repo::new(&[("receipts.jsonl", LOG)]);
            let before = repo.tip();
            let marker = repo.dir.child("marker");
            marker.write_str("").unwrap();
            let rival = command_file(&repo.dir, "rival");
            executable(
                &repo.dir.child("bin/git"),
                "#!/bin/sh\n\
                 if [ -z \"$RIVAL\" ] && [ -e \"$MARKER\" ]; then\n\
                 case \" $* \" in *\" push \"*)\n\
                 rm \"$MARKER\"\n\
                 RIVAL=1 GITHUB_RUN_ID=222 GITHUB_OUTPUT=\"$RIVAL_OUTPUT\" \
                 bash \"$SCRIPT\" acquire >&2 || exit 99 ;;\n\
                 esac\n\
                 fi\n\
                 exec \"$REAL_GIT\" \"$@\"\n",
            );
            let (output, written) = repo.run(
                &["acquire"],
                &[
                    ("GITHUB_EVENT_NAME", event),
                    ("MARKER", marker.to_str().unwrap()),
                    ("RIVAL_OUTPUT", rival.to_str().unwrap()),
                    ("SCRIPT", script.to_str().unwrap()),
                    ("REAL_GIT", real_git.to_str().unwrap()),
                ],
            );
            assert_eq!(
                output.status.code(),
                Some(status),
                "{event}: {}",
                stderr(&output)
            );
            assert_eq!(written, "", "{event}");
            assert!(
                stdout(&output)
                    .contains("the publish-receipts branch moved; this run uploads nothing"),
                "{event}: {}",
                stdout(&output)
            );
            assert!(!marker.exists(), "{event}");
            assert_eq!(read(&rival), "locked=true\ngo=true\n", "{event}");
            assert_eq!(repo.show("lock"), Some(lock("222 1")), "{event}");
            assert_eq!(
                repo.origin(&["rev-parse", &format!("{BRANCH}^")]),
                before,
                "{event}"
            );
        }
    }

    /// A push refused while the tip stayed put is no lost race: a
    /// scheduled run that skipped it would skip every later run too.
    #[test]
    fn acquire_fails_a_refused_push_that_moved_nothing() {
        let repo = Repo::new(&[("receipts.jsonl", LOG)]);
        repo.refuse_pushes();
        let before = repo.tip();
        for event in ["schedule", "workflow_dispatch"] {
            let (output, written) = repo.run(&["acquire"], &[("GITHUB_EVENT_NAME", event)]);
            assert_eq!(output.status.code(), Some(1), "{event}");
            assert_eq!(written, "", "{event}");
            let error = "::error::the publish-receipts branch refused the lock but did not move";
            assert!(
                stdout(&output).contains(error),
                "{event}: {}",
                stdout(&output)
            );
        }
        assert_eq!(repo.tip(), before);
    }

    /// The publish job uploads only under its own attempt's lock, reading
    /// the log of the tip that holds it; only a run that found no log may
    /// go on while there still is none.
    #[test]
    fn held_requires_this_attempts_lock() {
        let file = |repo: &Repo| repo.dir.child("log");
        let repo = Repo::new(&[("receipts.jsonl", LOG), ("lock", &lock("111 1"))]);
        let (output, _) = repo.run(&["held", file(&repo).to_str().unwrap()], &[]);
        assert!(output.status.success(), "{}", stderr(&output));
        assert_eq!(read(&file(&repo)), LOG);

        let not_held = "::error::this attempt does not hold the publish-receipts lock";
        let refuse = |repo: &Repo, env: &[(&str, &str)], error: &str| {
            let (output, _) = repo.run(&["held", file(repo).to_str().unwrap()], env);
            assert_eq!(output.status.code(), Some(1), "{env:?}");
            assert!(
                stdout(&output).contains(error),
                "{env:?}: {}",
                stdout(&output)
            );
            assert!(!file(repo).exists(), "{env:?}");
        };
        let repo = Repo::new(&[("receipts.jsonl", LOG), ("lock", &lock("111 1"))]);
        refuse(&repo, &[("GITHUB_RUN_ATTEMPT", "2")], not_held);
        refuse(&repo, &[("GITHUB_RUN_ID", "222")], not_held);
        let repo = Repo::new(&[("receipts.jsonl", LOG)]);
        refuse(&repo, &[], not_held);
        refuse(&repo, &[("RECEIPTS", "")], not_held);

        let repo = Repo::new(&[]);
        let (output, _) = repo.run(
            &["held", file(&repo).to_str().unwrap()],
            &[("RECEIPTS", "")],
        );
        assert!(output.status.success(), "{}", stderr(&output));
        assert!(!file(&repo).exists());
        let unreadable = "::error::cannot read the publish-receipts branch; uploading nothing";
        refuse(&repo, &[], unreadable);
        let missing = [("RECEIPTS", ""), ("GITHUB_REPOSITORY", "missing.git")];
        refuse(&repo, &missing, unreadable);

        // An `all` run reads no log, so the lock alone suffices.
        let repo = Repo::new(&[("lock", &lock("111 1"))]);
        let (output, _) = repo.run(&["held", file(&repo).to_str().unwrap()], &[]);
        assert!(output.status.success(), "{}", stderr(&output));
        assert!(!file(&repo).exists());
    }

    /// `read` and `held` take the log from Git's objects: a symlink on
    /// the branch yields its target's name, never a runner file.
    #[test]
    fn read_and_held_never_follow_a_symlink() {
        let repo = Repo::new(&[("lock", &lock("111 1"))]);
        let secret = repo.dir.child("secret");
        secret.write_str("secret\n").unwrap();
        let seed = repo.dir.child("seed");
        std::os::unix::fs::symlink(secret.path(), seed.child("receipts.jsonl").path()).unwrap();
        git(seed.path(), &["add", "receipts.jsonl"]);
        git(seed.path(), &["commit", "-q", "-m", "link"]);
        let push = format!("HEAD:refs/heads/{BRANCH}");
        git(seed.path(), &["push", "-q", "../origin.git", &push]);
        for command in ["read", "held"] {
            let file = repo.dir.child(command);
            let (output, _) = repo.run(&[command, file.to_str().unwrap()], &[]);
            assert!(output.status.success(), "{command}: {}", stderr(&output));
            assert_eq!(
                read(&file),
                secret.path().display().to_string(),
                "{command}"
            );
        }
    }

    /// A receipts artifact of attempt 1 with two uploads.
    fn artifact(repo: &Repo) -> ChildPath {
        let dir = repo.dir.child("artifacts");
        dir.child("receipts-1.jsonl")
            .write_str("{\"name\":\"a\",\"outcome\":\"uploaded\"}\n{\"name\":\"b\",\"outcome\":\"failed\"}\n")
            .unwrap();
        dir
    }

    /// The log after appending `artifact`'s lines, stamped as run 111's.
    fn stamped(repo: &Repo) -> String {
        let stamp = format!(
            "\"source\":\"{REV}\",\"cabin\":\"{OTHER_REV}\",\"run\":\"{}/111\"",
            repo.runs()
        );
        format!(
            "{LOG}{{\"name\":\"a\",\"outcome\":\"uploaded\",{stamp}}}\n\
             {{\"name\":\"b\",\"outcome\":\"failed\",{stamp}}}\n"
        )
    }

    /// `record`'s inputs: the publish job's result and attempt, the
    /// artifact download's outcome, then this attempt.
    fn outcome<'a>(
        publish: &'a str,
        published_in: &'a str,
        download: &'a str,
        attempt: &'a str,
    ) -> [(&'a str, &'a str); 5] {
        [
            ("PUBLISH", publish),
            ("PUBLISHED_IN", published_in),
            ("DOWNLOAD", download),
            ("GITHUB_RUN_ATTEMPT", attempt),
            ("CABIN_REV", OTHER_REV),
        ]
    }

    /// One commit appends the lock's attempt's receipts and releases the
    /// lock when that attempt's publish job succeeded and its receipts
    /// downloaded, or when that attempt skipped the job.
    #[test]
    fn record_appends_and_releases() {
        let repo = Repo::new(&[("receipts.jsonl", LOG), ("lock", &lock("111 1"))]);
        let before = repo.tip();
        let dir = artifact(&repo);
        let (output, _) = repo.run(
            &["record", dir.to_str().unwrap()],
            &outcome("success", "1", "success", "2"),
        );
        assert!(output.status.success(), "{}", stderr(&output));
        assert_eq!(repo.show("lock"), None);
        assert_eq!(repo.show("receipts.jsonl"), Some(stamped(&repo)));
        assert_eq!(repo.origin(&["rev-parse", &format!("{BRANCH}^")]), before);
        assert_eq!(
            repo.origin(&["log", "-1", "--format=%s", BRANCH]),
            format!("Record the receipts of {}/111 (attempt 1)", repo.runs())
        );

        let repo = Repo::new(&[("receipts.jsonl", LOG), ("lock", &lock("111 2"))]);
        let empty = repo.dir.child("empty");
        let (output, _) = repo.run(
            &["record", empty.to_str().unwrap()],
            &outcome("skipped", "", "failure", "2"),
        );
        assert!(output.status.success(), "{}", stderr(&output));
        assert_eq!(repo.show("lock"), None);
        assert_eq!(repo.show("receipts.jsonl").as_deref(), Some(LOG));
    }

    /// Unless the lock's attempt ended cleanly, the receipts it left are
    /// recorded but the lock stays and `record` fails, as it does with
    /// nothing pushed when this run does not hold the lock.
    #[test]
    fn record_keeps_the_lock_unless_the_upload_is_accounted_for() {
        for (case, env) in [
            ("failed", outcome("failure", "1", "success", "1")),
            ("cancelled", outcome("cancelled", "1", "success", "1")),
            ("download failed", outcome("success", "1", "failure", "1")),
            (
                "published in a later attempt",
                outcome("success", "2", "success", "2"),
            ),
            (
                "skipped in a later attempt",
                outcome("skipped", "", "success", "2"),
            ),
        ] {
            let repo = Repo::new(&[("receipts.jsonl", LOG), ("lock", &lock("111 1"))]);
            let dir = artifact(&repo);
            let (output, _) = repo.run(&["record", dir.to_str().unwrap()], &env);
            assert_eq!(output.status.code(), Some(1), "{case}");
            let error = "::error::the publish job under the lock of attempt 1 ended";
            assert!(
                stdout(&output).contains(error),
                "{case}: {}",
                stdout(&output)
            );
            assert_eq!(repo.show("lock"), Some(lock("111 1")), "{case}");
            assert_eq!(repo.show("receipts.jsonl"), Some(stamped(&repo)), "{case}");
        }

        let repo = Repo::new(&[("receipts.jsonl", LOG), ("lock", &lock("111 1"))]);
        let empty = repo.dir.child("empty");
        let (output, _) = repo.run(
            &["record", empty.to_str().unwrap()],
            &outcome("success", "1", "success", "1"),
        );
        assert_eq!(output.status.code(), Some(1), "no receipts file");
        assert_eq!(repo.show("lock"), Some(lock("111 1")));
        assert_eq!(repo.show("receipts.jsonl").as_deref(), Some(LOG));

        let not_holder = "::error::this run does not hold the publish-receipts lock";
        for files in [
            &[("receipts.jsonl", LOG), ("lock", &lock("222 1"))][..],
            &[("receipts.jsonl", LOG)],
        ] {
            let repo = Repo::new(files);
            let before = repo.tip();
            let dir = artifact(&repo);
            let (output, _) = repo.run(
                &["record", dir.to_str().unwrap()],
                &outcome("success", "1", "success", "1"),
            );
            assert_eq!(output.status.code(), Some(1), "{files:?}");
            assert!(stdout(&output).contains(not_holder), "{}", stdout(&output));
            assert_eq!(repo.tip(), before, "{files:?}");
        }
    }

    /// A refused push fails `record` and leaves the lock: rerunning it
    /// alone then records.
    #[test]
    fn record_fails_a_refused_push() {
        let repo = Repo::new(&[("receipts.jsonl", LOG), ("lock", &lock("111 1"))]);
        let before = repo.tip();
        let dir = artifact(&repo);
        repo.refuse_pushes();
        let env = outcome("success", "1", "success", "1");
        let (output, _) = repo.run(&["record", dir.to_str().unwrap()], &env);
        assert!(!output.status.success());
        assert_eq!(repo.tip(), before);
        std::fs::remove_file(repo.dir.child("origin.git/hooks/pre-receive")).unwrap();
        let (output, _) = repo.run(&["record", dir.to_str().unwrap()], &env);
        assert!(output.status.success(), "{}", stderr(&output));
        assert_eq!(repo.show("lock"), None);
    }
}

/// The scripts that choose, check and upload ports, on a catalog of
/// four: `top` requires `app`, which requires `lib`, and `other`
/// neither requires nor is required.
#[cfg(unix)]
mod ports {
    use std::os::unix::fs::PermissionsExt as _;

    use super::*;

    const REGISTRY: &str = "https://registry.invalid";
    const APP: &str = "ports/ap/app/1.0.0/cabin.toml";
    const LIB: &str = "ports/li/lib/1.0.0/cabin.toml";
    const OTHER: &str = "ports/ot/other/1.0.0/cabin.toml";
    const TOP: &str = "ports/to/top/1.0.0/cabin.toml";

    /// The pinned `cabin`, whose `metadata` names a port's dependencies.
    fn cabin() -> String {
        std::env::var("PORTS_CABIN")
            .expect("PORTS_CABIN names the pinned cabin (CONTRIBUTING.md, \"Checks\")")
    }

    fn manifest(name: &str, dependencies: &str) -> String {
        format!(
            r#"[package]
name = "cabin-ports/{name}"
version = "1.0.0"
license = "MIT"
c-standard = "c11"

[package.upstream]
url = "https://example.invalid/{name}.tar.gz"
checksum = "sha256:0000000000000000000000000000000000000000000000000000000000000000"
format = "tar.gz"

[dependencies]
{dependencies}

[target.{name}]
type = "library"
sources = ["{name}.c"]
"#
        )
    }

    /// A checkout of the catalog at `repo`, whose commit is the `main`
    /// of its `origin`.
    struct Catalog {
        dir: TempDir,
    }

    impl Catalog {
        fn new() -> Self {
            let dir = TempDir::new().unwrap();
            let repo = dir.child("repo");
            let app = manifest("app", r#""cabin-ports/lib" = "1""#);
            for (file, text) in [
                (APP, app.as_str()),
                (LIB, &manifest("lib", "")),
                (OTHER, &manifest("other", "")),
                (TOP, &manifest("top", r#""cabin-ports/app" = "1""#)),
                ("README.md", "ports\n"),
                (".github/workflows/ci.yml", "on: push\n"),
            ] {
                repo.child(file).write_str(text).unwrap();
            }
            git(repo.path(), &["init", "-q", "-b", "main"]);
            let catalog = Self { dir };
            catalog.commit();
            git(
                catalog.dir.path(),
                &["clone", "-q", "--bare", "repo", "origin.git"],
            );
            let origin = format!("file://{}/origin.git", catalog.dir.path().display());
            catalog.git(&["remote", "add", "origin", &origin]);
            catalog
        }

        fn git(&self, args: &[&str]) -> String {
            git(self.dir.child("repo").path(), args)
        }

        fn change(&self, file: &str) {
            let file = self.dir.child("repo").child(file);
            let text = std::fs::read_to_string(&file).unwrap_or_default();
            file.write_str(&format!("{text}# more\n")).unwrap();
        }

        fn commit(&self) -> String {
            self.git(&["add", "--all"]);
            self.git(&["commit", "-q", "-m", "change"]);
            self.git(&["rev-parse", "HEAD"])
        }

        /// Drops every change since the commit `to`.
        fn reset(&self, to: &str) {
            self.git(&["reset", "-q", "--hard", to]);
            self.git(&["clean", "-q", "-f", "-d"]);
        }

        /// Moves origin's `main` on by a change to `file`, which the
        /// checkout stays behind.
        fn main_changes(&self, file: &str) {
            let head = self.git(&["rev-parse", "HEAD"]);
            self.git(&["fetch", "-q", "origin", "main"]);
            self.git(&["reset", "-q", "--hard", "FETCH_HEAD"]);
            self.change(file);
            self.commit();
            self.git(&["push", "-q", "origin", "HEAD:main"]);
            self.reset(&head);
        }

        /// What port-table.sh lists of the working tree, in a file.
        fn table(&self) -> String {
            let file = self.dir.child("ports.jsonl");
            let (output, _) = self.run("port-table.sh", &[&cabin()], &[]);
            assert!(output.status.success(), "{}", stderr(&output));
            file.write_binary(&output.stdout).unwrap();
            file.to_str().unwrap().to_owned()
        }

        /// A file of `lines` outside the checkout.
        fn list(&self, lines: &[&str]) -> String {
            let file = self.dir.child("list");
            file.write_str(&(lines.join("\n") + "\n")).unwrap();
            file.to_str().unwrap().to_owned()
        }

        /// Runs a script in the checkout, returning the run and what it
        /// wrote to `$GITHUB_OUTPUT`.
        fn run(&self, name: &str, args: &[&str], env: &[(&str, &str)]) -> (Output, String) {
            let output_file = command_file(&self.dir, "output");
            let gitconfig = self.dir.child("gitconfig");
            let mut vars = vec![
                ("REGISTRY", REGISTRY),
                ("GITHUB_OUTPUT", output_file.to_str().unwrap()),
                ("GIT_CONFIG_GLOBAL", gitconfig.to_str().unwrap()),
                ("GIT_CONFIG_NOSYSTEM", "1"),
            ];
            vars.extend_from_slice(env);
            let repo = self.dir.child("repo");
            let output = super::run(name, args, repo.path(), &self.dir, &vars);
            (output, read(&output_file))
        }

        /// The lines a script prints, which must succeed.
        fn lines(&self, name: &str, args: &[&str], env: &[(&str, &str)]) -> Vec<String> {
            let (output, _) = self.run(name, args, env);
            assert!(output.status.success(), "{name}: {}", stderr(&output));
            stdout(&output).lines().map(str::to_owned).collect()
        }
    }

    /// A pull request verifies the versions it changes, what depends on
    /// them and what those builds read, and no unrelated port; anything
    /// that may reach every port verifies them all, and a commit the
    /// checkout lacks selects nothing: it fails.
    #[test]
    fn select_ports_verifies_what_a_change_reaches() {
        let catalog = Catalog::new();
        let base = catalog.git(&["rev-parse", "HEAD"]);
        let selected = |what: &str, since: &[(&str, &str)], expected: &[&str]| {
            let lines = catalog.lines("select-ports.sh", &[&catalog.table()], since);
            assert_eq!(lines, expected, "{what}");
            catalog.reset(&base);
        };
        let since = [("PORTS_CHANGED_SINCE", base.as_str())];

        catalog.change(OTHER);
        selected("a port nothing depends on", &since, &[OTHER]);
        catalog.change(LIB);
        selected("a port with what depends on it", &since, &[APP, LIB, TOP]);
        catalog.change(TOP);
        selected("a port with what it depends on", &since, &[APP, LIB, TOP]);
        catalog.change("ports/ot/other/1.0.0/tests/main.c");
        selected("a file not yet committed", &since, &[OTHER]);
        catalog.change("README.md");
        selected("documentation", &since, &[]);
        catalog.change(".github/workflows/ci.yml");
        selected("a workflow", &since, &[APP, LIB, OTHER, TOP]);
        catalog.git(&["rm", "-q", "-r", "ports/li"]);
        selected("a removed version", &since, &[APP, OTHER, TOP]);
        catalog.change(LIB);
        selected("no commit to compare with", &[], &[APP, LIB, OTHER, TOP]);

        let lacking = [("PORTS_CHANGED_SINCE", OTHER_REV)];
        let (output, _) = catalog.run("select-ports.sh", &[&catalog.table()], &lacking);
        assert!(!output.status.success(), "{}", stdout(&output));
    }

    /// The other scripts find a port by its path, so a port elsewhere,
    /// or one whose directory names another package, must fail CI.
    #[test]
    fn check_layout_refuses_a_port_the_scripts_would_not_find() {
        let catalog = Catalog::new();
        let base = catalog.git(&["rev-parse", "HEAD"]);
        let check = || catalog.run("check-layout.sh", &[&catalog.table()], &[]).0;
        let refused = |what: &str, error: &str| {
            catalog.git(&["add", "--all"]);
            let output = check();
            assert_eq!(output.status.code(), Some(1), "{what}");
            assert!(
                stdout(&output).contains(error),
                "{what}: {}",
                stdout(&output)
            );
            catalog.reset(&base);
        };
        let output = check();
        assert!(output.status.success(), "{}", stdout(&output));

        catalog.change("ports/li/lib/notes.txt");
        refused(
            "a file above a version directory",
            "::error::ports/li/lib/notes.txt is outside a port's version directory",
        );
        catalog.git(&["mv", "ports/li", "ports/lib"]);
        refused(
            "another prefix",
            "::error::ports/lib/lib/1.0.0/cabin.toml is outside a port's version directory",
        );
        let renamed = manifest("lib2", "");
        let lib = catalog.dir.child("repo").child(LIB);
        lib.write_str(&renamed).unwrap();
        refused(
            "another package's manifest",
            "::error::ports/li/lib/1.0.0/cabin.toml does not declare cabin-ports/lib 1.0.0",
        );

        // No package of its own for the table to list.
        let repo = catalog.dir.child("repo");
        repo.child(OTHER)
            .write_str("[workspace]\nmembers = [\"member\"]\n")
            .unwrap();
        repo.child("ports/ot/other/1.0.0/member/cabin.toml")
            .write_str(&manifest("other", ""))
            .unwrap();
        let (output, _) = catalog.run("port-table.sh", &[&cabin()], &[]);
        assert!(!output.status.success(), "{}", stdout(&output));
    }

    fn receipt(registry: &str, name: &str, outcome: &str) -> String {
        format!(
            "{{\"registry\":\"{registry}\",\"name\":\"cabin-ports/{name}\",\
             \"version\":\"1.0.0\",\"outcome\":\"{outcome}\"}}\n"
        )
    }

    /// `new` uploads what the log has no upload of, a version after
    /// what it depends on, and leaves a version whose upload may have
    /// landed, and what needs it, to an operator. A log it cannot read
    /// as this registry's receipts stops it.
    #[test]
    fn pending_ports_lists_what_the_log_lacks_dependencies_first() {
        let catalog = Catalog::new();
        let log = catalog.dir.child("receipts.jsonl");
        let table = catalog.table();
        let pending = |mode: &str, env: &[(&str, &str)]| {
            let args = [&table, mode, log.to_str().unwrap()];
            let (output, written) = catalog.run("pending-ports.sh", &args, env);
            assert!(output.status.success(), "{mode}: {}", stderr(&output));
            let lines: Vec<String> = stdout(&output).lines().map(str::to_owned).collect();
            (lines, written)
        };

        log.write_str("").unwrap();
        for mode in ["all", "new", "plan"] {
            let (lines, written) = pending(mode, &[]);
            assert_eq!(lines, [LIB, OTHER, APP, TOP], "{mode}");
            assert_eq!(written, "work=true\n", "{mode}");
        }

        log.write_str(&receipt(REGISTRY, "lib", "uploaded"))
            .unwrap();
        assert_eq!(pending("new", &[]).0, [APP, OTHER, TOP]);
        assert_eq!(pending("all", &[]).0, [LIB, OTHER, APP, TOP]);
        // More receipts than one argument of a command holds.
        log.write_str(&receipt(REGISTRY, "lib", "uploaded").repeat(50_000))
            .unwrap();
        assert_eq!(pending("new", &[]).0, [APP, OTHER, TOP]);

        log.write_str(&receipt(REGISTRY, "lib", "failed")).unwrap();
        assert_eq!(pending("new", &[]).0, [OTHER]);
        let retry = [("PORTS_RETRY_FAILED", "true")];
        assert_eq!(pending("new", &retry).0, [LIB, OTHER, APP, TOP]);

        // `top` reaches the held `lib` through the uploaded `app`.
        log.write_str(
            &(receipt(REGISTRY, "lib", "failed") + &receipt(REGISTRY, "app", "uploaded")),
        )
        .unwrap();
        assert_eq!(pending("new", &[]).0, [OTHER]);

        for (what, line) in [
            (
                "another registry's receipt",
                receipt("https://elsewhere.invalid", "other", "uploaded"),
            ),
            ("no outcome", receipt(REGISTRY, "other", "sent")),
            ("no receipt", "{}\n".to_owned()),
            (
                "no version",
                format!("{{\"registry\":\"{REGISTRY}\",\"name\":\"x\",\"outcome\":\"failed\"}}\n"),
            ),
        ] {
            log.write_str(&(receipt(REGISTRY, "lib", "uploaded") + &line))
                .unwrap();
            let args = [table.as_str(), "new", log.to_str().unwrap()];
            let (output, _) = catalog.run("pending-ports.sh", &args, &[]);
            assert!(!output.status.success(), "{what}: {}", stdout(&output));
        }

        let all: String = ["app", "lib", "other", "top"]
            .iter()
            .map(|name| receipt(REGISTRY, name, "uploaded"))
            .collect();
        log.write_str(&all).unwrap();
        assert_eq!(pending("new", &[]), (vec![], "work=false\n".to_owned()));

        // Version 1 of `a` requires `b`, whose version 2 requires `a`:
        // no order of the names, and none is needed.
        let row = |name: &str, version: &str, needs: &str| {
            format!(
                "{{\"manifest\":\"ports/{name}/{version}/cabin.toml\",\"name\":\"cabin-ports/{name}\",\
                 \"version\":\"{version}\",\"needs\":[{needs}]}}\n"
            )
        };
        let versions = catalog.dir.child("versions.jsonl");
        let rows = [
            row("a", "1", "\"cabin-ports/b\""),
            row("a", "2", ""),
            row("b", "1", ""),
            row("b", "2", "\"cabin-ports/a\""),
        ];
        versions.write_str(&rows.concat()).unwrap();
        let lines = catalog.lines(
            "pending-ports.sh",
            &[versions.to_str().unwrap(), "all"],
            &[],
        );
        assert_eq!(
            lines,
            [
                "ports/a/2/cabin.toml",
                "ports/b/1/cabin.toml",
                "ports/a/1/cabin.toml",
                "ports/b/2/cabin.toml"
            ]
        );
    }

    /// An `all` run uploads only main's own commit; a `new` run stops
    /// only for a change to what it uploads or to a shared file.
    #[test]
    fn fresh_ports_stops_an_upload_main_has_moved_under() {
        let catalog = Catalog::new();
        let list = catalog.list(&[LIB, APP]);
        let go = |mode: &str| {
            let (output, written) = catalog.run("fresh-ports.sh", &[mode, &list], &[]);
            assert!(output.status.success(), "{mode}: {}", stderr(&output));
            written
        };
        assert_eq!(go("all"), "go=true\n");
        assert_eq!(go("new"), "go=true\n");

        catalog.main_changes(OTHER);
        catalog.main_changes("README.md");
        assert_eq!(go("all"), "go=false\n");
        assert_eq!(go("new"), "go=true\n");

        catalog.main_changes("ports/li/lib/1.0.0/tests/main.c");
        assert_eq!(go("new"), "go=false\n");

        let catalog = Catalog::new();
        let list = catalog.list(&[LIB, APP]);
        catalog.main_changes(".github/workflows/ci.yml");
        let (_, written) = catalog.run("fresh-ports.sh", &["new", &list], &[]);
        assert_eq!(written, "go=false\n");
    }

    /// A `cabin` that appends its arguments to `calls`, writes a record
    /// of one package where `--record` says, reports the upload of each manifest
    /// it is given until the port `$FAKE_STOP`, and exits with
    /// `$FAKE_STATUS`. It goes on from a report only once the file
    /// `$FAKE_RECEIPTS`, when set, names that port, and gives up with
    /// status 9. `calls.path` holds the `PATH` it last ran with.
    fn fake_cabin(catalog: &Catalog) -> (String, ChildPath) {
        let (tool, calls) = (catalog.dir.child("tools/cabin"), catalog.dir.child("calls"));
        calls.write_str("").unwrap();
        let script = r#"#!/bin/sh
echo "$*" >>'@calls@'
echo "$PATH" >'@calls@.path'
echo 'Uploading'
while [ $# -gt 0 ]; do
  case $1 in
  --record) echo '{"packages":{"p 1":{"built":{"dependencies":{"d 1":"sha256:0"}}}}}' >"$2" ;;
  --manifest-path)
    name=$(echo "$2" | cut -d/ -f3)
    if [ "$name" = "$FAKE_STOP" ]; then break; fi
    echo "{\"name\":\"cabin-ports/$name\",\"version\":\"1.0.0\",\"checksum\":\"sha256:$name\",\"revision\":\"r1\",\"no_op\":false,\"verification\":\"pending\",\"warnings\":[]}"
    tries=0
    until [ -z "$FAKE_RECEIPTS" ] || grep -q "cabin-ports/$name" "$FAKE_RECEIPTS"; do
      tries=$((tries + 1))
      if [ "$tries" -gt 100 ]; then exit 9; fi
      sleep 0.1
    done
    ;;
  esac
  shift
done
exit "$FAKE_STATUS"
"#;
        tool.write_str(&script.replace("@calls@", &calls.display().to_string()))
            .unwrap();
        std::fs::set_permissions(tool.path(), std::fs::Permissions::from_mode(0o755)).unwrap();
        (tool.to_str().unwrap().to_owned(), calls)
    }

    /// The log learns every upload the client reports, and the version
    /// a failed invocation stopped at, whose upload may have landed. An
    /// invocation that succeeds without reporting every upload failed.
    /// Each receipt is written while the client still runs, so a
    /// cancelled run keeps the receipts of the uploads before it.
    #[test]
    fn upload_ports_records_each_upload_and_where_a_failure_stopped() {
        let catalog = Catalog::new();
        let (tool, calls) = fake_cabin(&catalog);
        let receipts = catalog.dir.child("receipts-1.jsonl");
        let list = catalog.list(&[LIB, OTHER, APP]);
        let upload = |env: &[(&str, &str)]| {
            receipts.write_str("").unwrap();
            let log = receipts.to_str().unwrap();
            let args = [tool.as_str(), "record.json", log, &list];
            let (output, _) = catalog.run("upload-ports.sh", &args, env);
            (output.status.code(), read(&receipts))
        };
        let uploaded = |name: &str| {
            format!(
                "{{\"registry\":\"{REGISTRY}\",\"name\":\"cabin-ports/{name}\",\
                 \"version\":\"1.0.0\",\"outcome\":\"uploaded\",\"checksum\":\"sha256:{name}\",\
                 \"revision\":\"r1\",\"no_op\":false,\"verification\":\"pending\"}}\n"
            )
        };

        let waiting = [
            ("FAKE_STATUS", "0"),
            ("FAKE_RECEIPTS", receipts.to_str().unwrap()),
        ];
        let (status, written) = upload(&waiting);
        assert_eq!(status, Some(0));
        let stopped = uploaded("lib") + &uploaded("other");
        assert_eq!(written, stopped.clone() + &uploaded("app"));
        let manifests =
            format!("--manifest-path {LIB} --manifest-path {OTHER} --manifest-path {APP}");
        let call = format!(
            "-Z remote-registry publish --verified record.json --retry-rate-limits \
             --format json --index-url {REGISTRY} {manifests}\n"
        );
        assert_eq!(read(&calls), call);

        let stopped = stopped + &receipt(REGISTRY, "app", "failed");
        let failing = [
            ("FAKE_STATUS", "3"),
            ("FAKE_STOP", "app"),
            ("NEW_REVISION", "true"),
        ];
        let (status, written) = upload(&failing);
        assert_eq!(status, Some(3));
        assert_eq!(written, stopped);
        assert!(read(&calls).ends_with(&format!("--new-revision {manifests}\n")));

        let (status, written) = upload(&[("FAKE_STATUS", "0"), ("FAKE_STOP", "app")]);
        assert_eq!(status, Some(1));
        assert_eq!(written, stopped);
    }

    /// When no command line can name every port, each group of them is
    /// verified with what it depends on.
    #[test]
    fn verify_ports_gives_each_group_what_it_depends_on() {
        let catalog = Catalog::new();
        let (tool, calls) = fake_cabin(&catalog);
        // Room for one manifest a command line.
        let getconf = catalog.dir.child("bin/getconf");
        getconf.write_str("#!/bin/sh\necho 200\n").unwrap();
        std::fs::set_permissions(getconf.path(), std::fs::Permissions::from_mode(0o755)).unwrap();
        let list = catalog.list(&[TOP, OTHER, LIB, APP]);
        let args = [
            tool.as_str(),
            &catalog.table(),
            &list,
            "--registry-dir",
            "r",
        ];
        let env = [
            ("RUNNER_TEMP", catalog.dir.path().to_str().unwrap()),
            ("FAKE_STATUS", "0"),
        ];
        let (output, _) = catalog.run("verify-ports.sh", &args, &env);
        assert!(output.status.success(), "{}", stderr(&output));
        let called = read(&calls);
        let groups: Vec<Vec<&str>> = called
            .lines()
            .map(|call| call.split(" --manifest-path ").skip(1).collect())
            .collect();
        assert_eq!(
            groups,
            [vec![APP, LIB], vec![LIB], vec![OTHER], vec![APP, LIB, TOP]]
        );
        assert_eq!(
            stdout(&output).matches("resolved: p 1 with d 1\n").count(),
            4
        );

        // Git Bash's answer: Windows' command line holds these four.
        // Its own directories, first on its PATH, are not Cabin's.
        getconf.write_str("#!/bin/sh\necho undefined\n").unwrap();
        let rest = format!(
            "{}:{}",
            catalog.dir.child("bin").display(),
            std::env::var("PATH").unwrap()
        );
        let path = format!("/ucrt64/bin:/usr/bin:{rest}");
        let env = [
            env[0],
            env[1],
            ("MSYSTEM", "UCRT64"),
            ("PATH", path.as_str()),
        ];
        let (output, _) = catalog.run("verify-ports.sh", &args, &env);
        assert!(output.status.success(), "{}", stderr(&output));
        assert_eq!(read(&catalog.dir.child("calls.path")), rest + "\n");
        let called = read(&calls);
        let call = called.lines().last().unwrap();
        let named: Vec<&str> = call.split(" --manifest-path ").skip(1).collect();
        assert_eq!(named, [APP, LIB, OTHER, TOP]);
    }

    /// One trusted-publishing token lasts 30 minutes, so an invocation
    /// uploads at most 50 versions.
    #[test]
    fn upload_ports_uploads_50_versions_an_invocation() {
        let catalog = Catalog::new();
        let (tool, calls) = fake_cabin(&catalog);
        let receipts = catalog.dir.child("receipts-1.jsonl");
        let manifests: Vec<String> = (0..51).map(|n| format!("ports/p{n}/cabin.toml")).collect();
        let manifests: Vec<&str> = manifests.iter().map(String::as_str).collect();
        let list = catalog.list(&manifests);
        let log = receipts.to_str().unwrap();
        let args = [tool.as_str(), "record.json", log, &list];
        let (output, _) = catalog.run("upload-ports.sh", &args, &[("FAKE_STATUS", "0")]);
        assert!(output.status.success(), "{}", stderr(&output));
        let counts: Vec<usize> = read(&calls)
            .lines()
            .map(|call| call.matches("--manifest-path").count())
            .collect();
        assert_eq!(counts, [50, 1]);
    }
}
