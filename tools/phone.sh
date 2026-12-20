#!/bin/sh
# Phone helper over adb. Never deletes anything on the phone.
#   sh tools/phone.sh status    connected? is AX8 open? any crashes?
#   sh tools/phone.sh install   saves an open song first, installs AX8.apk, reopens AX8 if it was open
#   sh tools/phone.sh shot F    screenshot to file F, only while AX8 is in front
cd "$(dirname "$0")/.." || exit 1
export MSYS_NO_PATHCONV=1
D=$(adb devices | tr -d '\r' | awk 'NR>1 && $2=="device" {print $1; exit}'); [ -n "$D" ] || { echo "no phone connected. Turn on wireless debugging, then: adb mdns services"; exit 1; }
top() { adb -s "$D" shell dumpsys activity activities | grep -m1 topResumedActivity; }
front() { top | grep -q org.ax8.tracker; }
status() { echo "phone: $D"; if front; then echo "AX8: open"; elif [ -n "$(adb -s "$D" shell pidof org.ax8.tracker)" ]; then echo "AX8: in the background"; else echo "AX8: not running"; fi; echo "crashes in log: $(adb -s "$D" logcat -d -b crash | grep -c org.ax8)"; }
case "$1" in
  install)
    was=0; if front; then was=1; adb -s "$D" shell input keyevent 3; i=0; while front && [ $i -lt 40 ]; do i=$((i + 1)); done; if front; then echo "AX8 did not close, nothing installed"; exit 1; fi; fi
    adb -s "$D" install -r AX8.apk | tail -1 | grep -q Success || { echo "install failed"; exit 1; }; echo installed
    [ $was = 1 ] && adb -s "$D" shell am start -W -n org.ax8.tracker/.MainActivity | grep Status; status ;;
  shot) front || { echo "AX8 is not in front, no screenshot taken"; exit 1; }; adb -s "$D" exec-out screencap -p > "${2:?file name missing}" && echo "saved $2" ;;
  *) status ;;
esac
