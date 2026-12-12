#!/usr/bin/env bash
# Probe only (publish-perf benchmarks, never merged): runs "$@" and
# reports its wall time, CPU time and peak RSS, with the runner's load,
# available memory and swap sampled every 20 seconds.
set -euo pipefail

samples="$RUNNER_TEMP/probe-samples.txt"
sample() {
  case "$RUNNER_OS" in
  Linux)
    awk -v t="$(date +%s)" -v l="$(cut -d' ' -f1 /proc/loadavg)" '
      /^MemAvailable:/ { a = $2 } /^SwapTotal:/ { st = $2 } /^SwapFree:/ { sf = $2 }
      END { printf "%s %s %d %d\n", t, l, a / 1024, (st - sf) / 1024 }' /proc/meminfo
    ;;
  macOS)
    pages="$(vm_stat | awk '/^Pages (free|inactive|speculative):/ { gsub(/\./, "", $NF); s += $NF } END { print s }')"
    swap="$(sysctl -n vm.swapusage | awk '{ sub(/M$/, "", $6); print int($6) }')"
    echo "$(date +%s) $(sysctl -n vm.loadavg | awk '{ print $2 }') $((pages * 16384 / 1048576)) $swap"
    ;;
  Windows)
    powershell -NoProfile -Command '$o = Get-CimInstance Win32_OperatingSystem; $p = (Get-CimInstance Win32_Processor | Measure-Object -Property LoadPercentage -Average).Average; "{0} {1} {2} {3}" -f [DateTimeOffset]::UtcNow.ToUnixTimeSeconds(), $p, [int]($o.FreePhysicalMemory / 1024), [int](($o.SizeStoredInPagingFiles - $o.FreeSpaceInPagingFiles) / 1024)' | tr -d '\r'
    ;;
  esac
}
(while sleep 20; do sample; done) >"$samples" &
sampler=$!

start="$(date +%s)"
status=0
case "$RUNNER_OS" in
Linux) /usr/bin/time -v "$@" || status=$? ;;
macOS) /usr/bin/time -l "$@" || status=$? ;;
*) "$@" || status=$? ;;
esac
end="$(date +%s)"
kill "$sampler"

# Column 2 is the 1-minute load average (on Windows, CPU percent).
awk -v os="$RUNNER_OS" -v wall="$((end - start))" -v status="$status" -v cpus="$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo "${NUMBER_OF_PROCESSORS:-?}")" '
  NR == 1 { minmem = $3 }
  { if ($2 > maxload) maxload = $2; if ($3 < minmem) minmem = $3; if ($4 > maxswap) maxswap = $4; load += $2; n++ }
  END { printf "PROBE-RESULT os=%s cpus=%s wall=%d status=%d samples=%d mean_load=%.2f max_load=%.2f min_avail_mb=%d max_swap_mb=%d\n",
    os, cpus, wall, status, n, n ? load / n : 0, maxload, minmem, maxswap }' "$samples" | tee -a "$GITHUB_STEP_SUMMARY"
exit "$status"
