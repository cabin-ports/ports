#!/usr/bin/env bash
# probe-verify.sh TRIPLE RUNNER_JSON: verifies $RUNNER_TEMP/selected for TRIPLE; never fails, the summary is the result.
set -uo pipefail
mkdir -p "$RUNNER_TEMP/config"
printf '[runner]\n"%s" = %s\n' "$1" "$2" >"$RUNNER_TEMP/config/config.toml"
export CABIN_CONFIG_HOME="$RUNNER_TEMP/config" CABIN_CACHE_DIR="$RUNNER_TEMP/cabin-cache" CABIN_PROBE_TARGET="$1"
echo "verifying $(wc -l <"$RUNNER_TEMP/selected") for $1"
"$RUNNER_TEMP/cabin-src/target/debug/cabin" publish --dry-run --registry-dir "$RUNNER_TEMP/registry" --keep-going \
  --test-timeout 600 --record "$RUNNER_TEMP/record.json" --manifest-path-file "$RUNNER_TEMP/selected" 2>&1
echo "cabin exited with $?"
