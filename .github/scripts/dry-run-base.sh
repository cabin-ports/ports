#!/usr/bin/env bash
# Usage: dry-run-base.sh
#
# Picks the selection's comparison base for the checked-out commit and
# appends `PORTS_CHANGED_SINCE=<base>` to $GITHUB_ENV: on
# pull_request, the test merge's first parent once its second parent is
# PR_HEAD; on merge_group, GROUP_BASE once HEAD is GROUP_HEAD.  On
# schedule it writes nothing: that run verifies every port.  Anything
# else, including a commit Git cannot resolve, writes nothing and warns,
# so select-ports.sh selects every port.
set -euo pipefail

base=
case "$GITHUB_EVENT_NAME" in
schedule)
  exit 0
  ;;
pull_request)
  if head="$(git rev-parse --verify --quiet 'HEAD^2')" && [[ $head == "${PR_HEAD:-}" ]]; then
    base="$(git rev-parse 'HEAD^1')"
  fi
  ;;
merge_group)
  if head="$(git rev-parse --verify --quiet HEAD)" && [[ $head == "${GROUP_HEAD:-}" ]]; then
    base="${GROUP_BASE:-}"
  fi
  ;;
esac

if [[ -n $base ]]; then
  echo "PORTS_CHANGED_SINCE=$base" >>"$GITHUB_ENV"
else
  echo "::warning::HEAD does not match the $GITHUB_EVENT_NAME event; every port is verified"
fi
