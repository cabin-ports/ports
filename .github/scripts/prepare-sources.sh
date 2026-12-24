#!/usr/bin/env bash
# Usage: prepare-sources.sh PREPARE LIST CACHE OUT
#
# Prepares the source packages of the port versions LIST names, one
# manifest a line: of those cleared for distribution as sources, whose
# directory holds a `package.sha256`.  PREPARE, tools/prepare-source,
# rebuilds each from the port and the upstream archive in CACHE, Cabin's
# cache.  The package goes to `OUT/<port>/source`, beside a copy of the
# port's `tests`, and its manifest to standard output.
set -euo pipefail

while IFS= read -r manifest; do
  port=${manifest%/cabin.toml}
  if [[ -f $port/package.sha256 ]]; then
    mkdir -p "$4/$port"
    "$1" "$port" "$3" "$4/$port/source"
    cp -R "$port/tests" "$4/$port/tests"
    echo "$4/$port/source/cabin.toml"
  fi
done <"$2"
