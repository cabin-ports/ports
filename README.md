# Cabin Foundation Ports

Foundation ports let [Cabin](https://github.com/cabinpkg/cabin) projects use C and C++ libraries
that do not yet ship a `cabin.toml`.  The recipes here are public.  The hosted registry is in
private alpha and does not yet serve foundation ports to the public.  See the
[package catalog](https://cabinpkg.com/search/) on [cabinpkg.com](https://cabinpkg.com)
for publicly available packages.

## Using foundation ports

If the package is available in your registry, add a dependency by its scoped name.  This
example requires zlib 1.4.0 in `cabin.toml`.

```toml
[dependencies]
"cabin-ports/zlib" = "=1.4.0"
```

The quotes are required because the name contains `/`.  To link zlib, add
`"cabin-ports/zlib"` to the `deps` array of the target that uses it.

Cabin fetches a published source archive from the registry.  The
[zlib recipe](ports/zl/zlib/1.4.0/cabin.toml) in Git records the upstream URL and checksum
in `[package.upstream]` and lists the files Cabin selects.
See [Foundation ports](https://cabinpkg.com/docs/foundation-ports/) for local registries and
how the lockfile pins a packaging revision.

Before publishing a `cabin-ports` package, maintainers review its sources for redistribution
permissions and required notices, build the package and run its consumer tests.  These checks
apply to that version at publication.  There is no commitment to maintain it, track upstream
releases or support future toolchains.  Check upstream for updates and security fixes.

## Repository structure

```
ports/<prefix>/<name>/<version>/  one port: cabin.toml, optional patches/, build script, and tests/
.github/cabin-rev                 the Cabin commit used for checks and publishing
.github/workflows/                CI (ci.yml) and publishing (publish.yml)
.github/scripts/                  the workflows' scripts
```

The prefix is the first two characters of the name, or the whole name if it has one character.
For example, zlib 1.3.1 lives in `ports/zl/zlib/1.3.1/`.
See [Port layout](CONTRIBUTING.md#port-layout) for the files in a recipe and
[Source distribution](docs/publishing.md#source-distribution) for what goes into the registry.

## Contributing

Only maintainers can currently contribute ports, fixes or tooling.
[CONTRIBUTING.md](CONTRIBUTING.md) explains which libraries fit Cabin's build model and
how to prepare and test a port.

See [Maintaining](docs/maintaining.md) for CI and Cabin revision updates and
[Publishing](docs/publishing.md) for registry operations.

## License

The scripts and workflows in this repository are licensed under [Apache-2.0](LICENSE).
Each library keeps its upstream license.  A port's `license` is a best-effort description
of those terms, with no guarantee of accuracy.  Each publisher is responsible for the rights to
what they publish.  Anyone redistributing sources or builds must meet the applicable
[licenses and notices](CONTRIBUTING.md#licenses-and-notices).

Lines from upstream files in patches retain the terms described in the port's manifest,
and [LICENSES/](LICENSES/) contains the GNU GPL, LGPL and AGPL texts for those lines.
