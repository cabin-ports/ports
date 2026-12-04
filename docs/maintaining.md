# Maintaining

This guide covers the repository's development infrastructure: the pinned Cabin revision, CI, and
the merge queue.  The checks to run before a pull request are in
[CONTRIBUTING.md](../CONTRIBUTING.md#checks), and publishing is in [publishing.md](publishing.md).

The ports and the publisher were imported from `cabinpkg/cabin`'s `ports/` and
`crates/xtask-port-publish/` at commit `8bd98f51aa6619dfb3360a17d5f0c53f62e88035`, where their
earlier history lives.

## Cabin revision

`port-publish` links Cabin's crates, and drives a `cabin` binary, from **one pinned commit** of
`cabinpkg/cabin`: every `cabinpkg-*` dependency in `Cargo.toml` names the same `rev`, and the
`cabin` binary must be installed from that commit.  Packaging, materialization, and the registry
client therefore come from a single Cabin revision, and the tool never looks for `cabin` on `PATH`.
CI reads the pin from `Cargo.lock` and fails unless every `cabinpkg-*` package is locked to one
commit that is on `cabinpkg/cabin`'s `main`.

To move the pin, in one pull request:

1. Pick a commit on `cabinpkg/cabin`'s `main` (never an unmerged branch) and set it as the `rev` of
   every `cabinpkg-*` dependency in `Cargo.toml`.
2. Start `Cargo.lock` from Cabin's own lockfile at that commit, so the dependencies the tool shares
   with the `cabin` binary resolve to the versions the binary is built with, and let Cargo adjust
   it:

   ```console
   $ curl -fsSL "https://raw.githubusercontent.com/cabinpkg/cabin/$rev/Cargo.lock" -o Cargo.lock
   $ cargo check
   ```

3. Run the [checks](../CONTRIBUTING.md#checks) with a `cabin` installed from the new commit.

Nothing else moves the pin: it never follows Cabin's `main`, and Cabin's own CI runs no
full-catalog dry-run, so the pull request's CI - the checks on Linux, macOS, and Windows, with
`cabin` installed from the new commit - is the merge gate that checks that commit against every
port.  Merge it once that CI and review pass; merging re-publishes nothing (see
[Publishing](publishing.md)).

Publishing waits for a registry deploy that contains the pinned commit
([Execution boundaries](publishing.md#execution-boundaries)), so a pin that a deployed registry
does not yet serve cannot publish.

## CI

`ci.yml` runs on pull requests and in the merge queue.  Its `pin` job checks the Cabin pin; its
`check-linux`, `check-macos`, and `check-windows` jobs each install the pinned `cabin` and run the
publisher's tests and the dry-run (the [checks](../CONTRIBUTING.md#checks)) on their platform; and
its `lint` job runs `cargo fmt --check`, `cargo clippy --locked --all-targets -- -D warnings`,
`shellcheck` and `shfmt -d -i 2` over `.github/scripts/`, `actionlint` over the workflows,
`.github/scripts/check-inline-runs.sh`, which flags inline control flow in the workflows' `run:`
steps (AGENTS.md, "GitHub Actions maintainability"), and `gh actions-lock --verify`.  CI's dry-run
is selective (below).

Its `required` job is the only required check and is green only when every one of those jobs
succeeded.  `.github/scripts/require-needs.sh` judges each job twice, by its `needs` result and by
the job's own conclusion in the run's job list, so a failed, cancelled, skipped, or missing job
fails the check.  The platforms are separate jobs rather than one matrix because a matrix has a
single `needs` result for all its legs, and that result has not shown a leg that was cancelled
before any runner picked it up.  Re-running only the failed jobs can still turn the check green:
the new attempt's job list holds the jobs it kept, with their conclusions.

Each `lint` step runs locally, from the repository root, exactly as `ci.yml` writes it, given
`shellcheck` and Go: `go run` fetches the `shfmt` and `actionlint` versions the job pins, and the
`yq` version `.github/scripts/check-inline-runs.sh` pins.

The jobs that lint and build name their runner's image (`ubuntu-24.04`, `macos-26`,
`windows-2025-vs2026`), and so does every job of `publish.yml`.  A label such as `ubuntu-latest`
moves to a new release by itself, with a toolchain no port was checked with, and every later
change that dry-runs all ports then fails on the ports that do not build with it.  Moving to a
newer image is a pull request of its own: it dry-runs every port.

`check-macos` and `check-windows` set `CABIN_SDK_OPENSSL_DIR`, the OpenSSL installation a port's
[build script](https://cabinpkg.com/docs/build-scripts/#a-package-for-a-system-library) links:
Homebrew's `openssl@3` of the two the macOS image holds, and the image's
`C:\Program Files\OpenSSL` on Windows, where an MSVC build finds OpenSSL no other way.  Cabin opens
that directory to a script only because the runner is an administrator
([Confinement](https://cabinpkg.com/docs/build-scripts/#confinement)); on another machine, copy
the SDK out of `Program Files`.  The Windows job also puts that installation's `bin` first on
`PATH`, where a probe finds the DLLs it runs with.  On Linux pkg-config finds the distribution's.

The images hold Python with its development files.  On Linux and macOS pkg-config finds it
(`python3-embed`); `check-windows` sets `CABIN_SDK_PYTHON_DIR` to the directory of the `python`
on `PATH`, which holds `include` and `libs`.

Every check job installs MPI with the [`setup-mpi`](https://github.com/mpi4py/setup-mpi) action:
Open MPI, which pkg-config finds (`ompi-c`), and Microsoft MPI on Windows, whose SDK
`check-windows` names in `CABIN_SDK_MPI_DIR`.  The action puts `mpiexec`, which a probe package
starts its processes with, on `PATH`.  The publish workflow's `prepare` job, which builds the
ports and runs no probe, installs the distribution's Open MPI development files
(`libopenmpi-dev`) instead.

`check-linux` and the `prepare` job install the distribution's libudev development files
(`libudev-dev`), which pkg-config finds (`libudev`), for a build script that supplies the
system's libudev.

`check-linux` also starts the image's MySQL server (user `root`, password `root`) and installs
the distribution's Redis server, both on `127.0.0.1`, for probe packages that talk to a server.
No other job has them, so such a probe package requires its port under `cfg(os = "linux")`.

`check-linux` installs PoCL (`pocl-opencl-icd`), a CPU OpenCL implementation, where a probe
package's kernel runs, and the distribution's ICD loader with its development files
(`ocl-icd-opencl-dev`), which the probe links.  No other job has an OpenCL device: the macOS
image's OpenCL framework lists none, and the Windows image registers no OpenCL implementation.
So a probe package that runs a kernel requires its port under `cfg(os = "linux")`.

Those packages and Open MPI come from Ubuntu's archive.  `check-linux` first removes the image's
only other APT source, `packages.microsoft.com`: nothing the checks install comes from it, and
an error from it, such as an intermittent `403`, fails every `apt-get update` of the job, the
one the `setup-mpi` action runs included.

### Selective dry-runs

`--dry-run --changed-since <rev>` preflights only what the change since `<rev>` needs.  It compares
`<rev>`, which must be an ancestor of `HEAD`, with the working tree, uncommitted and untracked files
included, and ignored files under `ports/` too:

- A change that only adds files under `ports/<prefix>/<name>/<version>/` for names `<rev>` lacks,
  besides editing `README.md`, `AGENTS.md`, `CONTRIBUTING.md`, `docs/maintaining.md`, or
  `docs/publishing.md` (paths from the repository root), preflights every
  version of those names plus every committed version any of their requirements (optional and dev
  ones included) matches, transitively.  A name is new even when `<rev>` has its prefix directory.
  An added name with no `cabin.toml` under it is an error.
- A change that edits nothing but those files preflights nothing.
- Anything else preflights every port: a new version of an existing name (existing requirements
  may resolve to it), any other change under an existing name, and every other file, a new file
  under `docs/` included.

Whatever it selects, the dry-run first loads and validates the whole catalog (manifests,
identities, requirement satisfiability, publication order, the entries of each `tests/`) and
prints its selection and the reason before staging anything.
[CONTRIBUTING.md](../CONTRIBUTING.md#checks) shows the branch command and the focused `--port`
check.

### Merge queue

CI sets `PORT_PUBLISH_CHANGED_SINCE` (the variable form of `--changed-since`) to the first parent
of a pull request's test merge once its second parent is verified as the pull request's head, or
to a merge group's base once `HEAD` is verified as the group's head; otherwise it warns and checks
every port.  The narrowing is inductive: the base is `main` or the merge-queue entry ahead, a change
reaches `main` only once its own run (full or selective) passed, and the merge queue requires every
entry to pass, not just a group's head (its `ALLGREEN` grouping strategy).  So a selective run
proves only its printed selection, and an existing port broken by newer runner images surfaces at
the next full run.  Like every dry-run, it probes default features only, and what the selected
ports' probe packages request.
