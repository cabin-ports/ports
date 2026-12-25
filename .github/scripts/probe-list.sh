#!/usr/bin/env bash
# probe-list.sh TABLE REGEX: the ports in .github/probe-ports, and what they depend on.
set -euo pipefail
jq -rs -L "$(dirname "$0")" --rawfile roots .github/probe-ports 'include "ports";
  . as $all | listed($roots | split("\n")) | with_dependencies($all) | .[].manifest' "$1" | sort -u
