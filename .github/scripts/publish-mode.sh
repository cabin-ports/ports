#!/usr/bin/env bash
# Usage: publish-mode.sh
#
# Appends the publish run's mode to $GITHUB_OUTPUT.  A push is `new`
# while ENABLED (the PORTS_AUTO_PUBLISH variable) is exactly `true`, and
# `off` otherwise: workflow expressions compare case-insensitively, so
# only this checks the exact bytes.  A dispatch's mode is INPUT, which
# must be `all` or `new`.  Either uploads only while PUBLISH (the
# PORTS_PUBLISH_ENABLED variable) is exactly `true`: otherwise a push
# is `off`, and a dispatch fails.
set -euo pipefail

if [[ $GITHUB_EVENT_NAME == push ]]; then
  if [[ ${ENABLED:-} != true ]]; then
    echo "::notice::PORTS_AUTO_PUBLISH is not exactly 'true'; automatic publishing is off"
    echo "mode=off" >>"$GITHUB_OUTPUT"
    exit 0
  fi
  mode=new
else
  mode="${INPUT:-}"
fi
case "$mode" in
all | new) ;;
*)
  echo "::error::unknown mode '$mode'"
  exit 1
  ;;
esac
if [[ ${PUBLISH:-} != true ]]; then
  if [[ $GITHUB_EVENT_NAME == push ]]; then
    echo "::notice::PORTS_PUBLISH_ENABLED is not exactly 'true'; publishing is off"
    echo "mode=off" >>"$GITHUB_OUTPUT"
    exit 0
  fi
  echo "::error::PORTS_PUBLISH_ENABLED is not exactly 'true'; uploading nothing (docs/publishing.md, \"Enabling and disabling\")"
  exit 1
fi
echo "mode=$mode" >>"$GITHUB_OUTPUT"
