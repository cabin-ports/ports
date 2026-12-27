# AGENTS.md

This repository holds Cabin's curated foundation ports (`ports/`) and the workflows that verify and
publish them with `cabin publish` (`.github/`).  README.md introduces the repository,
CONTRIBUTING.md documents port authoring and the checks, docs/maintaining.md the pinned Cabin
revision and CI, and docs/publishing.md publishing; Cabin's
[Foundation ports](https://cabinpkg.com/docs/foundation-ports/) documents the port contract.

Write for the reader who acts on a passage, and keep each fact in the one document that owns it:
link there instead of restating it, though a short warning may repeat where the reader acts.  The
owning document keeps the policy, its rationale, and any recovery steps; do not copy workflow job
summaries, lists of settings or ports, or script source into prose.

## Ports

- A port lives at `ports/<prefix>/<name>/<version>/`.  `<prefix>` is the first two characters of
  the unscoped package name, or the whole name when it has one character (`ports/zl/zlib/`,
  `ports/z/z/`).  Only `<name>` and `<version>` form the identity.  CI fails anything else under
  `ports/` above a version directory, an entry under `ports/` that is no regular file, and a
  manifest that declares another name or version than its directory
  (`.github/scripts/check-layout.sh`).
- A port's `cabin.toml`, declared patches, and build script are its recipe, from which its source
  package is made, so an edit to them, even to a comment in `cabin.toml`, can change archive bytes.
  Do not fold a port correction into unrelated work;
  a correction to a published version ships as a packaging revision of the same upstream version.
- `package.sha256` in a port's directory records the maintainers' review of its source package
  (CONTRIBUTING.md, "Port layout").  Never add one, or update its checksum, without that review.
- Patches apply byte-exactly.  `.gitattributes` disables line-ending conversion for them; never
  normalize, re-wrap, or re-generate a committed patch.
- Keep C first-class alongside C++: consumer tests cover both languages.
- New ports must include a meaningful consumer test (`tests/main.c`
  or `tests/main.cc`; a consumer package for a port that builds no
  library) that exercises a real public API and checks its
  behavior. An empty `main` or a compile-only smoke test is not
  sufficient evidence of correctness.
- Preserve upstream functionality and intended build semantics. Never
  omit required sources, disable features, introduce stubs, or weaken
  tests merely to make a port pass CI. Explicitly document limitations;
  block a port when Cabin cannot represent its required build model.
- Keep each port a minimal recipe: a manifest setting before a copy
  step, a copy step before a patch, a patch before a build script, and
  no copy of upstream or third-party code in a patch; CONTRIBUTING.md
  ("Upstream fidelity") gives the rule.
- Verify dependencies, public include paths, link requirements,
  platform assumptions, and upstream checksums, and declare the
  license terms upstream states.
  Do not assume that a successful default-feature consumer test validates
  non-default features or unsupported configurations.
- Accept by default.  Never keep a version out of the catalog for an
  ordinary upstream bug, a gap in upstream's notices, or an open
  question; CONTRIBUTING.md ("Upstream fidelity", "Licenses and
  notices", and "Pull requests") gives the rules and the grounds for
  declining a version.
- A port in the catalog is a recipe: the manifest and its declared
  patches, from which Cabin rebuilds the package out of the pinned
  upstream archive.  The registry distributes the rebuilt package, and
  only of a version whose `package.sha256` records a review of it.
  Keep upstream's license files, notices, and credits intact. Keep any
  notices the recipe itself requires in `cabin.toml` comments. Before
  adding `package.sha256`, supply only the missing license texts and
  notices required with a copy of the packaged files (CONTRIBUTING.md,
  "Licenses and notices").
  `license` states the terms of the package, never the recipe's own
  files, and has no term for code the package does not contain.
- Take a port's license terms from what upstream declares: its
  license and notice files, the headers of the files the package
  includes, and the third-party terms it documents.  That is the whole
  inquiry a port needs: accepting one takes no search for uncredited
  copies, no comparison with books or other codebases, and no tracing
  of a credited snippet to its origin, so do none of these as routine,
  and do not present `license` as a legal clearance.  The source
  review before a `package.sha256` relies on the same declarations and
  looks further only at a concrete concern, such as material that
  upstream says it copied from a source under other terms.  Never drop a
  term upstream documents for a component just to shorten the
  expression to the top-level license.  A known, concrete concern gets
  one recorded disposition that keeps apart what upstream states, what
  a comparison found, and what is unresolved; write no conclusion of
  law (that code is or is not copyrightable, that a use is permitted)
  into a manifest, and never treat a copy as permitted because it is
  small.  CONTRIBUTING.md ("Licenses and notices") gives the rules.

## Comments

- Prefer self-explanatory code and concise comments. Explain non-obvious
  intent, constraints, invariants, and trade-offs; do not restate what
  the code, configuration, or tests already make clear.
- In `cabin.toml`, document non-obvious packaging decisions, patches,
  compatibility limitations, platform workarounds, and the reason for a
  non-obvious `license` term. Do not move upstream's notices into
  comments, except one the recipe itself needs (CONTRIBUTING.md,
  "Licenses and notices"). Avoid upstream API
  documentation, exhaustive bug or feature inventories, and lengthy
  source citations.
- Apply the same principles to tests, scripts, and workflows.
  Preserve public API contracts and reasoning essential to correctness,
  security, or publication safety. Avoid duplicating existing documentation.
- Do not impose comment-count limits or remove useful context merely
  to reduce line counts. Preserve legally required notices.
- A comment-only change to a published port can change its package bytes,
  so do not make one as cleanup alone; a comment that a correction
  needs ships with it as a packaging revision.

## Cabin revision

- `.github/cabin-rev` holds one full commit of `cabinpkg/cabin`'s `main`, and the `cabin` binary
  used for checks and publishing is installed from that commit.  Never pin a branch, an unmerged
  commit, or a local path, and never fall back to a `cabin` on `PATH`.
- Port-agnostic logic (manifests, materialization, packaging, verification, the registry client)
  belongs in Cabin and is used through the pinned `cabin`; this repository keeps only port policy
  and publish orchestration, as workflow scripts, and `tools/prepare-source`, which makes a port's
  source package with Cabin's own crates.  Do not copy Cabin code here.

## Workflows

- `publish.yml` keeps credentials away from port code (docs/publishing.md, "Execution
  boundaries").  Only the `publish` job and the curl-only, checkout-free `exchange-check` probe
  request `id-token: write`, the privileged jobs, and no job requests `contents: write`; grant
  neither to another job, and never widen what a privileged job executes.  Only `prepare` and
  `prepare-macos` build ports and run their consumer tests, with no OIDC token and no write
  permission.  No job after them restores a cache or executes anything they could have written, and
  `publish` takes the artifacts of `build` and `sources` only by the ids they output.  `sources`
  alone reads upstream's archives, with the tool it builds, and `publish` uploads no archive but
  the one the commit's `package.sha256` names.  `publish` installs no toolchain or dependency and
  runs only `.github/scripts/` at `github.workflow_sha`, checked out with
  `persist-credentials: false`, and the `cabin` the credential-free `build` job installed:
  `cabin publish --verified` uploads only what `prepare` verified in the same run from the same
  commit.
- Every upload requires the `PORTS_PUBLISH_ENABLED` variable to be exactly `true`, checked by
  `gate` and again by `publish` right before uploading; a push run also needs
  `PORTS_AUTO_PUBLISH`.  Setting either, dispatching an upload, and rerunning a publish run are
  operator decisions, never part of routine work.  A `new` run passes `--skip-existing` and never
  `--new-revision`: a correction to an uploaded version ships only through an `all` dispatch.
  While both are `true`, a merged version with a `package.sha256` publishes on its push, so one
  whose sources must not be distributed never gets that file.  Change the modes, `new`'s
  `--skip-existing`, the freshness check, or packaging revisions only as a reviewed policy change.
- `ci.yml` runs on `pull_request`, `merge_group`, and a daily `schedule` on `main`, and restores no
  Actions cache: any job on `main` that runs port code could write one.  Its `required` job is the
  only required check and must fail unless every job it gates succeeded, or `select` succeeded and
  left the platform jobs nothing to verify: every gated job is a job of its own, never a matrix leg,
  and no step of `required` carries an `if:` (docs/maintaining.md, "CI").  Its `select` job keeps
  the Cabin pin a single commit on `cabinpkg/cabin`'s `main`, and runs no port code.  Its
  verification narrows only from a verified event base (`PORTS_CHANGED_SINCE`), and in a merge group
  by what the pull request's own passing run verified with identical bytes
  (`untested-ports.sh`); anything unverified is verified, never skipped.
- `.github/workflows/actions.lock` is generated: after adding or editing a workflow or `uses:`
  line, run `gh actions-lock --no-narrow` with the extension version `ci.yml` pins and commit the
  result; never edit it by hand.  `uses:` lines name an exact release tag.

## GitHub Actions maintainability

- Workflows are declarative orchestration: triggers, `needs`, permissions, concurrency, runners,
  `uses:` steps, artifacts, environment wiring, and `if:` expressions.  Prefer a native Actions
  feature or an established action to a script.  Keep publication policy and substantial data
  processing out of YAML: selection, eligibility, and Git and GitHub glue belong in small
  single-purpose scripts under
  `.github/scripts/`.  A script reads a port's identity and dependencies from the pinned `cabin`
  (`port-table.sh`), never from a manifest it parses itself.  Before adding workflow logic, extend
  the script that already owns the responsibility.
- Keep each `run:` step to one or a few plain commands; do not add or grow inline control flow,
  `&&`/`||`, pipelines, command substitution, or heredocs.  An inline script is allowed only where
  extracting it would weaken a credential boundary, obscure what a privileged job executes, or
  add disproportionate machinery, and it starts with `# inline: <reason>`.  There is no line-count
  limit; do not compress logic to pass a check.  The `lint` job's
  `.github/scripts/check-inline-runs.sh` flags these constructs; it is a tripwire for review, and
  this rule, not the check, is the policy.  A change to it shows a deliberately flagged step
  failing the `lint` job in its pull request.
- Scripts use `set -euo pipefail`, take explicit arguments or named variables, quote expansions,
  pass `shellcheck` and `shfmt -i 2`, and never turn a failure into success (no `|| true`, no
  `$(...)` whose exit status is lost).  Validate a change to one by running it as its workflow
  step does, against a temporary repository, a local `file://` remote, or a fake `gh`.

## Checks and pull requests

- Run the checks in CONTRIBUTING.md ("Checks") before opening or updating a pull request.  A
  selective run proves only the selection it prints: before a pull request, verify the selection
  from the branch's merge base, or every port.
- Every change lands through a pull request and the merge queue as one squash commit; commit
  subjects follow Conventional Commits.
- Prefer one port per pull request. Merge prerequisite ports separately
  before their dependents. Keep unrelated ports, shared tooling changes,
  and Cabin revision updates out of individual port PRs.
- Define what each PR must deliver. It must be correct, safe, useful,
  and independently verifiable even if no follow-up ever lands. Keep
  fixes, tests, and documentation needed for that outcome in the PR.
  Put further improvements in separate PRs, even in the same files.
  Do not expand a PR just to reduce the number of PRs.
- Before implementing a change, opening its PR, or entering the queue,
  compare it with freshly fetched `origin/main`, visible worktrees and
  unpublished changes, handoffs, and all open and queued PRs. Recheck
  affected work after relevant merges.
- Changes are independent only if either can land first and both
  remain correct together. Check behavior, interfaces, dependencies,
  and proof obligations across files. Independent changes may proceed
  concurrently in separate worktrees and branches. A shared file alone
  requires no owner release or user confirmation. Respect port ownership,
  assigned responsibilities, explicit reservations, and holds.
- If changes conflict or might conflict, preserve others' work and
  coordinate or sequence only the affected changes. Resume them once
  prerequisites are verified. Resolve routine conflicts on your own
  branch within existing permissions. Rerun affected checks and obtain
  fresh review as required.
- Prioritize finishing the required checks and reviews for open PRs.
  When authorized, enqueue each PR as soon as it meets all requirements
  for queue entry. Do not wait for the rest of the task to finish.
- Do not bypass failing checks or weaken CI to make a port mergeable.
  Merge only after the required checks and reviews pass.
- When a candidate cannot be completed safely, record the blocker,
  evidence, attempted fixes, and conditions for resuming it. Continue
  independent work. Ask only for decisions or authorization still needed.
- Keep campaign inventories, progress logs, review artifacts, and
  temporary worktrees outside this repository. Do not commit
  campaign-specific state.
- Routine port contributions must not publish to the production
  registry, yank packages, wipe data, or change deployment credentials.
  Production operations require separate explicit authorization.
