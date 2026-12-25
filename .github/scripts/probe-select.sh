#!/usr/bin/env bash
# probe-select.sh TABLE REGEX: the ports whose manifest or patches match REGEX, and what they depend on.
set -euo pipefail
roots="$(mktemp)"
{ git grep -lE "$2" -- 'ports/*/cabin.toml' 'ports/*/patches/*' || true; } |
  sed -E 's#^(ports/[^/]+/[^/]+/[^/]+)/.*#\1/cabin.toml#' | sort -u >"$roots"
echo "matching: $(wc -l <"$roots")" >&2
jq -rs -L "$(dirname "$0")" --rawfile roots "$roots" 'include "ports";
  . as $all | listed($roots | split("\n")) | with_dependencies($all) | .[].manifest' "$1" | sort -u
