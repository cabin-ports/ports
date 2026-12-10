#!/usr/bin/env bash
# Usage: upload-ports.sh CABIN RECORD RECEIPTS LIST
#
# Uploads the port versions LIST names, one manifest a line, to REGISTRY
# in that order, 50 to a `cabin publish --verified RECORD`: it builds nothing,
# and uploads a version only as RECORD says this run verified it.
# Appends to RECEIPTS an `uploaded` line for each upload the client
# reports and, when a `cabin publish` fails or reports fewer uploads
# than it was given, a `failed` line for the first version without a
# report, whose upload may have landed.
# NEW_REVISION=true uploads changed bytes as packaging revisions.
set -euo pipefail

cabin=$1
record=$2
receipts=$3
flags=(--retry-rate-limits --format json --index-url "$REGISTRY")
if [[ ${NEW_REVISION:-} == true ]]; then
  flags+=(--new-revision)
fi
batches="$(mktemp -d)"
split -l 50 "$4" "$batches/"
report='fromjson? | select(type == "object" and has("checksum"))'

for batch in "$batches"/*; do
  arguments=()
  while IFS= read -r manifest; do
    arguments+=(--manifest-path "$manifest")
  done <"$batch"
  echo "uploading $(wc -l <"$batch" | tr -d ' ') port versions"
  reports="$(mktemp)"
  status=0
  # A receipt as each upload is reported: a cancelled run keeps them.
  "$cabin" -Z remote-registry publish --verified "$record" "${flags[@]}" "${arguments[@]}" |
    tee "$reports" /dev/stderr |
    jq --unbuffered -cR --arg registry "$REGISTRY" "$report"' | {
      $registry, name, version, outcome: "uploaded", checksum, revision, no_op, verification
    }' >>"$receipts" || status=$?
  uploaded="$(mktemp)"
  jq -cR "$report" "$reports" >"$uploaded"
  if [[ $status -eq 0 && $(wc -l <"$uploaded") -ne $(wc -l <"$batch") ]]; then
    echo "::error::the client succeeded without reporting every upload"
    status=1
  fi
  if [[ $status -ne 0 ]]; then
    # A version directory names its port (check-layout.sh).
    while IFS= read -r manifest; do
      IFS=/ read -r _ _ name version _ <<<"$manifest"
      if ! jq -es --arg name "cabin-ports/$name" --arg version "$version" \
        'any(.name == $name and .version == $version)' "$uploaded" >/dev/null; then
        jq -cn --arg registry "$REGISTRY" --arg name "cabin-ports/$name" --arg version "$version" \
          '{$registry, $name, $version, outcome: "failed"}' >>"$receipts"
        echo "::error::the upload stopped at $manifest, which may have landed (docs/publishing.md, \"Failures\")"
        break
      fi
    done <"$batch"
    exit "$status"
  fi
done
