#!/bin/sh
# probe-adb.sh PROGRAM ARGS...: runs a program on the attached device, with the shared libraries the build made.
d=/data/local/tmp/probe-$$
put() { for _ in 1 2 3; do adb push "$1" "$2" >/dev/null 2>&1 && return; sleep 2; done; echo "probe: cannot push $1"; exit 125; }
adb shell mkdir -p $d
put "$1" $d/program
adb shell chmod 755 $d/program
shift
find "$CABIN_PROFILE_DIR" -type f -name '*.so*' >"/tmp/libs-$$"
while read -r lib; do put "$lib" $d/; done <"/tmp/libs-$$"
run() { adb shell "cd $d && TMPDIR=$d HOME=$d CABIN_PROFILE_DIR=$d LD_LIBRARY_PATH=$d ./program $*" </dev/null; }
run "$@"
status=$?
if [ $status = 255 ]; then echo "probe: adb gave 255, once more"; adb wait-for-device; run "$@"; status=$?; fi
adb shell rm -rf $d
exit $status
