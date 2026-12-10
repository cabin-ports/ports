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
# twice.  A group that fails does not stop the next; the script fails
# once every group has run.  With `--keep-going` among FLAGS, `cabin`
# names each port that failed, with its error code, or was skipped for
# a dependency that did; the script classifies them in the step summary
# for whoever reads the run.  The classification only reports: the
# record, written only when a whole group verified, is what publishing
# trusts.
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

# Cabin's closing list: "N of the M packages were not verified:", then
# a line per port, "  `name version` failed: <code>" or "... skipped: <why>".
classify() {
  awk '
    / packages were not verified:$/ { listed = 1; next }
    listed && /^  `[^`]+` (failed|skipped): / {
      port = $0
      sub(/^  /, "", port)
      sub(/` (failed|skipped): .*$/, "`", port)
      detail = $0
      sub(/^  `[^`]+` /, "", detail)
      if (detail ~ /^skipped: /) class = "skipped: a dependency was not verified"
      else if (detail == "failed: cabin::artifact::upstream_unreachable") class = "acquisition: may pass on a later run"
      else if (detail == "failed: cabin::artifact::upstream_not_found") class = "source gone from its URL: the port needs maintenance"
      else if (detail == "failed: cabin::artifact::upstream_checksum_mismatch") class = "integrity: investigate; never retry or re-pin"
      else class = "unclassified"
      printf "| %s | %s | %s |\n", port, detail, class
    }
  ' "$1"
}

log="$(mktemp)"
rows="$(mktemp)"
failed=0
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
  if ! PATH="${PATH#"$git_bash"}" "$cabin" publish --dry-run "$@" \
    --record "$RUNNER_TEMP/record-$n.json" --test-timeout 600 "${arguments[@]}" 2>&1 |
    tee "$log"; then
    failed=1
    classify "$log" >>"$rows"
    continue
  fi
  jq -r '.packages | to_entries[]
    | "resolved: \(.key) with \(.value.built.dependencies | keys | join(", ") | if . == "" then "nothing" else . end)"' \
    "$RUNNER_TEMP/record-$n.json"
done
if [[ -s $rows ]]; then
  {
    printf '| Port | Outcome | Class |\n| --- | --- | --- |\n'
    sort -u "$rows"
  } >>"${GITHUB_STEP_SUMMARY:-/dev/null}"
fi
exit "$failed"
