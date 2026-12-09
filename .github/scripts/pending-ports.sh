#!/usr/bin/env bash
# Usage: pending-ports.sh TABLE MODE [LOG]
#
# Prints the `cabin.toml` of each port version of TABLE, port-table.sh's
# output, that a MODE run uploads to REGISTRY, a version after every
# version of each package it depends on, as far as the names give an
# order: Cabin, which chooses versions, judges a cycle.  Appends
# `work=true` to $GITHUB_OUTPUT when there is one, `work=false`
# otherwise.  `all` uploads every port.  `new` and `plan` upload the
# versions the receipts log LOG has no `uploaded` line for, less each
# one with a `failed` line, whose upload may have landed, and each one
# that depends on a package with a version so held back, through
# uploaded versions too; PORTS_RETRY_FAILED=true holds none back.  A
# line of LOG that is no receipt of REGISTRY's fails the run: it is
# never read as "not uploaded".
set -euo pipefail

ports=$1
mode=$2
log=${3:-/dev/null}

lines() { # OUTCOME
  jq -c --arg registry "$REGISTRY" --arg outcome "$1" '
    if .registry == $registry and (.outcome | IN("uploaded", "failed"))
      and ([.name, .version] | all(type == "string"))
    then select(.outcome == $outcome) | "\(.name) \(.version)"
    else error("line \(input_line_number) is no receipt of \($registry)") end' "$log"
}
# In files: the log outgrows what one argument of a command holds.
uploaded="$(mktemp)"
failed="$(mktemp)"
if [[ $mode != all ]]; then
  lines uploaded >"$uploaded"
  if [[ ${PORTS_RETRY_FAILED:-} != true ]]; then
    lines failed >"$failed"
  fi
fi

list="$(mktemp)"
jq -rs -L "$(dirname "$0")" --slurpfile uploaded "$uploaded" --slurpfile failed "$failed" 'include "ports";
  def key: "\(.name) \(.version)";
  . as $all
  | map(select(key as $key | $uploaded | index($key) | not)) as $pending
  | ($pending | map(select(key as $key | $failed | index($key))) | with_dependents($all)) as $held
  | {rest: ($pending - $held), order: []}
  | until(.rest == [];
      (.rest | map(.name)) as $names
      | (.rest | map(select(.needs - (.needs - $names) == []))) as $ready
      | (if $ready == [] then .rest else $ready end) as $ready
      | {rest: (.rest - $ready), order: (.order + ($ready | sort_by(.manifest)))})
  | .order[].manifest' "$ports" >"$list"

cat "$list"
if [[ -s $list ]]; then
  echo "work=true" >>"${GITHUB_OUTPUT:-/dev/null}"
else
  echo "nothing to upload" >&2
  echo "work=false" >>"${GITHUB_OUTPUT:-/dev/null}"
fi
