# Contributing

This guide covers adding a foundation port, correcting one, and the checks a pull request must
pass.  Cabin's documentation is the specification this guide builds on:
[Foundation ports](https://cabinpkg.com/docs/foundation-ports/) defines the port contract and
[`[package.upstream]`](https://cabinpkg.com/docs/manifest/#packageupstream) the provenance table
every port declares.

## What belongs here

A foundation port adapts an important existing C/C++ library - one that does not yet ship a
native `cabin.toml` - to Cabin's build model.  The catalog is curated, and foundation ports are:

- **not** Cabin's public registry;
- **not** a submission queue for arbitrary C/C++ libraries;
- **not** a mechanism for distributing pre-built binaries or compiled artifacts;
- **not** a place for a build script where a manifest can describe the library - most ports only
  describe a library whose source layout fits Cabin's target model (a list of sources plus
  include directories), optionally placing a prebuilt file with a static
  `[[package.upstream.copy]]` step or correcting one with a declared byte-exact patch.  A port
  carries a [build script](#build-scripts) only when that model cannot build the library.

A foundation port should be **retired** once its upstream project ships and maintains a native
`cabin.toml`.

## Port layout

Every `ports/<prefix>/<name>/<version>/` directory holds a single `cabin.toml` carrying the
canonical scoped identity (`cabin-ports/<name>`) and a complete `[package.upstream]` block, plus its
`patches/` when it declares any, its build script when it has one, and its `tests/` consumer tests:

```
ports/<prefix>/<name>/<version>/
  cabin.toml   the manifest
  patches/     unified diffs declared by [package.upstream].patches, if any
  build.c      the build script (or build.cpp), if any
  tests/       the consumer test (main.cc, main.c) and consumer packages; never published
  package.sha256  the checksum of its source package, once cleared; never published
```

`<prefix>` is the first two characters of the name, or the whole name when it has only one: zlib
1.3.1 lives in `ports/zl/zlib/1.3.1/`, and a port named `z` in `ports/z/z/`.  The prefix only
groups directories; it is not part of the package identity.  CI fails any other directory or file
above a version directory, and a manifest that declares another name or version than its directory
names.

The manifest, the patches, and the build script are the port's
[recipe](https://cabinpkg.com/docs/artifacts/#recipes), from which its
[source package](docs/maintaining.md#source-packages) is made: editing them - even a comment in
`cabin.toml` - can change the published archive.  `tests/` is never published.  Cabin's
[anatomy of a foundation port](https://cabinpkg.com/docs/foundation-ports/#anatomy-of-a-foundation-port)
lists what the manifest may declare.

`package.sha256` marks a version whose complete sources the maintainers have reviewed for
distribution ([Source review](#source-review)), and names the archive they reviewed.  CI then also
verifies the version as a source package, and only such a version is published.

A `library` target that embodies a well-known native library claims its identity with
[`links`](https://cabinpkg.com/docs/manifest/#links) (`zlib` claims `"z"`), judged against
upstream conventions.  Header-only ports claim nothing, and an alternative implementation with its
own symbol namespace claims its own identity (`miniz` claims `"miniz"`, not `"z"`).

## Upstream sources

Ports reach consumers as published `cabin-ports/*` registry packages
([Source distribution](docs/publishing.md#source-distribution) describes what they hold); nothing
here is consumed from a user's manifest directly.

To rebuild a port's sources, Cabin downloads the archive, verifies its pinned checksum, safely
extracts it, applies the declared `[[package.upstream.copy]]` steps, creates the declared
`[package.upstream].empty-files`, and then applies the declared `[package.upstream].patches` as
byte-exact unified diffs.

- Sources must be pinned by URL and SHA-256.  Floating references (`latest`, branches, tag-only
  without integrity) are rejected.
- Cabin itself runs no upstream build system: no CMake, Autotools, Meson, Make, or `configure`.
  Only a port's own [build script](#build-scripts) can run one.

### Placing prebuilt files with `[[package.upstream.copy]]`

Some libraries ship a build-time file under a name the compiler does not expect - for example,
libpng ships its configuration as `scripts/pnglibconf.h.prebuilt`, which its build normally copies
to `pnglibconf.h`.  A port declares that placement declaratively:

```toml
[[package.upstream.copy]]
from = "scripts/pnglibconf.h.prebuilt"
to = "pnglibconf.h"
```

Each step copies one already-present file in the extracted source to a second in-tree location.
Both paths are validated as relative paths inside the source tree, the copy runs after extraction
and before the manifest is written (so the committed `cabin.toml` always wins), and the source file
is covered by the archive's pinned SHA-256.  This is a **static file copy**, not a build script: it
cannot run commands or read anything outside the extracted archive, and the only content it
writes that the archive does not hold is a [filled template](#filling-a-template-with-fill).

### Filling a template with `fill`

Where upstream's build writes a file from a template - CMake's `configure_file`, or the `@NAME@`
placeholders Meson and Autoconf also substitute - a copy step that carries a `fill` table writes
the bytes that build would:

```toml
[[package.upstream.copy]]
from = "src/h3lib/include/h3api.h.in"
to = "include/h3/h3api.h"
fill = { H3_VERSION_MAJOR = "4", H3_VERSION_MINOR = "6", H3_VERSION_PATCH = "0" }
```

The table names every placeholder and `#cmakedefine` the filled file uses and nothing else, so a
release that adds or drops one fails to rebuild until the manifest follows
([Filling a template](https://cabinpkg.com/docs/manifest/#filling-a-template) lists the forms).
A changed value fails nothing: take each one again for a new version, from upstream's build files
and not from one machine's configured output.

A filled file is the same on every machine, so never fill in one platform's answer where
upstream's build probes the platform or the compiler:

- A placeholder that stands only in `#if` lines (`#if @HAVE_FORK@`) takes a preprocessor test,
  such as `HAVE_FORK = "!defined(_WIN32)"`.  Put a test with an operator between operands, such as
  `||` or `==`, in parentheses: `#if !@NAME@` would otherwise negate only the first operand.
- A macro that upstream's `#define NAME @NAME@` defines either way, as 1 or 0, and that every
  reader uses only in `#if` takes a parenthesized expression without `defined`, which a macro must
  not expand to there.  A name the compiler does not define counts as 0 in it: under MSVC
  `(__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)` is true.  Test for big endian with
  `(__BYTE_ORDER__ != 0 && __BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)`, and for little endian with
  `(__BYTE_ORDER__ == 0 || __BYTE_ORDER__ != __ORDER_BIG_ENDIAN__)`.  A test against
  `__ORDER_LITTLE_ENDIAN__` alone can fail in an installed header: a header that the consumer
  includes earlier may define that name but not `__BYTE_ORDER__`.
- Any other value that differs between platforms or compilers needs a patch that states the test.
  So does one at a `#cmakedefine01`, which takes only `true` or `false`.  At a `#cmakedefine` only
  `false` leaves the macro undefined: any string, a test or `"0"` included, defines it on every
  platform.

A header that only the package's own sources read takes such values from the manifest's `defines`
where they can give them, as the next section describes.

### Creating empty files with `empty-files`

Some sources include a header that upstream's build generates and that the package's own sources
alone read, such as a `config.h`.  When the archive does not hold that path and the manifest's
`defines` give every macro the header would define that those sources read, the port creates it
empty instead of filling or patching one in:

```toml
[package.upstream]
# ... url / checksum / format / strip-prefix ...
empty-files = ["config.h"]
```

A generated header that consumers include, directly or through an installed header, stays a file
that defines the macros they or the package read: a filled template, or a patch that adds it.  Do
not move those macros to `interface-defines` unless upstream's build passes them to consumers: a
definition on the command line reaches every file a consumer compiles, whether or not it includes
the header.

### Correcting sources with `[package.upstream].patches`

Use unified diffs under the port's `patches/` directory for build or portability fixes that a
copy step cannot express and for the missing texts described in
[Licenses and notices](#licenses-and-notices).

```toml
[package.upstream]
# ... url / checksum / format / strip-prefix ...
patches = ["patches/0001-fix-msvc-build.patch"]
```

Patches apply in declared order, after every copy step, and application is byte-exact: fixed `-p1`
strip, no fuzz, no offset search, no newline normalization, text diffs only.  Like the copy steps,
this is declarative transformation, never a script; a patch that does not apply fails the
materialization.  `.gitattributes` keeps Git from converting their line endings, so never
normalize, re-wrap, or regenerate a committed patch.  See
[`[package.upstream]`](https://cabinpkg.com/docs/manifest/#packageupstream) for the full rules.

## Build scripts

Most ports need none.  A port carries a [build script](https://cabinpkg.com/docs/build-scripts/)
only when Cabin's target model cannot build the library, because its upstream build configures
or generates what it compiles, or when the library needs a system library that the catalog has
no port of.  A library a manifest can describe stays a plain port built from its
sources, whether or not systems install it.  Cabin compiles the script and runs it confined
before it builds the package, on every machine that builds it, so the port and every port that
requires it build only
[where Cabin confines a script](https://cabinpkg.com/docs/build-scripts/#confinement).

- The script is the port's own `build.c` or `build.cpp`, beside its `cabin.toml`: a file of the
  recipe, published with it.  Cabin refuses a root `build.c` or `build.cpp` that upstream's
  archive or a patch supplies.
- The manifest's comments say what the script does and what it needs of the machine: a system
  library and the oldest version of it the script accepts, a tool such as `perl` or `make`.  The
  build names what is missing and fails.  A script reaches no network and builds none of the
  tools it asks of the machine.
- Where systems install the library, the script supplies the system's copy by default, found as
  Cabin's
  [package for a system library](https://cabinpkg.com/docs/build-scripts/#a-package-for-a-system-library)
  finds it - the installation `CABIN_SDK_<NAME>_DIR` names, or else what pkg-config finds - and
  the library built from the port's own sources under a feature named `vendored`.  A port between
  it and a consumer passes the choice on with a feature named `vendored-<name>`
  (`vendored-openssl`).  What the default build links is the machine's library, not the port's
  version of it, so a port that requires it uses only what the oldest accepted version has.
- A library that needs a system library the catalog has no port of, as Boost.Python needs Python,
  takes it from a target of the port's own: a `library` target without sources, which the script
  supplies the same way and offers no `vendored` build of, and which the port's library requires
  with `public = true`.  The package then has two library targets, so whatever requires it names
  the one it means (`cabin-ports/boost-python:boost_python`).
- The default build has to work on Linux, macOS, and Windows, and to pass CI and the publish
  workflow's verification on runner images that hold the library.  Where pkg-config does not supply
  it there, the workflows set the port's `CABIN_SDK_<NAME>_DIR` first, in a pull request of their own.
- A script may run upstream's own build (`Configure`, `make`) on the port's sources where the
  manifest would otherwise have to restate it.  [Upstream fidelity](#upstream-fidelity) holds for
  that build as for any target: the configuration upstream intends, with nothing left out to make
  it pass.
- Where a platform cannot run a build the script offers under a feature, the manifest says so and
  the script fails there with a message.
- A port takes no other port as a build dependency yet.
- The consumer test covers the default build of the port's libraries.  Each other feature the
  script reads needs a [consumer package](#consumer-packages) that requests it.

## Upstream fidelity

- Preserve upstream functionality and intended build semantics.  Never omit required sources,
  disable features, introduce stubs, or weaken tests merely to make a port pass CI.  Document
  limitations explicitly, for example in a `cabin.toml` comment; a library whose required build
  model Cabin cannot represent is not ported.
- Limit patches to fixes strictly necessary to build the port through Cabin and the texts
  required under [Licenses and notices](#licenses-and-notices).  Never change upstream features
  or behavior.
  Upstream bugs and quality concerns are not a reason to patch; document a limitation instead
  when it matters to consumers.
- **Keep the recipe minimal.**  A port is a thin layer over upstream's archive: each adaptation
  takes the first of a manifest setting, a copy step ([Upstream sources](#upstream-sources)), a
  patch, or a [build script](#build-scripts) that can express it, except where a script may run
  upstream's own build.  Use a copy step's `fill` for templates.  Where
  [`fill` cannot state a value](#filling-a-template-with-fill) or read the template, a copy step
  places it and the patch edits only what the fill-in changes, unless a patch that adds the
  whole file is smaller.  Never import upstream or third-party code in a patch.  The only
  upstream files a patch may copy unchanged are the missing
  [license texts and notices](#licenses-and-notices) a copy requires.
  A consumer test carries only the inputs it needs that the package does not include, with
  their origin and notices.  Every patch has a purpose its `cabin.toml` states, and a published
  version's manifest and patches stay as they are for a cosmetic change such as rewording a
  comment.
- Verify dependencies, public include paths, link requirements, platform assumptions, and
  upstream checksums, and declare the license terms upstream states
  ([Licenses and notices](#licenses-and-notices)).

## Licenses and notices

A port in the catalog is a recipe, and the registry distributes the package made from it once its
sources have been reviewed ([Source review](#source-review)).  A port keeps upstream's license
files and notices intact and declares the package's terms as upstream states them.  It adds a
license text or notice that upstream's archive lacks only where the package made from it needs one.
A user who redistributes sources, a vendor directory, or what they build meets the licenses of what
they redistribute.

A port's license information is a best effort that relies on upstream's own statements.  It is
not legal advice, and no review certifies it: a port does not promise that its `license` is
complete or that the package's terms suit a consumer's product.  Consumers assess their own use.
Whoever contributes a port, a patch, or a build script answers for what they submit and for having
the right to submit it.  Before publication, maintainers [review the sources](#source-review)
for permission to redistribute them and for the texts and notices that must accompany them.

- **Rely on what upstream declares.**  A port's terms come from upstream's license and notice
  files, the headers of the files the package includes, and the third-party terms upstream
  documents: a vendored directory's license file, a README or NOTICE section, a header that
  names another project's license.  When upstream identifies material copied or adapted from a
  named source, check the lines concerned and that source's terms.  A credit for an idea or an
  algorithm alone adds no term.  Routine review does not require searching for uncredited copies,
  reconstructing authorship or comparing unrelated codebases.
- **Keep what upstream ships.**  The package keeps upstream's license and notice files; when
  `[package] include` narrows the package's files, keep those files among them.
  Never edit an upstream file to move or tidy its license information, and never remove a
  copyright line or credit.  One edit stays because licenses require it: a patch that changes a
  file whose license makes changed files say so (such as Apache-2.0, the GPL family, Zlib, and
  Creative Commons BY) adds that statement, with the date of the change, to the file as one
  comment line.
- **Add only the texts a copy requires.**  Check which license texts and notices must accompany
  a copy of the packaged files.  If upstream ships a required text, keep it in the package.  If
  upstream omits it, add that text in a separate file with a patch.  Leave upstream's files intact.
  If the port uses `[package] include`, cover both the new file and the patch itself in that list.

  In a comment on `patches`, identify the source of the text.  Use the project the code comes from
  or the license publisher.  Copy a published file unchanged and record its SHA-256.  Copy text
  from a page or comment word for word.  If the text leaves the year or holder blank, include the
  copyright notice the source states alongside it.  If a license specifies attribution details
  without prescribing wording, supply those details.  Add no other attribution for upstream's code.

- **Keep notices for the recipe in the manifest.**  The manifest, a build script or a patch
  (including context and removed lines) may itself contain code that requires a notice with a
  copy.  Keep that notice in `cabin.toml` comments under a line naming the file, code and
  license clause.

- **`license` is metadata.**  The `[package] license` SPDX expression describes the package Cabin
  makes from the recipe - upstream's files as `include` selects them, with the port's patches
  applied - never the recipe's own files: `AND` between components under different terms, `OR`
  where upstream offers a choice, `WITH` for an exception.  It has no term for a file the package
  does not include; where tests, docs, or tools carry other terms, prefer narrowing
  `[package] include` to declaring them.  Generated build-system files that ship beside the
  sources but that the port does not compile (`Makefile.in`, `configure`) keep their notices and
  add no term.  Do not repeat a term, and drop an `OR` group when one of its alternatives is
  already required: `MIT AND (BSL-1.0 OR MIT)` is `MIT`.  Those are the only simplifications:
  never drop a term upstream documents for a component the package includes just to shorten
  the expression to the top-level license.  The expression stands in for no notice that a
  license requires, and resolves no incompatibility.
- **Record a concrete concern once.**  A specific, credible problem that is already known - a
  header that contradicts `LICENSE`, code upstream says it copied from a named project known to
  be under other terms, a rights holder's report - gets one disposition in the pull request
  that meets it: a term in `license` where the evidence at hand supports one; no change where
  that evidence settles the concern, or a decision under the next rule.  Keep apart
  what upstream states, what a comparison found, and what is unresolved.  Write no conclusion
  of law into a manifest: not that code is or is not copyrightable, and not that a use is
  permitted.  A resemblance nobody has substantiated is not a licensing fact: it adds no term
  and keeps no version out.  Size alone never shows that a copy is permitted, and no code is
  relabeled to keep a version in the catalog.
- **Resolve doubts about redistribution before acceptance.**  Check what Git distributes,
  including tests, patches, context and removed lines, separately from what the prepared source
  package contains.  Both checks cover files even when no build compiles them.  Investigate
  concrete concerns such as unclear permission to redistribute, contradictory declarations,
  incompatible terms or a required notice that cannot be supplied.  A license family alone
  gives no grounds for exclusion.

  Prefer a straightforward fix, such as supplying a missing notice.  Omit a file with
  `[package] include` only after verifying that no supported build or test needs it.
  Check the result in the actual archive and retest the affected consumers.

  If a concrete obstacle or doubt about redistribution remains after a focused check,
  decline the port or [remove it](#published-versions) in full.  A publication hold or
  deletion of `package.sha256` alone is insufficient.  The maintainers decide removals
  and any exception for particular versions.

  For a widely used port with an unresolved question about the package, the maintainers may
  decide individually to keep its recipe only if the files in Git can be redistributed with
  all required notices.  Record the open point in `cabin.toml`.  The exception requires the
  affected version to have no `package.sha256`.
  If it or a version that requires it already has one, stop publication and refer both
  to the maintainers before proceeding ([Eligibility](docs/publishing.md#eligibility)).
  Keep the package unpublished until the concern is resolved and the sources pass review.

### Source review

Before adding or updating `package.sha256`, a maintainer reviews the results of the file-by-file
checks and approves the exact archive for distribution.
Check that each file has stated permission for redistribution and that the package carries every
required license text and notice.  Compare the original and
[prepared manifests](docs/maintaining.md#source-packages) for any lost notices.
If a required file was left out, list it in `[package] include`.  If upstream omitted a required
text, follow [Licenses and notices](#licenses-and-notices).

Rely on the license upstream declares by default.  References, inspiration, independent
implementations of published algorithms and credits alone do not block publication.  Where
redistribution is permitted and the package can meet the terms, declare them in `license` and
supply any required notices.

Keep the version unpublished while a material question about permission or a required notice
remains open.  Apply [Licenses and notices](#licenses-and-notices) to decide whether the port
can stay in the catalog.  If the archive bytes change, repeat the review before recording the
new checksum reported by CI.

## Consumer tests

`cabin publish` verifies a port by its
[consumer tests](https://cabinpkg.com/docs/package-format/#consumer-tests): it rebuilds the
package from the recipe as a registry consumer would, builds a generated consumer package against
it, and runs that package's test programs.  The port's consumer test is such a program, so a new
port must include a meaningful one that exercises a real public API and checks its behavior.  An
empty `main` or a compile-only smoke test is not sufficient evidence of correctness.

The generated consumer links the libraries the port builds by default.  It builds a default
`executable` target and does not run it: a [consumer package](#consumer-packages) does, as one
that requires the port as a build dependency.  A port that builds no library has that consumer
package for its consumer test, and no `tests/main.cc`.

`tests/main.cc` is the C++ consumer, which a port has unless every library target its default
features enable declares `interface-cxx-standard = "none"`.  `tests/main.c` is the C consumer,
which a port has when one of those targets declares, itself or through the package, an
`interface-c-standard` other than `"none"`, or no C++ interface.  A consumer the port needs and
lacks fails the verification, and so does one it has and does not need.  Keep C first-class
alongside C++: a port with a C interface tests it from C too.

### Consumer packages

A directory of `tests/` that holds a `cabin.toml` is a consumer package: a whole Cabin package
that depends on the port, whose `test` targets the verification builds against the rebuilt port
and runs after the generated consumer's.  It tests what the generated consumer cannot: a
non-default feature of the port, a port required as a build dependency, a consumer that has a
build script of its own.

```toml
# ports/ex/example/1.0.0/tests/tls/cabin.toml
[package]
name = "tls"
version = "0.0.0"
c-standard = "c11"

[dependencies]
"cabin-ports/example" = { version = "=1.0.0", features = ["tls"] }

[target.tls]
type = "test"
sources = ["src/main.c"]
deps = ["cabin-ports/example"]
```

The package requires exactly the port's version, as above: the verification fails one that builds
another version of the port, or does not build the port at all.  Beside its port, a consumer
package requires only what the port requires with its default features: nothing else is sure to
be verified with it, a dependency that only a non-default feature of the port brings in included.
CI fails one that requires a package the port does not declare.  Like a consumer test, it must
check behavior.  For a port that builds a library it adds to `tests/main.cc` or `tests/main.c`
without replacing it.

Where what a consumer package tests does not exist on a platform, its entry on the port goes in a
`[target.'cfg(...)'.dependencies]` table.  The verification skips a consumer package on a machine
that meets the condition of none of its entries on the port.  At least one test must run on every
platform CI checks, so a port without a library needs a consumer package that runs on each.

## Checks

Install the pinned `cabin`, then verify a port as CI does: `cabin publish --dry-run` stages its
recipe, rebuilds the package from the upstream archive, and runs its consumer tests.  The
registry directory holds nothing, so a port that depends on others is verified together with them:

```console
$ rev="$(.github/scripts/cabin-rev.sh)"
$ cargo install --locked --debug --git https://github.com/cabinpkg/cabin --rev "$rev" cabinpkg --root target/pinned-cabin
$ target/pinned-cabin/bin/cabin publish --dry-run --registry-dir target/registry --manifest-path ports/zl/zlib/1.3.1/cabin.toml
```

The verification downloads each pinned upstream archive once into Cabin's cache.  The consumer
tests run upstream's code with your access, unconfined.  On Linux the consumer packages that talk
to a database server or run an OpenCL kernel fail without the servers
[CI](docs/maintaining.md#ci) starts on `127.0.0.1` and the OpenCL implementation it installs.

A change to `.github/scripts/`, `.github/workflows/`, or `tools/` must also pass the `lint` job's
steps for it;
[CI](docs/maintaining.md#ci) shows how to run them locally.

On a branch, the scripts CI runs select and verify what the branch changes, compared with where it
starts; without `PORTS_CHANGED_SINCE` they verify every port:

```console
$ export RUNNER_TEMP="$PWD/target" PORTS_CHANGED_SINCE="$(git merge-base HEAD origin/main)"
$ .github/scripts/port-table.sh target/pinned-cabin/bin/cabin >target/ports.jsonl
$ .github/scripts/check-layout.sh target/ports.jsonl target/pinned-cabin/bin/cabin
$ .github/scripts/select-ports.sh target/ports.jsonl >target/selected
$ .github/scripts/verify-ports.sh target/pinned-cabin/bin/cabin target/selected --registry-dir target/registry
```

Run that before opening a pull request.  A selective run proves only the selection it prints,
and the generated consumer enables default features only, so a non-default feature is validated
only by a consumer package that requests it.
[Selective verification](docs/maintaining.md#selective-verification) describes what each change
selects, and [CI](docs/maintaining.md#ci) what pull-request CI runs.

## Pull requests

- Prefer one port per pull request.  Merge prerequisite ports separately before their dependents,
  and keep unrelated ports, shared tooling changes, and Cabin revision updates out of a port's
  pull request.
- Every change lands through a pull request and the merge queue as one squash commit; commit
  subjects follow [Conventional Commits](https://www.conventionalcommits.org/) (for example,
  `feat(ports): add zlib 1.3.1`).
- A pull request merges only once CI passes on every platform it checks
  ([CI](docs/maintaining.md#ci)) and review approves it.  Never weaken a check to make a port
  mergeable.
- What the registry gets of the catalog is under
  [Eligibility](docs/publishing.md#eligibility).  Upstream bugs and
  vulnerabilities short of a concrete critical security risk, quality concerns and open technical
  questions keep no version out.  Investigate and fix packaging problems as above.  Only a
  blocker packaging cannot resolve - a concrete critical security risk, a failure to produce a
  valid package, or a problem under [Licenses and notices](#licenses-and-notices) - keeps a
  version out of the catalog ([Published versions](#published-versions)), and the pull request
  that declines or removes it states the evidence, the remediation attempted, and the exact
  blocking condition.

## Published versions

A published version is immutable, so a correction to a published port ships as a
[packaging revision](https://cabinpkg.com/docs/foundation-ports/#packaging-revisions) of the same
upstream version.  Keep such a correction in its own pull request, not folded into unrelated work;
merging it publishes nothing by itself, since only a full `all` publish uploads packaging revisions
([Publishing](docs/publishing.md)).

Retiring a specific *version* of a foundation port removes `ports/<prefix>/<name>/<version>/`;
retiring an entire port removes the whole `ports/<prefix>/<name>/` directory.

When a blocker arises after acceptance ([Pull requests](#pull-requests)), remove the affected
versions and any versions that require them.  For a redistribution problem or unresolved
doubt, remove the entire port unless the maintainers decide otherwise under
[Licenses and notices](#licenses-and-notices).  Check for compatible alternatives and remove
dependents first or together with their prerequisites.  State the evidence and wait for the
maintainers' removal decision.  Report any affected published revision separately.

### Restoring the SlickQuant ports

The release archives for `slick-queue` 2.3.0 and `slick-stream-buffer` 2.1.0 returned HTTP 404
from both GitHub and codeload.  Searches of public forks, the Internet Archive and source caches
found no copy matching either pin.  A build with an empty cache cannot fetch either archive.
To restore one, recover its recipe and consumer test from `99854af37`, verify a fresh public
download against the original SHA-256 and run the [checks](#checks).
