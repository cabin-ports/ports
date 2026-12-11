# Publishing

Only `main` publishes, through the **Publish** workflow (`.github/workflows/publish.yml`), and
only to `https://registry.cabinpkg.com`.  A run elsewhere, or on another ref, publishes nothing.
It has two upload modes:

- **`all`** (a manual dispatch; the default): every port, with changed bytes respun as packaging
  revisions.  This is the deliberate full publish and the only way to correct a published version.
- **`new`** (a push to `main` that changes `ports/`, or a manual dispatch): only the versions the
  registry does not hold, never a packaging revision
  ([Automatic publishing](#automatic-publishing)).

Neither mode runs unless the repository variable `PORTS_PUBLISH_ENABLED` is exactly `true`
([Enabling and disabling](#enabling-and-disabling)), and merging a pull request publishes nothing
until automatic publishing is switched on as well.

A published version is immutable, so a correction to a published port reaches the registry only
as a [packaging revision](https://cabinpkg.com/docs/foundation-ports/#packaging-revisions) of the
same upstream version, which only an `all` dispatch publishes.

## Recipe distribution

Foundation ports are distributed as [recipes](https://cabinpkg.com/docs/artifacts/#recipes)
([Licenses and notices](../CONTRIBUTING.md#licenses-and-notices)): the registry holds each
version's manifest, declared patches, and build script, and the user's Cabin rebuilds the package
from the pinned upstream archive.  `cabin publish` uploads exactly that recipe for a package that
declares `[package.upstream]`, after rebuilding the package from it and running its consumer
tests.  `PORTS_PUBLISH_ENABLED` stays unset until the maintainer authorizes publishing.  A version
the registry already holds as the staged sources of the earlier publisher keeps them under `new`:
only an `all` dispatch, or a new registry ([Registry wipe](#registry-wipe)), publishes its recipe.

## Execution boundaries

- **Credential boundary.**  The `build` job installs the pinned `cabin` without any credential.
  Only the `prepare` job builds ports and runs their consumer tests, with no OIDC token and no
  permission to push: `cabin publish --dry-run --record` verifies what the run would upload,
  against the registry it would upload to, and writes a
  [verification record](https://cabinpkg.com/docs/package-format/#verification-records).  A build
  is where a port's build script runs, and a test is upstream's code, so no other job does
  either.  Only the `publish` job may request the run's OIDC token for a publish.  It runs just
  that `cabin` and the workflow scripts under `.github/scripts/`, builds nothing, and runs no
  port code: `cabin publish --verified` stages its own commit again and uploads a version only
  when the record is its own run's, names the same commit, and lists the version with exactly
  the recipe, metadata, upstream checksum, and consumer tests it has just staged, read against
  the same registry.  Otherwise it uploads nothing and fails.  Nothing `prepare` writes is
  trusted.  Its record can stop an upload and cannot change a byte of one; it shows that the
  verification passed only as far as `prepare` itself is trusted, whose tests could have written
  it.  `publish` restores no cache.  It extracts the record by its fixed name into a directory
  of its own, and takes `cabin` and the list of versions by the id of the artifact `build`
  uploaded.  Another artifact can take a name, never an id.  The record keeps its name because
  its id would be `prepare`'s to give.  (The `exchange-check` probe below also requests the
  token, but runs only `curl`.)  No job may push.
  What `cabin` prints about a port can hold a line the runner reads as a workflow command.  Such
  a line can annotate or mask the log, or fail the run; it reaches no token and changes no
  upload, because no step that runs `cabin` has an `id`, so nothing reads an output of one, and
  the runner refuses the commands that set an environment variable or the path.
- **Registry readiness.**  The `await-deploy` job runs Cabin's own `cargo workflow-await-deploy`
  guard from the pinned commit and waits until the registry has deployed a Cabin commit that
  contains it, so the client never sends metadata the running registry does not accept.
- **Uploads.**  Each mode verifies what it uploads, then uploads it with one `cabin publish`,
  which exchanges the run's OIDC token for its own short-lived token confined to the
  `cabin-ports` scope, renews it when the upload outlasts it, and revokes it on exit.  `all`
  verifies every port and passes `--new-revision` on every upload, so a merged change to a port's
  bytes publishes as a new packaging revision, while re-publishing byte-identical bytes is a
  no-op: a rerun over an unchanged tree changes nothing.  `new` passes `--skip-existing`
  ([Automatic publishing](#automatic-publishing)).
- **Ordering.**  Upload jobs of both modes are serialized and queued, never cancelled.  An `all`
  run whose commit is no longer `main`'s head when its upload starts fails instead of publishing
  an intermediate state; dispatch again on the new head.  A commit landing during the upload
  itself is not detected; the next dispatch's upload supersedes what that run published.

## Trusted publishing

Which repository, workflow, and ref may exchange a token is registry data registered by the
registry operator: `cabin-ports/ports`, `publish.yml`, `refs/heads/main`.  The binding matches no
event, so push and dispatched runs share it.  Dispatching with `exchange-check` exchanges and
immediately revokes a token, proving that binding end to end while publishing nothing.

## Automatic publishing

A `new` run uploads the **first publication** of versions.  `cabin publish --skip-existing` asks
the registry to admit a version only while it holds no revision of it, and reports each version
it holds, in any verification state, as skipped, without naming that state
([Publish](https://cabinpkg.com/docs/remote-registry/#publish)).  So a `new` run never revives a
rejected version and never adds a packaging revision, and the registry is the only record of what
was published: a run needs no state of its own, and running it again is always safe.

A push to `main` that changes `ports/` starts a `new` run for the versions it changed and what
they depend on (`.github/scripts/select-ports.sh`, `publish`); its commit must have passed the
merge queue's `required` check.  A dispatched `new` run takes every port, so it uploads whatever
no push run did: the versions merged while publishing was off, or those of a run that failed.

### Eligibility

A port version in the catalog that passes validation is eligible for publication.  A version that
must not be distributed, for an unresolved licensing or other substantive problem, stays out of the
catalog or is removed from it, and the pull request that declines or removes it states why
([Published versions](../CONTRIBUTING.md#published-versions)).  A removed version is never
uploaded.

What a version depends on is verified with it and uploaded with it, unless the registry holds it:
a run reads nothing from the registry, which during the private alpha serves no read to
`prepare`, which holds no token.  A version the registry holds is skipped, whatever its recipe now
stages, so a correction ships only as an `all` dispatch; until then a dependent is verified
against the corrected recipe while consumers resolve the registry's.

### Failures

A run that fails or is cancelled may have uploaded some of its versions, and one upload may have
landed with its response lost.  Rerun it: under `--skip-existing` the registry answers each
version it already holds as a no-op or a skip, and an upload it released before the archive
arrived is taken again, so a rerun uploads exactly what is missing.  Rerunning only the `publish`
job reuses the run's tools and record, which are kept one day; after that, dispatch `new`.

A port that does not build, or whose consumer tests fail, fails the `prepare` job, and the run
uploads nothing.  Once the port is fixed or removed from the catalog, dispatch `new` for the
run's other versions.

### Freshness

A `new` run uploads its own commit.  Right before uploading, it leaves out each version whose
directory `main` has since changed, with a warning: the push run of that change uploads it, unless
the change removed it.  When that run uploads nothing, because publishing was off for it or it
failed, dispatch `new`.  Other changes to `main` never stop it.  This is a last check, not a
transaction with later merges: a version uploaded while `main` changes it keeps the earlier bytes,
which only an `all` dispatch corrects.

### Dependents and verification

The registry accepts a dependent before what it requires is verified, but a consumer resolves it
only once all of that is.
Verification is the cabinpkg/cabin **Registry Verify** workflow's, which runs every 5 minutes;
nothing here renders or waits for a verdict.

### Enabling and disabling

Every upload, dispatched or pushed, requires `PORTS_PUBLISH_ENABLED` to be exactly `true`: while
it is not, a dispatch fails before anything is built, a push run stops in its `gate` job, and the
`publish` job checks it again right before uploading.  It stays unset until the maintainer
authorizes publishing ([Recipe distribution](#recipe-distribution)).  Push runs also need
`PORTS_AUTO_PUBLISH` to be exactly `true`: unset, empty, or `false` starts no job, and any other
value, such as `TRUE`, starts only the `gate` job, which stops before anything is built.

- **Enable**, only then: set `PORTS_PUBLISH_ENABLED` to `true`, dispatch `new` to upload what
  merged while it was off, and set `PORTS_AUTO_PUBLISH` to `true` for push runs (repository
  variables; needs admin).  Once both are on, a merged port publishes by default.
- **Disable**: set `PORTS_PUBLISH_ENABLED`, or `PORTS_AUTO_PUBLISH` for push runs alone, to
  anything else or delete it.  A run whose `publish` job has not started then uploads nothing; a
  push run is not retried, so dispatch `new` after enabling again.  A `publish` job reads the
  variables as they were when it started, so a started one finishes unless the run is cancelled,
  and everything a stopped run uploaded stays in the registry.  Turning either off never retracts
  an accepted package.

### Registry wipe

Nothing here wipes, yanks, or recreates the catalog by itself.  The registry is the only
publication state, so after a wipe a `new` dispatch uploads every port again.
