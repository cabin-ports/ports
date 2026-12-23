#!/usr/bin/env bash
# Usage: untested-ports.sh TABLE LIST
#
# Prints the port versions a run still has to verify, one manifest a
# line, and appends `work=true` to $GITHUB_OUTPUT when there is one,
# `work=false` otherwise.  LIST is select-ports.sh's choice for TABLE.
# Outside a merge group that is all of LIST.
#
# In a merge group, the pull request's own run already verified its
# ports, and most often main moved only in others since.  That run's
# title names the merge commit it tested (`run-name` in ci.yml).
# select-ports.sh names what differs from that commit and what the
# difference reaches, or every port when a file outside the ports
# differs; a port it leaves out is, with all its build reads, exactly
# what passed.  The run verified only what differed from its own base,
# so that base must be on main, not a branch the pull request was
# stacked on.  Whatever cannot be read or matched leaves LIST whole, and
# so does an unverified base of the group (dry-run-base.sh).  GROUP_REF
# is the merge group's ref, which names the pull request.
set -euo pipefail

table=$1
list="$(mktemp)"
LC_ALL=C sort -u "$2" >"$list"

if [[ $GITHUB_EVENT_NAME == merge_group && -n ${PORTS_CHANGED_SINCE:-} && -s $list ]]; then
  number="${GROUP_REF##*/pr-}"
  if head="$(gh api "repos/$GITHUB_REPOSITORY/pulls/${number%%-*}" --jq .head.sha)" &&
    title="$(gh api "repos/$GITHUB_REPOSITORY/actions/workflows/ci.yml/runs?event=pull_request&status=success&head_sha=$head&per_page=1" --jq '.workflow_runs[0].display_title')" &&
    [[ $title =~ \(([0-9a-f]{40})\)$ ]] &&
    tested="${BASH_REMATCH[1]}" &&
    git fetch --quiet --no-tags origin "$tested" &&
    git merge-base --is-ancestor "$tested^1" HEAD; then
    reached="$(mktemp)"
    GITHUB_OUTPUT=/dev/null PORTS_CHANGED_SINCE="$tested" "$(dirname "$0")/select-ports.sh" "$table" >"$reached"
    LC_ALL=C sort -u "$reached" -o "$reached"
    untested="$(mktemp)"
    LC_ALL=C comm -12 "$list" "$reached" >"$untested"
    echo "the pull request's run verified $(LC_ALL=C comm -23 "$list" "$reached" | wc -l | tr -d ' ') of $(wc -l <"$list" | tr -d ' ') ports as they are here, at $tested" >&2
    list=$untested
  else
    echo "::warning::no passing run of the pull request to compare with; its whole selection is verified" >&2
  fi
fi

cat "$list"
if [[ -s $list ]]; then
  echo "work=true" >>"$GITHUB_OUTPUT"
else
  echo "work=false" >>"$GITHUB_OUTPUT"
fi
