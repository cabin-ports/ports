#!/usr/bin/env bash
# Usage: probe.sh prepare|smoke|small|full-ab|full-ba|fail|share-fetch|share-use
#
# Temporary, never merged: measures `cabin publish --dry-run` with and
# without `--fetch-first`, through verify-ports.sh as ci.yml calls it.
# Every pass starts from a cold cache and an empty registry unless it
# says otherwise.  Results go to $RUNNER_TEMP/probe/out.
set -euo pipefail

mode=$1
cabin="$RUNNER_TEMP/cabin/bin/cabin"
work="$RUNNER_TEMP/probe"
out="$work/out"
mkdir -p "$out"
results="$out/results.tsv"
failed=0

# late KIND: a copy of zlib that sorts after every port and whose
# archive is missing, unreachable, or not what its pin says.
late() {
  local dir="ports/zz/zzz-late-$1/1.3.1"
  mkdir -p "$(dirname "$dir")"
  cp -R ports/zl/zlib/1.3.1 "$dir"
  KIND=$1 perl -0pe '
    s{cabin-ports/zlib}{cabin-ports/zzz-late-$ENV{KIND}} or die "name";
    if ($ENV{KIND} eq "missing") {
      s{zlib-1\.3\.1\.tar\.gz}{zlib-no-such-archive.tar.gz} or die "url";
      s{sha256:[0-9a-f]{64}}{"sha256:" . "1" x 64}e or die "pin";
    } elsif ($ENV{KIND} eq "unreachable") {
      s{https://github\.com/madler/zlib/releases/download/v1\.3\.1/}{https://unreachable.invalid/} or die "url";
      s{sha256:[0-9a-f]{64}}{"sha256:" . "2" x 64}e or die "pin";
    } else {
      s{sha256:[0-9a-f]{64}}{"sha256:" . "3" x 64}e or die "pin";
    }' ports/zl/zlib/1.3.1/cabin.toml >"$dir/cabin.toml"
}
lates() {
  late missing
  late unreachable
  late mismatch
}

# archives DIR [MARKER]: how many upstream archives DIR holds and their
# bytes; with MARKER, only those written after that file was.
archives() {
  perl -MTime::HiRes=stat -e '
    my ($dir, $marker) = @ARGV;
    my $after = defined $marker ? (stat $marker)[9] : -1;
    my ($count, $bytes) = (0, 0);
    if (opendir my $handle, $dir) {
      for my $name (readdir $handle) {
        next if $name =~ /^\./ || $name =~ /\.lock$/;
        my @file = stat "$dir/$name";
        next unless @file && -f "$dir/$name" && $file[9] > $after;
        $count++;
        $bytes += $file[7];
      }
    }
    print "$count $bytes\n"' "$@"
}

# pass NAME LIST [FLAGS...]: verify LIST as CI does, with FLAGS added,
# and append a row to the results.  PROBE_CACHE names a cache to use
# instead of a cold one; PROBE_KEEP keeps the pass's cache afterwards.
pass() {
  local name=$1 list=$2
  shift 2
  local dir="$work/$name"
  rm -rf "$dir"
  mkdir -p "$dir"
  local cache=${PROBE_CACHE:-$dir/cache}
  echo "::group::pass $name: $(wc -l <"$list" | tr -d ' ') manifests; flags: --keep-going $*"
  r_status=0
  RUNNER_TEMP="$dir" GITHUB_STEP_SUMMARY="$dir/summary.md" CABIN_CACHE_DIR="$cache" \
    .github/scripts/verify-ports.sh "$cabin" "$list" --registry-dir "$dir/registry" --keep-going "$@" 2>&1 |
    DIR="$dir" perl -e '
      use strict; use warnings;
      $| = 1;
      my $start = time;
      my %at;
      my $verifying = 0;
      while (my $line = <STDIN>) {
        my $now = time - $start;
        printf "%5d %s", $now, $line;
        if ($line =~ /^\s*Fetched upstream archives/ && !defined $at{fetched}) {
          $at{fetched} = $now;
          open(my $marker, ">", "$ENV{DIR}/fetched") or die "marker: $!";
          close $marker;
          print STDERR $line;
        }
        print STDERR $line if $line =~ /^\s*Fetching /;
        if ($line =~ /^\s*Verifying /) {
          $at{first_verifying} //= $now;
          $verifying++;
        }
        if ($line =~ /^(cabin::artifact::\S+|error)/) {
          $at{first_error} //= $now;
          print STDERR $line;
        }
        print STDERR $line if $line =~ /^  `[^`]+` (failed|skipped): /;
      }
      open(my $times, ">", "$ENV{DIR}/times") or die "times: $!";
      printf $times "r_elapsed=%d\nr_fetched=%s\nr_first_verifying=%s\nr_first_error=%s\nr_verifying=%d\n",
        time - $start, (map { $at{$_} // "-" } qw(fetched first_verifying first_error)), $verifying;
    ' >"$out/$name.log" || r_status=$?
  echo "::endgroup::"
  # shellcheck disable=SC1091
  . "$dir/times"
  read -r r_archives r_bytes < <(archives "$cache/upstream/sha256")
  r_late=-
  if [[ -f $dir/fetched ]]; then
    read -r r_late _ < <(archives "$cache/upstream/sha256" "$dir/fetched")
  fi
  r_record=no
  r_packages=0
  r_set=-
  if [[ -f $dir/record.json ]]; then
    r_record=yes
    jq -r '.packages | keys[]' "$dir/record.json" | tr -d '\r' | LC_ALL=C sort >"$out/$name.verified"
    r_packages=$(wc -l <"$out/$name.verified" | tr -d ' ')
    r_set=$(perl -MDigest::SHA=sha256_hex -0777 -ne 'print substr(sha256_hex($_), 0, 16)' "$out/$name.verified")
  fi
  if [[ -f $dir/summary.md ]]; then
    cp "$dir/summary.md" "$out/$name.summary.md"
  fi
  r_failed=$(grep -c '^ *[0-9]*   `[^`]*` failed: ' "$out/$name.log" || true)
  r_skipped=$(grep -c '^ *[0-9]*   `[^`]*` skipped: ' "$out/$name.log" || true)
  if [[ ! -f $results ]]; then
    printf 'pass\tflags\tmanifests\tstatus\telapsed_s\tfetched_s\tfirst_verified_s\tfirst_error_s\tverified_lines\trecord\tpackages\tset\tarchives\tbytes\tdownloads_after_fetch\tfailed\tskipped\n' >"$results"
  fi
  printf '%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\t%s\n' \
    "$name" "${*:-none}" "$(wc -l <"$list" | tr -d ' ')" "$r_status" "$r_elapsed" "$r_fetched" \
    "$r_first_verifying" "$r_first_error" "$r_verifying" "$r_record" "$r_packages" "$r_set" \
    "$r_archives" "$r_bytes" "$r_late" "$r_failed" "$r_skipped" | tee -a "$results"
  grep -h 'Fetched upstream archives' "$out/$name.log" || true
  if [[ -z ${PROBE_KEEP:-} ]]; then
    rm -rf "$dir/cache" "$dir/registry"
  fi
}

# want WHAT ACTUAL EXPECTED: an invariant of the pass just run.
want() {
  if [[ $2 != "$3" ]]; then
    echo "::error::$1 is $2, not $3"
    failed=1
  fi
}

note() {
  printf '%s\n' "$*" | tee -a "$out/notes.txt"
}

case $mode in
prepare)
  case ${PROBE:-} in
  fail | share-fetch | share-use | trace) lates ;;
  esac
  exit
  ;;

smoke | small)
  list="$work/$mode"
  if [[ $mode == smoke ]]; then
    # Three quick ports, to try every pass before the long jobs start.
    printf '%s\n' ports/zl/zlib/1.3.1/cabin.toml ports/li/libpng/1.6.59/cabin.toml \
      ports/pn/pngpp/0.2.10/cabin.toml >"$list"
  else
    # What a change to libpng selects: it, what depends on it, and what
    # those read.
    touch ports/li/libpng/1.6.59/probe-change
    PORTS_CHANGED_SINCE=$(git rev-parse HEAD) .github/scripts/select-ports.sh "$RUNNER_TEMP/ports.jsonl" >"$list"
    rm ports/li/libpng/1.6.59/probe-change
  fi
  cp "$list" "$out/$mode.selected"

  pass off-1 "$list"
  want "off-1 status" "$r_status" 0
  pass on-1 "$list" --fetch-first
  want "on-1 status" "$r_status" 0
  want "on-1 downloads after the fetch" "$r_late" 0
  PROBE_KEEP=1 pass on-2 "$list" --fetch-first
  want "on-2 status" "$r_status" 0
  want "on-2 downloads after the fetch" "$r_late" 0
  pass off-2 "$list"
  want "off-2 status" "$r_status" 0

  # A second run over the cache the first filled downloads nothing.
  PROBE_CACHE="$work/on-2/cache" pass warm "$list" --fetch-first
  want "warm status" "$r_status" 0
  want "warm downloads after the fetch" "$r_late" 0
  want "warm downloads" "$(grep -c 'Fetched upstream archives: 0 downloaded' "$out/warm.log" || true)" 1
  rm -rf "$work/on-2"

  # Three sources that cannot be had, listed last.
  lates
  {
    cat "$list"
    printf '%s\n' ports/zz/zzz-late-*/1.3.1/cabin.toml
  } >"$work/late-list"
  pass late-on "$work/late-list" --fetch-first
  want "late-on status" "$r_status" 1
  want "late-on verifications" "$r_verifying" 0
  want "late-on record" "$r_record" no
  want "late-on failed ports" "$r_failed" 3
  want "late-on classified rows" "$(grep -c 'zzz-late' "$out/late-on.summary.md" || true)" 3
  pass late-off "$work/late-list"
  want "late-off status" "$r_status" 1
  want "late-off record" "$r_record" no
  want "late-off failed ports" "$r_failed" 3
  rm -rf ports/zz

  # A consumer test that fails after every archive was fetched.
  printf '#error probe\n' >>ports/li/libpng/1.6.59/tests/main.cc
  pass testfail-on "$list" --fetch-first
  git checkout -- ports/li/libpng/1.6.59/tests/main.cc
  want "testfail-on status" "$r_status" 1
  want "testfail-on record" "$r_record" no
  want "testfail-on downloads after the fetch" "$r_late" 0
  want "testfail-on failed ports" "$r_failed" 1
  if [[ $r_skipped -lt 1 || $r_verifying -lt 2 ]]; then
    echo "::error::testfail-on skipped $r_skipped ports and verified $r_verifying"
    failed=1
  fi
  ;;

full-ab | full-ba)
  list="$RUNNER_TEMP/selected"
  if [[ $mode == full-ab ]]; then
    pass off "$list"
    want "off status" "$r_status" 0
    pass on "$list" --fetch-first
    want "on status" "$r_status" 0
    want "on downloads after the fetch" "$r_late" 0
  else
    pass on "$list" --fetch-first
    want "on status" "$r_status" 0
    want "on downloads after the fetch" "$r_late" 0
    pass off "$list"
    want "off status" "$r_status" 0
  fi
  if ! cmp -s "$out/off.verified" "$out/on.verified"; then
    echo "::error::the verified sets differ"
    failed=1
  fi
  ;;

fail)
  # Every port and the three that cannot be had, listed last.
  list="$RUNNER_TEMP/selected"
  tail -n 3 "$list"
  pass late-on "$list" --fetch-first
  want "late-on status" "$r_status" 1
  want "late-on verifications" "$r_verifying" 0
  want "late-on record" "$r_record" no
  want "late-on failed ports" "$r_failed" 3
  # A whole catalog's builds, to see when the same sources fail without
  # the flag: only where the job asks, since it takes as long as CI.
  if [[ -n ${PROBE_LATE_OFF:-} ]]; then
    pass late-off "$list"
    want "late-off status" "$r_status" 1
    want "late-off record" "$r_record" no
    want "late-off failed ports" "$r_failed" 3
  fi
  ;;

trace)
  # The fetch alone (the three bad sources stop it before any build),
  # then when each archive landed, to see what a slow fetch waits for.
  touch "$work/start"
  PROBE_KEEP=1 pass fetch "$RUNNER_TEMP/selected" --fetch-first
  want "fetch verifications" "$r_verifying" 0
  perl -MTime::HiRes=stat -e '
    my ($dir, $marker) = @ARGV;
    my $start = (stat $marker)[9];
    opendir(my $handle, $dir) or die "cache: $!";
    for my $name (readdir $handle) {
      next if $name =~ /^\./ || $name =~ /\.lock$/;
      my @file = stat "$dir/$name";
      printf "%.1f\t%d\t%s\n", $file[9] - $start, $file[7], $name;
    }' "$work/fetch/cache/upstream/sha256" "$work/start" | sort -n >"$out/trace.tsv"
  ;;

share-fetch)
  # One runner fetches every archive; the bad sources stop it before
  # any build.  Only the compressed upstream archives are shared.
  PROBE_KEEP=1 pass fetch "$RUNNER_TEMP/selected" --fetch-first
  want "fetch verifications" "$r_verifying" 0
  mkdir -p "$RUNNER_TEMP/shared"
  SECONDS=0
  (cd "$RUNNER_TEMP/shared" && tar -cf upstream.tar -C ../probe/fetch/cache --exclude='*.lock' upstream)
  note "share-fetch: tar took ${SECONDS}s; $(wc -c <"$RUNNER_TEMP/shared/upstream.tar" | tr -d ' ') bytes; $r_archives archives"
  ;;

share-use)
  list="$RUNNER_TEMP/selected"
  shared="$work/shared-cache"
  mkdir -p "$shared"
  SECONDS=0
  (cd "$shared" && tar -xf ../../shared/upstream.tar)
  note "share-use: untar took ${SECONDS}s"
  touch "$work/unpacked"

  # Cabin hashes each shared archive against this runner's manifests;
  # what the artifact lacks or got wrong it downloads.
  PROBE_CACHE=$shared PROBE_KEEP=1 pass reuse "$list" --fetch-first
  want "reuse verifications" "$r_verifying" 0
  want "reuse failed ports" "$r_failed" 3
  read -r fresh _ < <(archives "$shared/upstream/sha256" "$work/unpacked")
  want "reuse downloads" "$fresh" 0
  note "share-use: reuse took ${r_elapsed}s, $fresh downloaded of $r_archives"

  # One archive corrupted, one missing: both are fetched again.
  first=
  second=
  for file in "$shared"/upstream/sha256/*; do
    case $file in
    *.lock) ;;
    *)
      if [[ -z $first ]]; then
        first=$file
      elif [[ -z $second ]]; then
        second=$file
      fi
      ;;
    esac
  done
  printf 'corrupt' >>"$first"
  rm "$second"
  sleep 2
  touch "$work/damaged"
  PROBE_CACHE=$shared pass repair "$list" --fetch-first
  want "repair verifications" "$r_verifying" 0
  want "repair failed ports" "$r_failed" 3
  read -r fresh _ < <(archives "$shared/upstream/sha256" "$work/damaged")
  want "repair downloads" "$fresh" 2
  note "share-use: repair took ${r_elapsed}s, $fresh downloaded"
  ;;
esac

{
  printf '### %s\n\n' "$mode"
  awk -F '\t' '{ printf "|"; for (i = 1; i <= NF; i++) printf " %s |", $i; print ""; if (NR == 1) { printf "|"; for (i = 1; i <= NF; i++) printf " --- |"; print "" } }' "$results"
  if [[ -f $out/notes.txt ]]; then
    printf '\n```\n'
    cat "$out/notes.txt"
    printf '```\n'
  fi
} >>"$GITHUB_STEP_SUMMARY"
exit "$failed"
