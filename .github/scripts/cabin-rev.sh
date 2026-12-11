#!/usr/bin/env bash
# Usage: cabin-rev.sh [--on-main]
#
# Prints the cabinpkg/cabin commit .github/cabin-rev pins, and appends
# `cabin-rev=<commit>` to $GITHUB_OUTPUT when that is set.  Fails unless
# the file holds one full commit id.  With --on-main, also fails unless
# that commit is on cabinpkg/cabin's main (through `gh api`).
set -euo pipefail

on_main=false
if [[ $# -eq 1 && $1 == --on-main ]]; then
  on_main=true
elif [[ $# -ne 0 ]]; then
  echo "usage: $0 [--on-main]" >&2
  exit 2
fi

# A Windows checkout may have converted the file to CRLF.
rev="$(tr -d '\r\n' <.github/cabin-rev)"
if [[ ! $rev =~ ^[0-9a-f]{40}$ ]]; then
  echo "::error::.github/cabin-rev must hold one full cabinpkg/cabin commit id" >&2
  exit 1
fi

if [[ $on_main == true ]]; then
  # `rev...main` is `ahead` or `identical` exactly when rev is an
  # ancestor of main.
  status="$(gh api "repos/cabinpkg/cabin/compare/$rev...main" --jq .status)"
  if [[ $status != identical && $status != ahead ]]; then
    echo "::error::$rev is not on cabinpkg/cabin's main (compare: $status)" >&2
    exit 1
  fi
fi

echo "$rev"
if [[ -n ${GITHUB_OUTPUT:-} ]]; then
  echo "cabin-rev=$rev" >>"$GITHUB_OUTPUT"
fi
