#!/bin/sh
# probe-adb.sh PROGRAM ARGS...: runs a program on the attached device.
d=/data/local/tmp/probe-$$
adb shell mkdir -p $d && adb push "$1" $d/program >/dev/null 2>&1 && adb shell chmod 755 $d/program || exit 125
shift
adb shell "cd $d && TMPDIR=$d HOME=$d ./program $*"
status=$?
adb shell rm -rf $d
exit $status
