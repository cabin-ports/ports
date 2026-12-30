# Publishing

The **Publish** workflow (`.github/workflows/publish.yml`) uploads Foundation Ports from
`cabin-ports/ports` on `main` to `https://registry.cabinpkg.com`.  It can upload only versions
with a reviewed [source archive](#source-distribution).

| Mode | Trigger | What the registry accepts |
| --- | --- | --- |
| `all` (default) | Manual dispatch | First uploads, [packaging revisions](https://cabinpkg.com/docs/foundation-ports/#packaging-revisions) and retries of rejected revisions |
| [`new`](#automatic-publishing) | Manual dispatch or a push to `main` that changes `ports/` | First uploads only |

**Both modes consider the whole catalog on dispatch.**  Before enabling publishing,
dispatching or rerunning Publish, check the [settings](#enabling-and-disabling), pending runs
and the [selection](#eligibility) against the versions authorized for upload.  Stop if the
selection includes a version on hold.  Only the operator may take these actions.

## Source distribution

The registry stores each published version as a [source package](maintaining.md#source-packages).
Consumers can build it without fetching upstream sources.  The version's `package.sha256`
identifies the exact archive a maintainer approved after
[source review](../CONTRIBUTING.md#source-review).

## Execution boundaries

- **Build and test.**  The `build` job installs the pinned `cabin`.  The `sources` job builds
  `prepare-source` and packages the pinned upstream sources without running their code.
  Only `prepare` (Linux) and `prepare-macos` build ports and run their consumer tests.  Both use
  `cabin publish --dry-run` against the target registry.  None of these jobs receives publishing
  credentials.  No job has permission to push.
- **Credentials.**  Only `publish` and the curl-only [exchange probe](#trusted-publishing)
  can request an OIDC token.  The upload job builds nothing, restores no cache and runs only
  the pinned `cabin` and the workflow scripts in `.github/scripts/`.  It takes the binary,
  selection and source packages by the artifact IDs from `build` and `sources`.  A different
  artifact can claim the same name but cannot claim the same ID.
- **Verification.**  The upload job extracts the Linux
  [verification record](https://cabinpkg.com/docs/package-format/#verification-records)
  into a separate directory by a fixed name so `prepare` cannot choose an artifact ID.
  `check-sources.sh` requires the record to cover the whole selection and match each
  `package.sha256`.  `cabin publish --verified` stages the packages again and checks the run,
  commit, registry, archive, metadata and consumer tests against the record before upload.
  A mismatch stops the upload.  The record cannot change the bytes uploaded.  Its value as
  evidence of passing tests still depends on the jobs that supply and run them, since the
  tests themselves could write the record.
- **Workflow output.**  A line printed by `cabin` can look like a workflow command and
  annotate or mask the log or fail the run.  No step that runs `cabin` has an `id` from which
  another step reads outputs.  The runner rejects commands to set the environment or path,
  so these lines cannot direct an upload or reach a token.

- **Registry readiness.**  The `await-deploy` job runs Cabin's own `cargo workflow-await-deploy`
  guard from the pinned commit and waits until the registry has deployed a Cabin commit that
  contains it, so the client never sends metadata the running registry does not accept.
- **Uploads.**  Each mode verifies what it uploads, then uploads it with one `cabin publish`,
  which exchanges the run's OIDC token for its own short-lived token confined to the
  `cabin-ports` scope, renews it if needed and attempts to revoke it on exit.  `new` passes
  `--skip-existing`.  `all` passes `--new-revision` so a correction leaves the original
  archive intact.  Even with identical bytes, `all` can return a rejected revision to
  pending verification and publish versions missed by an earlier run.
- **Ordering.**  One queue serializes uploads in both modes without cancelling pending jobs.
  An `all` run fails if its commit is no longer the head of `main` at the freshness check.
  Review the new selection before dispatching again.  Changes during the upload can require
  another `all` dispatch to correct the published bytes.

## Trusted publishing

Which repository, workflow, and ref may exchange a token is registry data registered by the
registry operator: `cabin-ports/ports`, `publish.yml`, `refs/heads/main`.  The binding matches no
event, so push and dispatched runs share it.  Dispatching with `exchange-check` exchanges and
immediately revokes a token, proving that binding end to end while publishing nothing.

## Automatic publishing

Every `new` run needs a successful `required` check on its exact commit.  At upload,
[`cabin publish --skip-existing`](https://cabinpkg.com/docs/remote-registry/#publish)
skips any version the registry already holds, even a rejected one.  A skip tells you nothing
about its verification state.  Only `all` can add a packaging revision.

### Eligibility

For a push, `.github/scripts/select-ports.sh` in `publish` mode starts with changed versions
still in the tree.  It adds every version of each dependency, transitively, then keeps only
versions with a `package.sha256`.  **Even a change to a version without a checksum can select
a dependency for upload.**  A removal alone selects nothing with a known comparison base.
Without a base, including on a dispatch, the script considers every version with a checksum.

Preparation has no registry read access during the private alpha.  It verifies dependencies
from the selection, even when the registry already holds them.  Verification fails if no
selected version satisfies a required dependency.  If a corrected dependency has yet to ship
via `all`, the dependent can pass against that correction while consumers still get the older
package.

### Failures

A failed or cancelled upload may have succeeded for some versions, even if a response was
lost.  Check the run and any available receipts before retrying.  A `new` retry
skips versions already held and can reclaim an upload the registry released before the
archive arrived.

- If only `publish` failed, rerunning that job reuses the tools, packages and record.  The
  artifacts last one day.  After they expire, a fresh `new` dispatch can include other versions.
- If no macOS runner is available, `prepare-macos` can be cancelled after about 15 minutes.
  No upload starts.  An authorized retry needs a runner in time for `publish` to start while
  the artifacts are available.
- A build or consumer test failure on Linux or macOS stops the whole upload.  Fix or remove
  the affected port through review, then check the new selection before a fresh dispatch.

### Freshness

Just before a `new` upload, `fresh-ports.sh` compares each selected directory with `main`.
It warns and omits any version changed or removed since the run's commit.  Other changes
leave the selection intact.  Check the later push run for a missed upload.  If it failed
or publishing was off, an authorized `new` dispatch can pick up the missing version.
A change after the check can still leave the earlier bytes in the registry.  Only `all`
can correct them.

### Dependents and verification

The registry can accept a package before its dependencies are verified.  Consumers can
resolve it only after verification of the package and its dependencies.  The
**Registry Verify** workflow in `cabinpkg/cabin` runs every five minutes.  Publish does not wait for
its verdict.

### Enabling and disabling

Keep publishing off until a maintainer authorizes it.  Changing the repository variables
requires admin access.  Both `gate` and `publish` check the exact lowercase value `true`.

- `PORTS_PUBLISH_ENABLED` controls every upload.  With any other value, a publishing
  dispatch fails before building and a push that reaches `gate` stops there.
- `PORTS_AUTO_PUBLISH` is also required for pushes.  Unset, empty or `false` starts no job.
  GitHub compares strings without regard to case, so `TRUE` starts `gate` but fails its
  exact check.

For manual uploads only, **first ensure `PORTS_AUTO_PUBLISH` is off**.  Restoring
`PORTS_PUBLISH_ENABLED` to `true` also re-enables push uploads if both are `true`.
Review what merged while publishing was off before authorizing a catch-up `new` dispatch.
Set `PORTS_AUTO_PUBLISH` to `true` only when automatic first uploads are authorized.

To stop all uploads, unset `PORTS_PUBLISH_ENABLED` or change its value.  To stop pushes only,
do the same for `PORTS_AUTO_PUBLISH`.  The `publish` job reads the variables at job start.
A running job can finish unless cancelled.  Disabling publishing never retracts an upload
or schedules a retry.

### Registry wipe

The workflow never wipes, yanks or restores packages on its own.  The registry is the only
record of prior uploads.  After a wipe, a `new` dispatch can publish the entire eligible catalog.
