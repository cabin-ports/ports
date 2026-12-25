# Publishing

Only `main` publishes, through the **Publish** workflow (`.github/workflows/publish.yml`), and
only to `https://registry.cabinpkg.com`.  A run elsewhere, or on another ref, publishes nothing.
It uploads only versions that have a `package.sha256` ([Source distribution](#source-distribution)),
in two modes:

- **`all`** (a manual dispatch; the default): every such version, with changed bytes respun as
  [packaging revisions](https://cabinpkg.com/docs/foundation-ports/#packaging-revisions).  This is
  the deliberate full publish and the only way to correct a published version, which is immutable.
- **`new`** (a push to `main` that changes `ports/`, or a manual dispatch): only those the registry
  does not hold, never a packaging revision
  ([Automatic publishing](#automatic-publishing)).

Neither mode runs unless the repository variable `PORTS_PUBLISH_ENABLED` is exactly `true`
([Enabling and disabling](#enabling-and-disabling)), and merging a pull request publishes nothing
until automatic publishing is switched on as well.

## Source distribution

Foundation ports are distributed as [source packages](maintaining.md#source-packages): the
registry holds each version's complete sources, and building one downloads nothing from upstream.
Only a version whose directory holds a `package.sha256` is uploaded, and only as the archive that
file names, which the maintainers reviewed
([Source review](../CONTRIBUTING.md#source-review)).

## Execution boundaries

- **Credential boundary.**  The `build` job installs the pinned `cabin` without any credential.
  The `sources` job, which holds none either, builds `prepare-source`, downloads the pinned
  upstream archives, and makes the source packages from them; it runs nothing of theirs.
  Only the `prepare` and `prepare-macos` jobs build ports and run their consumer tests, with no
  OIDC token and no permission to push: on Linux and on macOS, `cabin publish --dry-run` verifies
  what the run would upload, against the registry it would upload to, and `prepare` keeps its
  [verification record](https://cabinpkg.com/docs/package-format/#verification-records).  A build
  is where a port's build script runs, and a test is upstream's code, so no other job does
  either.  Only the `publish` job may request the run's OIDC token for a publish.  It runs just
  that `cabin` and the workflow scripts under `.github/scripts/`, builds nothing, and runs no
  port code: `cabin publish --verified` stages the source packages again and uploads a version
  only when the record is its own run's, names the same commit, and lists the version with exactly
  the archive, metadata, and consumer tests it has just staged, read against the same registry.
  `check-sources.sh` first requires the record to name exactly the versions the run selected, each
  with the archive the commit's `package.sha256` names, so none of `sources`, `prepare`, and
  `prepare-macos` can change a byte of an upload.  Otherwise it uploads nothing and fails.  Nothing
  the two verifying jobs write is trusted.  The record can stop an upload and cannot change a byte
  of one; it shows that the verification passed only as far as those two jobs are trusted, whose
  tests could have written it, and `sources`, which hands them the tests.  `publish` restores no
  cache.  It extracts the record by its fixed name into a directory of its own, and takes `cabin`,
  the list of versions, and the source packages by the ids of the artifacts `build` and `sources`
  uploaded.  Another artifact can take a name, never an id.  The record keeps its name because its
  id would be `prepare`'s to give.  (The `exchange-check` probe below also requests the token, but
  runs only `curl`.)  No job may push.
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
  verifies every version it uploads and passes `--new-revision` on every upload, so a merged
  change to a port's bytes publishes as a new packaging revision, while re-publishing
  byte-identical bytes is a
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
merge queue's `required` check.  A dispatched `new` run takes every version, so it uploads whatever
no push run did: the versions merged while publishing was off, or those of a run that failed.

### Eligibility

A version in the catalog that has a `package.sha256` and passes validation is eligible for
publication.  A version removed from the catalog is never uploaded.

What a version depends on is verified with it and uploaded with it, unless the registry holds it:
a run reads nothing from the registry, which during the private alpha serves no read to `prepare`
and `prepare-macos`, which hold no token.  So a version whose dependency has no `package.sha256`
fails the run, as it fails CI before.  A version the registry holds is skipped, whatever its port
now makes, so a correction ships only as an `all` dispatch; until then a dependent is verified
against the corrected package while consumers resolve the registry's.

### Failures

A run that fails or is cancelled may have uploaded some of its versions, and one upload may have
landed with its response lost.  Rerun it: under `--skip-existing` the registry answers each
version it already holds as a no-op or a skip, and an upload it released before the archive
arrived is taken again, so a rerun uploads exactly what is missing.  Rerunning only the `publish`
job reuses the run's tools, source packages, and record, which are kept one day; after that,
dispatch `new`.

When GitHub has no macOS runner free, `prepare-macos` ends as cancelled after about 15 minutes and
nothing is uploaded.  Rerun the failed jobs until it gets one.  `publish` has to start within a day
of the run's start, while the run's files are kept; after that, dispatch again.

A port that does not build, or whose consumer tests fail, on Linux or on macOS, fails that job, and
the run uploads nothing.  Once the port is fixed or removed from the catalog, dispatch `new` for the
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
authorizes publishing.  Push runs also need
`PORTS_AUTO_PUBLISH` to be exactly `true`: unset, empty, or `false` starts no job, and any other
value, such as `TRUE`, starts only the `gate` job, which stops before anything is built.

- **Enable**, only then: set `PORTS_PUBLISH_ENABLED` to `true`, dispatch `new` to upload what
  merged while it was off, and set `PORTS_AUTO_PUBLISH` to `true` for push runs (repository
  variables; needs admin).  Once both are on, a merged version with a `package.sha256` publishes.
- **Disable**: set `PORTS_PUBLISH_ENABLED`, or `PORTS_AUTO_PUBLISH` for push runs alone, to
  anything else or delete it.  A run whose `publish` job has not started then uploads nothing; a
  push run is not retried, so dispatch `new` after enabling again.  A `publish` job reads the
  variables as they were when it started, so a started one finishes unless the run is cancelled,
  and everything a stopped run uploaded stays in the registry.  Turning either off never retracts
  an accepted package.

### Registry wipe

Nothing here wipes, yanks, or recreates the catalog by itself.  The registry is the only
publication state, so after a wipe a `new` dispatch uploads every version again.
