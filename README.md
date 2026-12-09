# Cabin Foundation Ports

This repository holds the curated **foundation ports** of
[Cabin](https://github.com/cabinpkg/cabin), a package manager and build system for C and C++.  A
foundation port makes an existing C/C++ library that does not yet ship its own `cabin.toml`
available through Cabin: it pins the library's upstream source archive and describes how Cabin
builds it.  Each port is published to the Cabin registry as a `cabin-ports/<name>` package.

## Using foundation ports

You depend on a foundation port the way you depend on any registry package, by its scoped name:

```toml
[dependencies]
"cabin-ports/zlib" = "=1.3.1"
```

Consumers use the published registry packages, never the port definitions in this repository.
[cabinpkg.com](https://cabinpkg.com) lists the packages the hosted registry serves to everyone;
the registry is in private alpha, so it does not yet serve foundation ports to the public.  Cabin's
[Foundation ports](https://cabinpkg.com/docs/foundation-ports/) documentation explains how ports
are consumed and the rules a port meets.

## Repository structure

```
ports/<prefix>/<name>/<version>/  one port: cabin.toml, optional patches/, build script, and tests/
.github/cabin-rev                 the Cabin commit whose `cabin publish` checks and publishes them
.github/workflows/                CI (ci.yml) and publishing (publish.yml)
.github/scripts/, tests/          the workflows' scripts and their tests
```

`<prefix>` is the first two characters of the port's name, as in `ports/zl/zlib/1.3.1/`.

- `cabin.toml` is the manifest the port publishes: the package identity, the pinned upstream
  archive in `[package.upstream]`, and the Cabin targets that build the library.
- `patches/` holds the unified diffs the manifest declares, for the rare port that needs a small
  correction to its upstream source.
- `build.c` or `build.cpp` is the build script of the rare port whose library a manifest cannot
  describe.
- `tests/` holds the port's consumer test, a small program built and run against the packaged
  port, and its consumer packages, whole packages whose tests run the same way.  It is never
  published.
- `cabin publish`, from the pinned Cabin commit, rebuilds every port from its upstream archive,
  runs its consumer tests, and publishes its recipe to the registry.

## Contributing

Contributions of new ports and of fixes to existing ports and the tooling are currently limited only
to maintainers.  The catalog is curated rather than open to every library: each port is reviewed for
whether it fits Cabin's build model and follows the principles below.  Start with
[CONTRIBUTING.md](CONTRIBUTING.md).

Maintainers will find the CI and Cabin-revision procedures in
[docs/maintaining.md](docs/maintaining.md) and the publishing system in
[docs/publishing.md](docs/publishing.md).

## Porting principles

- **Stay faithful to upstream.**  A port preserves the library's functionality and intended build
  semantics.  Patches are limited to what Cabin needs to build it and the notices the recipe
  itself requires, never feature changes.
- **Pin every source.**  Each port names its upstream archive by URL and SHA-256 checksum; floating
  references such as branches or `latest` are rejected.
- **Respect upstream licenses.**  A port is distributed as a recipe - its manifest and patches -
  and Cabin rebuilds the library from upstream's own archive, whose license files and notices
  stay intact.  `license` declares the library's terms as upstream states them, a best effort
  and not a legal clearance.  A port does not repair upstream's
  notices or make the library ready for redistribution: whoever redistributes its sources, a
  vendor directory, or what they build meets the licenses of what they redistribute.
- **Prefer native support.**  A port is retired once its upstream project ships and maintains its
  own `cabin.toml`.

## License

The scripts and workflows of this repository are licensed under [Apache-2.0](LICENSE).  Each
ported library remains under its own upstream license.
