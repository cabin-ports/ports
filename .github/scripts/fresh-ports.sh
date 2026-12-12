#!/usr/bin/env bash
# Usage: fresh-ports.sh MODE LIST
#
# Prints the port versions of LIST, one manifest a line, that the
# checked-out commit may still upload, and appends `go=true` to
# $GITHUB_OUTPUT when there is one, `go=false` otherwise.  An `all` run
# uploads only while its commit is main's, and fails otherwise.  A `new`
# run leaves out, with a warning, each version whose directory main has
# since changed: the run of that change uploads it, unless it removed it.
# Annotations go to standard error, which the workflow does not redirect.
set -euo pipefail

mode=$1
# The checkout left origin/main at this commit.
git fetch --quiet --no-tags --depth=1 origin "+refs/heads/main:refs/remotes/origin/main"
main="$(git rev-parse origin/main)"
if [[ $mode == all && $(git rev-parse HEAD) != "$main" ]]; then
  echo "::error::superseded by main's $main; uploading nothing, dispatch again" >&2
  exit 1
fi

# Into files first: a failed `git diff` must not read as no change.
changed="$(mktemp)"
git -c core.quotePath=false diff --no-renames --name-only HEAD "$main" -- ports/ >"$changed"
moved="$(mktemp)"
cut -d/ -f1-4 "$changed" | sed 's|$|/cabin.toml|' | LC_ALL=C sort -u >"$moved"
list="$(mktemp)"
LC_ALL=C sort -u "$2" >"$list"
stale="$(mktemp)"
LC_ALL=C comm -12 "$list" "$moved" >"$stale"
while IFS= read -r manifest; do
  echo "::warning::main's $main changes ${manifest%/cabin.toml}; left to the run of that change" >&2
done <"$stale"
fresh="$(mktemp)"
LC_ALL=C comm -23 "$list" "$moved" >"$fresh"
cat "$fresh"
if [[ -s $fresh ]]; then
  echo "go=true" >>"$GITHUB_OUTPUT"
else
  echo "go=false" >>"$GITHUB_OUTPUT"
fi
