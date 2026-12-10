#!/usr/bin/env bash
# Usage: fresh-ports.sh MODE LIST
#
# Appends `go=true` to $GITHUB_OUTPUT when the checked-out commit may
# still upload the port versions LIST names, one manifest a line, and otherwise
# `go=false`, with a warning.  An `all` run uploads only while its
# commit is main's.  A `new` run uploads unless main has since changed
# the directory of one of those versions, or a file that is no port's
# and not documentation; other port merges never stop it.
set -euo pipefail

mode=$1
stale() {
  echo "::warning::$1; uploading nothing, a later run uploads from main"
  echo "go=false" >>"$GITHUB_OUTPUT"
  exit
}

# The checkout left origin/main at this commit.
git fetch --quiet --no-tags --depth=1 origin "+refs/heads/main:refs/remotes/origin/main"
main="$(git rev-parse origin/main)"
if [[ $mode == all ]]; then
  if [[ $(git rev-parse HEAD) != "$main" ]]; then
    stale "superseded by main's $main"
  fi
else
  selected="$(mktemp)"
  sed 's|/cabin\.toml$||' "$2" >"$selected"
  # Into a file first: a failed `git diff` must not read as no change.
  changed="$(mktemp)"
  git -c core.quotePath=false diff --no-renames --name-only HEAD "$main" >"$changed"
  while IFS= read -r path; do
    case $path in
    README.md | AGENTS.md | CONTRIBUTING.md | docs/maintaining.md | docs/publishing.md) ;;
    ports/*/*/*/*)
      if grep -qxF "$(cut -d/ -f1-4 <<<"$path")" "$selected"; then
        stale "main's $main changes $path"
      fi
      ;;
    *) stale "main's $main changes $path" ;;
    esac
  done <"$changed"
fi
echo "go=true" >>"$GITHUB_OUTPUT"
