# Cabin Foundation Ports

This repository holds the curated **foundation ports** of
[Cabin](https://github.com/cabinpkg/cabin), a package manager and build system for C and C++.  A
foundation port makes an existing C/C++ library that does not yet ship its own `cabin.toml`
available through Cabin: it pins the library's upstream source archive and describes how Cabin
builds it.  The Cabin registry holds the published ports as `cabin-ports/<name>` packages.

Foundation ports help bootstrap the Cabin ecosystem.  We verify each package when we publish it.
We make no commitment to maintain it, update it to new upstream versions, or keep it compatible
with future toolchains.

## Using foundation ports

You depend on a foundation port the way you depend on any registry package, by its scoped name:

```toml
[dependencies]
"cabin-ports/zlib" = "=1.4.0"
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
.github/scripts/                  the workflows' scripts
```

`<prefix>` is the first two characters of the port's name, as in `ports/zl/zlib/1.3.1/`.
[CONTRIBUTING.md](CONTRIBUTING.md) ("Port layout") describes a port's files.  `cabin publish`, from
the pinned Cabin commit, rebuilds every port from its upstream archive and runs its consumer tests.
The registry gets the complete sources of each version whose sources the maintainers have reviewed
([docs/publishing.md](docs/publishing.md), "Source distribution").

## Contributing

Contributions of new ports and of fixes to existing ports and the tooling are currently limited only
to maintainers.  The catalog is curated rather than open to every library: each port is reviewed for
whether it fits Cabin's build model and meets the rules in [CONTRIBUTING.md](CONTRIBUTING.md) - what
belongs in the catalog, pinned sources, fidelity to upstream, and licenses and notices.

Maintainers will find the CI and Cabin-revision procedures in
[docs/maintaining.md](docs/maintaining.md) and the publishing system in
[docs/publishing.md](docs/publishing.md).

## License

The scripts and workflows of this repository are licensed under [Apache-2.0](LICENSE).  Each
ported library remains under its own upstream license.  A port's `license` states those terms as
upstream does, a best effort and not a legal clearance, and whoever redistributes a library's
sources or what they build meets its licenses (see
[Licenses and notices](CONTRIBUTING.md#licenses-and-notices)).
