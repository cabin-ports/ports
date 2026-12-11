#!/usr/bin/env bash
# Usage: port-table.sh CABIN
#
# Prints one JSON object a line for each port version in the working
# tree: its `manifest`, the `name` and `version` that declares, and
# `needs`, the names of the packages it depends on outside its own
# tests.  CABIN's `metadata` reads the manifest; which version of a
# package a build uses stays its resolver's choice, so the other scripts
# take every version of a name.
set -euo pipefail

cabin=$1
manifests="$(mktemp)"
git -c core.quotePath=false ls-files --cached --others --exclude-standard \
  ':(glob)ports/*/*/*/cabin.toml' >"$manifests"
while IFS= read -r manifest; do
  # Listed, but removed from the working tree.
  if [[ ! -f $manifest ]]; then
    continue
  fi
  "$cabin" metadata --manifest-path "$manifest" </dev/null |
    jq -c --arg manifest "$manifest" '[.packages[] | select(.is_root)]
      | if length == 1 then .[0] else error("\($manifest) is not one package") end
      | {
        $manifest, name, version,
        needs: [.dependencies[] | select(.kind == "version" and .dependency_kind != "dev") | .name] | unique
      }' | tr -d '\r'
done <"$manifests"
