#!/usr/bin/env bash
# Usage: check-layout.sh TABLE CABIN
#
# Fails unless every committed file under `ports/` is a regular file in
# a version directory, `ports/<prefix>/<name>/<version>/`, that holds a
# `cabin.toml` and whose <prefix> is the first two characters of <name>,
# and each port of TABLE, port-table.sh's output, declares
# `cabin-ports/<name>` at <version>.  The other scripts find a port by
# that path, so a port outside it would be neither verified nor
# published.  It also fails a consumer package, `tests/<dir>/cabin.toml`,
# that requires a package its port does not, or that depends by path on a
# package CABIN's `metadata` does not read: the scripts take what a port's
# verification reads from its `needs` alone.
set -euo pipefail

table=$1
cabin=$2
errors="$(mktemp)"
{
  git -c core.quotePath=false ls-files ports | awk -F/ \
    -v where=" is outside a port's version directory, ports/<prefix>/<name>/<version>/" '
    { paths[NR] = $0 }
    NF == 5 && $5 == "cabin.toml" && $2 == substr($3, 1, 2) { ports[$1 "/" $2 "/" $3 "/" $4] = 1 }
    END {
      for (i = 1; i <= NR; i++) {
        split(paths[i], part, "/")
        if (!((part[1] "/" part[2] "/" part[3] "/" part[4]) in ports)) print "::error::" paths[i] where
      }
    }'
  # Cabin copies what a link in `tests/` points at, which can be another
  # port's file, and on a case-insensitive file system reads a `Tests/` or
  # `Cabin.toml` that the scripts do not.
  git -c core.quotePath=false ls-files --stage ports | awk -F '\t' '
    $1 !~ /^100(644|755) / { print "::error::" $2 " is not a regular file" }
    {
      n = split($2, part, "/")
      for (i = 1; i <= n; i++) {
        name = tolower(part[i])
        if ((name == "tests" || name == "cabin.toml") && part[i] != name) print "::error::" $2 " does not spell " name " in lower case"
      }
    }'
  jq -r '(.manifest | split("/")) as $path
    | select(.name != "cabin-ports/\($path[2])" or .version != $path[3])
    | "::error::\(.manifest) does not declare cabin-ports/\($path[2]) \($path[3]), as its directory does"' "$table" |
    tr -d '\r'
  # Cabin skips a dotfile of `tests/`.
  git -c core.quotePath=false ls-files --cached --others --exclude-standard \
    ':(glob)ports/*/*/*/tests/*/cabin.toml' ':(glob,exclude)ports/*/*/*/tests/.*/cabin.toml' |
    while IFS= read -r consumer; do
      # Listed, but removed from the working tree.
      if [[ ! -f $consumer ]]; then
        continue
      fi
      # Verification reads the registry without the consumer's patches.
      "$cabin" metadata --no-patches --manifest-path "$consumer" </dev/null |
        jq -r --arg consumer "$consumer" --slurpfile table "$table" '
          (reduce .packages[] as $package ({}; .[$package.name] = $package)) as $local
          | ($consumer | split("/")[:4] + ["cabin.toml"] | join("/")) as $manifest
          # What verification builds: the consumer package, with its
          # dev-dependencies, and the local packages it reaches by path,
          # without theirs.  Other workspace members are not resolved.
          | def uses: .is_root as $root | .dependencies[] | select($root or .dependency_kind != "dev");
          [$local[] | select(.is_root) | recurse(uses | select(.kind == "path") | $local[.name] // empty) | uses] as $uses
          # `metadata` does not read the package a path dev-dependency names.
          | ([$uses[] | select(.kind == "path") | .name] - ($local | keys) | unique[]
            | "::error::\($consumer) depends by path on \(.), whose requirements `cabin metadata` does not read"),
          ($table[] | select(.manifest == $manifest)
            | [$uses[] | select(.kind == "version") | .name] - .needs - [.name]
            | unique[]
            | "::error::\($consumer) requires \(.), which \($manifest) does not (CONTRIBUTING.md, \"Consumer packages\")")'
    done | tr -d '\r'
} >"$errors"
cat "$errors"
[[ ! -s $errors ]]
