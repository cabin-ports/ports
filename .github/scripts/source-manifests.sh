#!/usr/bin/env bash
# Usage: source-manifests.sh LIST SOURCES
#
# Prints, for each port version LIST names, one manifest a line, the
# manifest of the source package prepare-sources.sh wrote to SOURCES.
set -euo pipefail

while IFS= read -r manifest; do
  echo "$2/${manifest%/cabin.toml}/source/cabin.toml"
done <"$1"
