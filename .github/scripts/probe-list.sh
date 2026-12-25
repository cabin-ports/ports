#!/usr/bin/env bash
# probe-list.sh TABLE LIST: the ports in LIST, and what they depend on.
set -euo pipefail
jq -rs -L "$(dirname "$0")" --rawfile roots "$2" 'include "ports";
  . as $all | listed($roots | split("\n")) | with_dependencies($all) | .[].manifest' "$1" | sort -u
