#!/bin/sh
# Name: 日用工具
# Author: Kindle Desk Clock
# Icon: /mnt/us/DeskClock/study.png
# A tool may start only after the study window has released the shared lock.
PATH=/usr/bin:/bin:/usr/sbin:/sbin
export PATH
dir=/mnt/us/DeskClock
program=$dir/clock-preview
report=$dir/preview.txt
if [ ! -d "$dir" ] || [ -L "$dir" ] || [ -L "$report" ] ||
   { [ -e "$report" ] && [ ! -f "$report" ]; } ||
   [ ! -f "$program" ] || [ -L "$program" ] || [ ! -x "$program" ]; then
    printf '%s\n' 'Study unavailable'
    exit 1
fi
case "$DISPLAY" in :0|:0.0) ;; *) DISPLAY=:0;; esac
export DISPLAY
exec 3>>"$report" || exit 1
printf 'Desk Study | %s\n' "$(date -u '+%Y-%m-%d %H:%M UTC')" >&3
"$program" --study >&3 3>&- </dev/null 2>/dev/null
result=$?
case "$result" in
    31) set -- ;;
    32) set -- --timer ;;
    33) set -- --notes ;;
    *) printf 'status=%s\n' "$result" >&3; exit "$result" ;;
esac
"$program" "$@" >&3 3>&- </dev/null 2>/dev/null
result=$?
printf 'status=%s\n' "$result" >&3
exit "$result"
