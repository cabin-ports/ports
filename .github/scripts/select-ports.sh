#!/usr/bin/env bash
# Usage: select-ports.sh TABLE [publish]
#
# Prints the `cabin.toml` of each port version a run verifies, one a
# line, and on standard error what it chose and why, and appends
# `work=true` to $GITHUB_OUTPUT when it chose one, `work=false`
# otherwise.  TABLE is port-table.sh's output.  Without
# PORTS_CHANGED_SINCE that is every port.  With it: the versions whose
# directory differs from that commit's, untracked files included; each
# port that depends on one of their packages, transitively, which the
# change could break; and what all of those depend on, which their
# builds read.  It is every port once the difference reaches a file
# that is no port's and not documentation, or removes a version.
# `publish` selects what a publish run uploads instead: the versions
# that differ and what they depend on, never a dependent; a removed
# version and every other file count for nothing.  It leaves out each
# version without a `package.sha256`, which no source review cleared.
set -euo pipefail

table=$1
mode=${2:-verify}
out="$(mktemp)"
finish() {
  if [[ $mode == publish ]]; then
    selected="$(mktemp)"
    while IFS= read -r manifest; do
      if [[ -f ${manifest%/cabin.toml}/package.sha256 ]]; then
        echo "$manifest" >>"$selected"
      fi
    done <"$out"
    echo "of those, $(wc -l <"$selected") have a package.sha256" >&2
    out=$selected
  fi
  cat "$out"
  if [[ -s $out ]]; then
    echo "work=true" >>"${GITHUB_OUTPUT:-/dev/null}"
  else
    echo "work=false" >>"${GITHUB_OUTPUT:-/dev/null}"
  fi
  exit
}
every() {
  echo "selection: every port, since $1" >&2
  jq -r .manifest "$table" | tr -d '\r' >"$out"
  finish
}

if [[ -z ${PORTS_CHANGED_SINCE:-} ]]; then
  every "no commit to compare with is known"
fi
# Into a file first: a failed `git diff` must stop the selection.
paths="$(mktemp)"
git -c core.quotePath=false diff --no-renames --name-only "$PORTS_CHANGED_SINCE" >"$paths"
git -c core.quotePath=false ls-files --others --exclude-standard >>"$paths"
roots="$(mktemp)"
while IFS= read -r path; do
  case $path in
  README.md | AGENTS.md | CONTRIBUTING.md | docs/maintaining.md | docs/publishing.md) ;;
  ports/*/*/*/*)
    manifest="$(cut -d/ -f1-4 <<<"$path")/cabin.toml"
    if [[ -f $manifest ]]; then
      echo "$manifest" >>"$roots"
    elif [[ $mode != publish ]]; then
      every "${manifest%/cabin.toml} is removed"
    fi
    ;;
  *)
    if [[ $mode != publish ]]; then
      every "$path is not one port's file"
    fi
    ;;
  esac
done <"$paths"

chosen="$(mktemp)"
jq -rs -L "$(dirname "$0")" --rawfile roots "$roots" --arg mode "$mode" 'include "ports";
  . as $all
  | listed($roots | split("\n")) as $changed
  | (if $mode == "publish" then $changed else $changed | with_dependents($all) end) as $checked
  | ($checked | with_dependencies($all)) as $read
  | ($changed[] | "changed\t\(.manifest)"),
    (($checked - $changed)[] | "depends on those\t\(.manifest)"),
    (($read - $checked)[] | "read by their builds\t\(.manifest)")' "$table" | tr -d '\r' >"$chosen"
{
  echo "selection: the port versions that differ from $PORTS_CHANGED_SINCE, and what they reach:"
  sed 's|/cabin.toml$||; s|^|  |' "$chosen"
} >&2
cut -f2 "$chosen" | sort >"$out"
finish
