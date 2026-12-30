# Maintaining

This guide covers the repository's development infrastructure: the pinned Cabin revision, CI, and
the merge queue.  The checks to run before a pull request are in
[CONTRIBUTING.md](../CONTRIBUTING.md#checks), and publishing is in [publishing.md](publishing.md).

The ports were imported from `cabinpkg/cabin`'s `ports/` at commit
`8bd98f51aa6619dfb3360a17d5f0c53f62e88035`, where their earlier history lives.

## Cabin revision

The workflows install `cabin` from the full commit ID in `.github/cabin-rev`.  No script
looks for `cabin` on `PATH`.  Staging, recipe rebuilds, consumer tests and the registry client
use that same revision.  [Source preparation](#source-packages) has its own pin.  The Rust
toolchain is also updated by hand in the workflows' `setup-rust-toolchain` steps.

Keep each Cabin pin update separate from port changes.

1. Write the full ID of one commit on `cabinpkg/cabin`'s `main` to `.github/cabin-rev`.
   CI checks that the commit is on `main`.  The pin never follows a branch automatically.
2. Install `cabin` from that commit and run the [checks](../CONTRIBUTING.md#checks).
3. Open a separate pull request.  Wait for review and Ports CI before merging through the
   queue.  The change selects the entire catalog on each platform the pull request checks.
   Cabin's own CI does not verify the catalog.  A pin change alone does not trigger
   [publishing](publishing.md).

Publishing waits for a registry deploy that contains the pinned commit
([Execution boundaries](publishing.md#execution-boundaries)), so a pin that a deployed registry
does not yet serve cannot publish.

## CI

`ci.yml` runs on pull requests, in the merge queue and daily on `main`.

- `select` checks the Cabin pin and port layout, then makes one
  [selection](#selective-verification) for all platforms.
- `check-linux` and `check-windows` install the pinned `cabin` and run the
  [checks](../CONTRIBUTING.md#checks) when the selection is nonempty.
- `check-macos` runs only on the daily schedule while hosted macOS runners are
  [short of capacity](https://github.com/orgs/community/discussions/211885).  Even a change
  to the macOS image can merge without a macOS run.  Ports still have to work there.
  Publishing requires macOS verification.  If the job is cancelled after about 15 minutes
  without getting a runner, rerun the failed CI jobs.  No port ran in that job.
- `lint` runs `shellcheck` and `shfmt -d -i 2` on `.github/scripts/`, `actionlint` on workflows,
  `.github/scripts/check-inline-runs.sh` for inline control flow (AGENTS.md, "GitHub Actions
  maintainability"), `gh actions-lock --verify` and Cargo's `fmt`, `clippy` and `test` on
  `tools/prepare-source`.

`required` is the only required CI check.  It requires `lint` and `select` to succeed.
The Linux and Windows jobs must also succeed unless `select` found no work and they were
skipped.
Any failure or cancellation in those four jobs fails the check.  Separate platform jobs expose
cancellations that a single matrix result can hide, including a cancellation before a runner
picked up a job.  Rerunning failed jobs keeps the successful results.  Check the macOS job
separately because `required` does not depend on it.

The daily run selects the whole catalog and fetches archives from upstream.  Check the run list
on `main` for missing archives and runner image regressions.  GitHub sends failure notifications
only to the person who last changed the schedule.  CI restores no Actions cache because any job
on `main` running port code could write a branch cache later read by pull requests and merge
groups.

Each `lint` step runs locally exactly as `ci.yml` writes it, in the directory it names or else the
repository root, given `shellcheck`, Go, and the Rust toolchain the job installs: `go run` fetches
the `shfmt` and `actionlint` versions the job pins, and the `yq` version
`.github/scripts/check-inline-runs.sh` pins.

The jobs that lint and build name their runner's image (`ubuntu-24.04`, `macos-26`,
`windows-2025-vs2026`), and so does every job of `publish.yml`.  A label such as `ubuntu-latest`
moves to a new release by itself, with a toolchain no port was checked with, and every later
change that verifies all ports then fails on the ports that do not build with it.  Moving to a
newer image is a pull request of its own: it verifies every port.

`check-macos` and `check-windows` set `CABIN_SDK_OPENSSL_DIR`, the OpenSSL installation a port's
[build script](https://cabinpkg.com/docs/build-scripts/#a-package-for-a-system-library) links:
Homebrew's `openssl@3` of the two the macOS image holds, and the image's
`C:\Program Files\OpenSSL` on Windows, where an MSVC build finds OpenSSL no other way.  Cabin opens
that directory to a script only because the runner is an administrator
([Confinement](https://cabinpkg.com/docs/build-scripts/#confinement)); on another machine, copy
the SDK out of `Program Files`.  The Windows job also puts that installation's `bin` first on
`PATH`, where a consumer test finds the DLLs it runs with.  On Linux pkg-config finds the
distribution's.

The images hold Python with its development files.  On Linux and macOS pkg-config finds it
(`python3-embed`); `check-windows` sets `CABIN_SDK_PYTHON_DIR` to the directory of the `python`
on `PATH`, which holds `include` and `libs`.

Every check job installs MPI with the [`setup-mpi`](https://github.com/mpi4py/setup-mpi) action:
Open MPI, which pkg-config finds (`ompi-c`), and Microsoft MPI on Windows, whose SDK
`check-windows` names in `CABIN_SDK_MPI_DIR`.  The action puts `mpiexec`, which a consumer
package starts its processes with, on `PATH`.

`check-linux` also starts the image's MySQL server (user `root`, password `root`) and installs
the distribution's Redis server, both on `127.0.0.1`, for consumer packages that talk to a
server.  Neither other platform's job has them, so such a consumer package requires its port
under `cfg(os = "linux")`.

`check-linux` installs PoCL (`pocl-opencl-icd`), a CPU OpenCL implementation, where a consumer
package's kernel runs, and the distribution's ICD loader with its development files
(`ocl-icd-opencl-dev`), which the package links.  Neither other platform has an OpenCL device:
the macOS image's OpenCL framework lists none, and the Windows image registers no OpenCL
implementation.  So a consumer package that runs a kernel requires its port under
`cfg(os = "linux")`.

`check-linux` installs the development files of the system libraries that ports use on Linux
for windows, graphics, sound, and input: X11, Wayland with the program `wayland-scanner`,
OpenGL, ALSA, PulseAudio, PipeWire, libudev, libusb, D-Bus, and others the workflow lists.  A
port may build without some of these and leave a feature out, so add what a new port looks for.
No display or sound server runs.

The publish workflow's `prepare` job verifies ports as `check-linux` does, consumer tests
included, so it sets up the same servers, OpenCL, development files, and MPI; its `prepare-macos`
job, as `check-macos` does.

Those packages and Open MPI come from Ubuntu's archive.  `check-linux` first removes the image's
only other APT source, `packages.microsoft.com`: nothing the checks install comes from it, and
an error from it, such as an intermittent `403`, fails every `apt-get update` of the job, the
one the `setup-mpi` action runs included.

### Selective verification

`.github/scripts/port-table.sh` lists every port version with the name, version, and dependencies
the pinned `cabin metadata` reads from its manifest; the other scripts take ports and their
dependencies from that table and parse no manifest.  A dependency is a package name: which
version a build uses stays Cabin's resolver's choice, so every committed version of the name
counts.  `check-layout.sh` fails a file under `ports/` that is outside a version directory, and a
manifest that declares another name or version than its directory: a port is found by its path,
so one elsewhere would be neither verified nor published.  It also fails a link or other entry
that is no regular file, since Cabin copies what a link in `tests/` points at, which can be another
port's file; a `tests` or `cabin.toml` spelled in another case, which a case-insensitive file system
reads; and a consumer package that requires a package its port does not, or depends by path on a
package `cabin metadata` does not read (a path dev-dependency), since the scripts read what a port's
verification needs from the port's dependencies alone.

`select-ports.sh` then chooses what the run verifies.  Given `PORTS_CHANGED_SINCE`, it compares
that commit with the working tree, untracked files included:

- A change inside version directories, `ports/<prefix>/<name>/<version>/`, verifies three sets:
  the changed versions; every port that depends on one of their packages, transitively, which the
  change could break; and what all of those depend on (optional and build dependencies included),
  which their builds and consumer packages read.
- A change that edits nothing but `README.md`, `AGENTS.md`, `CONTRIBUTING.md`,
  `docs/maintaining.md`, or `docs/publishing.md` (paths from the repository root) verifies
  nothing.
- Anything else verifies every port: the Cabin pin, a workflow or script, a removed version, and
  every other file, a new file under `docs/` included.

Without the variable it verifies every port.  It prints each set, or the reason it widened to
every port, before anything is staged.

`verify-ports.sh` verifies the selection with one `cabin publish --dry-run` against a registry
directory that holds nothing, so each port resolves what it depends on among the ports verified
with it, and prints from the
[verification record](https://cabinpkg.com/docs/package-format/#verification-records) which
versions each build resolved.  It hands Cabin the selection as a file (`--manifest-path-file`),
so no command-line length limits it.

CI passes `--fetch-first` and `--keep-going`.  Cabin fetches the selected upstream archives
into the job's cache and checks their SHA-256 hashes before the first build.  If any fetch or
checksum check fails, Cabin lists the affected ports and stops the whole batch.  Otherwise,
independent builds run in parallel and reuse the checked archives.  If a build fails, Cabin
skips its dependents and continues with independent ports.

In either case the job fails.  The step summary lists failed ports with their error
codes and skipped ports with the reason.  `upstream_unreachable` may pass on a later
run, `upstream_not_found` means the port's URL lost its archive and the port needs maintenance,
and `upstream_checksum_mismatch` is an integrity failure to investigate, never retried away or
fixed by changing the pin.  Cabin writes the record only when every port verifies.

### Source packages

A source package is an ordinary Cabin package that holds a port's complete sources, so building it
downloads nothing from upstream.  `tools/prepare-source` makes one from a port: it has Cabin
rebuild the port's tree from the pinned upstream archive, as every consumer build of the recipe
does, then removes the patches and `[package.upstream]`, which that tree no longer needs.
The tool runs nothing of the port's.

Compare the port's `cabin.toml` with the prepared one.  The tool reports a standalone comment
line only if its text appears nowhere in the prepared manifest.  It can miss a comment that
forms part of a longer line and skips inline comments.  If the package retains material from
the recipe that requires a notice, put the notice in a comment that survives preparation.
Supply missing texts for upstream's code as [separate files](../CONTRIBUTING.md#licenses-and-notices).

After the selection is verified, each check job prepares the source package of every selected
version whose directory holds a `package.sha256` (`.github/scripts/prepare-sources.sh`) and runs
the port's consumer tests against it with `verify-ports.sh`.  The registry and the cache of that
run hold nothing, so a package that needs a version without a `package.sha256` fails.  The archive
must have the checksum `package.sha256` names (`check-sources.sh`), so every platform verifies
the same bytes, the reviewed ones, and [publishing](publishing.md#source-distribution) uploads
nothing else.

The tool takes Cabin's rebuild from the commit its `Cargo.toml` pins, which moves by hand and
apart from `.github/cabin-rev`.  The `lint` job checks and tests it.

### Merge queue

CI sets `PORTS_CHANGED_SINCE` to the first parent
of a pull request's test merge once its second parent is verified as the pull request's head, or
to a merge group's base once `HEAD` is verified as the group's head; otherwise it warns and
verifies every port.  The narrowing is inductive: the base is `main` or the merge-queue entry
ahead, a change reaches `main` only once its own run (full or selective) passed, and the merge
queue requires every entry to pass, not just a group's head (its `ALLGREEN` grouping strategy).
So a selective run proves only its printed selection, and an existing port broken by newer runner
images surfaces at the next scheduled run.  Like every run, it tests default features only, and what
the selected ports' consumer packages request.

A merge group can reuse checks from the pull request.  The run title ends with the test
merge commit.  `.github/scripts/untested-ports.sh` looks for a successful run of the current
head, fetches that merge and checks that its first parent is an ancestor of the group head.
A stacked branch can meet that condition before its base reaches `main`.  The pull request
tested its own changes, so the queue still needs the checks on earlier entries.  If the
script cannot match the run or verify that ancestry, it warns and keeps the full group
selection.

For a match, the script selects again from the tested merge commit and verifies the
intersection of the two selections.  It reuses results only where the port and its build
inputs are unchanged.  A change to the Cabin pin, a file under `.github/scripts/` or a
workflow since the tested merge selects every port in the second pass, so the group
rechecks its full selection.  Reusing an older run cannot detect a later runner or upstream
change.  The daily run checks those inputs again.
