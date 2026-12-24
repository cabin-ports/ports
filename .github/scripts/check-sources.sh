#!/usr/bin/env bash
# Usage: check-sources.sh RECORD LIST
#
# Fails unless RECORD, what verify-ports.sh left for the source packages
# of LIST, names exactly the port versions of LIST that have a
# `package.sha256`, each with the archive that file names: the one that
# was reviewed, and the same on every platform.  Port code could have
# written RECORD, so none of its text is printed but a checksum.
set -euo pipefail

status=0
reviewed=0
while IFS= read -r manifest; do
  port=${manifest%/cabin.toml}
  if [[ -f $port/package.sha256 ]]; then
    reviewed=$((reviewed + 1))
    IFS=/ read -r _ _ name version <<<"$port"
    archive="$(jq -r --arg key "cabin-ports/$name $version" '.packages[$key].archive' "$1" | tr -d '\r')"
    if [[ ! $archive =~ ^sha256:[0-9a-f]{64}$ ]]; then
      archive="not in the record"
    fi
    echo "$name $version: $archive"
    if [[ $archive != "$(<"$port/package.sha256")" ]]; then
      echo "::error file=$port/package.sha256::the source package of $name $version is $archive"
      status=1
    fi
  fi
done <"$2"
# Without a source package, verify-ports.sh left no record of any.
if ((reviewed > 0)); then
  recorded="$(jq '.packages | length' "$1" | tr -d '\r')"
  if [[ $recorded != "$reviewed" ]]; then
    echo "::error::the record does not name exactly the $reviewed reviewed source packages"
    status=1
  fi
fi
exit "$status"
