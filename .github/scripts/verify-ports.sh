#!/usr/bin/env bash
# Usage: verify-ports.sh CABIN LIST FLAGS...
#
# Verifies the port versions LIST names, one manifest a line, as
# `cabin publish --dry-run FLAGS` verifies what it would
# publish: it stages each recipe, rebuilds the package from it, and runs
# its consumer tests.  FLAGS name the registry a port reads what it
# depends on from, when that is not among the ports verified with it.
# The `$RUNNER_TEMP/record.json` it leaves says what the builds
# resolved.
#
# With `--keep-going` among FLAGS, `cabin` names each port that failed,
# with its error code, or was skipped for a dependency that did; with
# `--fetch-first`, each whose upstream archive it could not fetch, before
# it builds any.  The script classifies them in the step summary for
# whoever reads the run.
# The classification only reports: the record, written only when every
# port verified, is what publishing trusts.
set -euo pipefail

cabin=$1
list="$(mktemp)"
sort -u "$2" >"$list"
shift 2
if [[ ! -s $list ]]; then
  echo "nothing to verify"
  exit
fi

# Git Bash puts its own programs first on PATH (`/ucrt64/bin` and
# `/usr/bin`), where a port's test would load Git's copy of a library
# before the system's.  Cabin starts without them.
git_bash="/$(tr '[:upper:]' '[:lower:]' <<<"${MSYSTEM:-}")/bin:/usr/bin:"

# Cabin's closing list: a line that ends "packages were not verified:",
# then a line per port, "  `name version` failed: <code>" or
# "... skipped: <why>".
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
echo "verifying $(wc -l <"$list" | tr -d ' ') port versions"
if ! PATH="${PATH#"$git_bash"}" "$cabin" publish --dry-run "$@" \
  --record "$RUNNER_TEMP/record.json" --test-timeout 600 --manifest-path-file "$list" 2>&1 |
  tee "$log"; then
  rows="$(mktemp)"
  classify "$log" | sort -u >"$rows"
  if [[ -s $rows ]]; then
    {
      printf '| Port | Outcome | Class |\n| --- | --- | --- |\n'
      cat "$rows"
    } >>"${GITHUB_STEP_SUMMARY:-/dev/null}"
  fi
  exit 1
fi
jq -r '.packages | to_entries[]
  | "resolved: \(.key) with \(.value.built.dependencies | keys | join(", ") | if . == "" then "nothing" else . end)"' \
  "$RUNNER_TEMP/record.json"
