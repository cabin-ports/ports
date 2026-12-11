#!/usr/bin/env bash
# Usage: verify-ports.sh CABIN TABLE LIST FLAGS...
#
# Verifies the port versions LIST names, one manifest a line, as
# `cabin publish --dry-run FLAGS` verifies what it would
# publish: it stages each recipe, rebuilds the package from it, and runs
# its consumer tests.  FLAGS name the registry a port reads what it
# depends on from, when that is not among the ports verified with it.
# Each `$RUNNER_TEMP/record-<n>.json` it leaves says what the builds
# resolved.
#
# One `cabin publish` verifies every port when a command line can name
# them all.  Otherwise each group of them is verified with what it
# depends on, from port-table.sh's TABLE, and a dependency of two groups
# twice.
set -euo pipefail

cabin=$1
table=$2
all="$(mktemp)"
sort -u "$3" >"$all"
shift 3
if [[ ! -s $all ]]; then
  echo "nothing to verify"
  exit
fi

# A quarter of what the system gives a command line and its
# environment, as a group grows by what it depends on.  Git Bash names
# no limit; Windows gives a command line 32767 characters.
limit="$(getconf ARG_MAX)"
if [[ ! $limit =~ ^[0-9]+$ ]]; then
  limit=32000
fi
flag='--manifest-path '
longest="$(awk '{ if (length($0) > n) n = length($0) } END { print n }' "$all")"
per=$((limit / 4 / (${#flag} + longest + 1)))
groups="$(mktemp -d)"
split -l "$per" "$all" "$groups/"

# Git Bash puts its own programs first on PATH (`/ucrt64/bin` and
# `/usr/bin`), where a port's test would load Git's copy of a library
# before the system's.  Cabin starts without them.
git_bash="/$(tr '[:upper:]' '[:lower:]' <<<"${MSYSTEM:-}")/bin:/usr/bin:"

n=0
for group in "$groups"/*; do
  n=$((n + 1))
  members="$group"
  if [[ $(wc -l <"$all") -gt $per ]]; then
    members="$(mktemp)"
    jq -rs -L "$(dirname "$0")" --rawfile group "$group" 'include "ports";
      . as $all | listed($group | split("\n")) | with_dependencies($all) | .[].manifest' "$table" |
      tr -d '\r' >"$members"
  fi
  arguments=()
  while IFS= read -r manifest; do
    arguments+=(--manifest-path "$manifest")
  done <"$members"
  echo "verifying $(wc -l <"$members" | tr -d ' ') port versions (group $n)"
  PATH="${PATH#"$git_bash"}" "$cabin" publish --dry-run "$@" \
    --record "$RUNNER_TEMP/record-$n.json" --test-timeout 600 "${arguments[@]}"
  jq -r '.packages | to_entries[]
    | "resolved: \(.key) with \(.value.built.dependencies | keys | join(", ") | if . == "" then "nothing" else . end)"' \
    "$RUNNER_TEMP/record-$n.json"
done
