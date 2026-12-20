#!/bin/sh
# Builds the desktop tests and the Android app side by side, runs all tests, prints only results.
#   sh tools/check.sh          everything, and copies the app to AX8.apk when all is well
#   sh tools/check.sh test     tests only
#   sh tools/check.sh apk      app only
# Optional settings go in tools/local.sh: AX8_BUILD (build folder) and AX8_EXAMPLES (the examples folder of
# https://github.com/Twinside/m8-file-parser, for the tests that read real song files).
cd "$(dirname "$0")/.." || exit 1
[ -f tools/local.sh ] && . tools/local.sh
B=${AX8_BUILD:-build/desktop}; mkdir -p "$B/out"; what=${1:-all}; a=0; t=0
if [ "$what" != test ]; then ./gradlew assembleRelease --console=plain -q > "$B/gradle.log" 2>&1 & G=$!; fi
if [ "$what" != apk ]; then
  if sh host/build.sh 30; then
    X=$B/host/Release/m8host.exe; [ -f "$X" ] || X=$B/host/m8host
    "$X" "$B/out" $AX8_EXAMPLES > "$B/test.log" 2>&1; t=$?; grep -E "FAIL|PASS|SKIP" "$B/test.log" | head -40
  else t=1; fi
  echo "tests: exit $t (full log $B/test.log)"
fi
if [ "$what" != test ]; then wait $G; a=$?; [ $a = 0 ] || grep -E "error|FAILED|went wrong" "$B/gradle.log" | cut -c1-300 | head -20; echo "app: exit $a (full log $B/gradle.log)"; fi
[ $a = 0 ] && [ $t = 0 ] || exit 1
[ "$what" = test ] || { cp app/build/outputs/apk/release/app-release.apk AX8.apk && echo "AX8.apk is up to date"; }
