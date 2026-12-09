#!/usr/bin/env bash
# Usage: check-layout.sh TABLE
#
# Fails unless every committed file under `ports/` is in a version
# directory, `ports/<prefix>/<name>/<version>/`, that holds a
# `cabin.toml` and whose <prefix> is the first two characters of <name>,
# and each port of TABLE, port-table.sh's output, declares
# `cabin-ports/<name>` at <version>.  The other scripts find a port by
# that path, so a port outside it would be neither verified nor
# published.
set -euo pipefail

errors="$(mktemp)"
git -c core.quotePath=false ls-files ports | awk -F/ \
  -v where=" is outside a port's version directory, ports/<prefix>/<name>/<version>/" '
  { paths[NR] = $0 }
  NF == 5 && $5 == "cabin.toml" && $2 == substr($3, 1, 2) { ports[$1 "/" $2 "/" $3 "/" $4] = 1 }
  END {
    for (i = 1; i <= NR; i++) {
      split(paths[i], part, "/")
      if (!((part[1] "/" part[2] "/" part[3] "/" part[4]) in ports)) print "::error::" paths[i] where
    }
  }' >"$errors"
jq -r '(.manifest | split("/")) as $path
  | select(.name != "cabin-ports/\($path[2])" or .version != $path[3])
  | "::error::\(.manifest) does not declare cabin-ports/\($path[2]) \($path[3]), as its directory does"' "$1" |
  tr -d '\r' >>"$errors"
cat "$errors"
[[ ! -s $errors ]]
