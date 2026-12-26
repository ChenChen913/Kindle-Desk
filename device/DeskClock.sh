#!/bin/sh
# Name: Desk Clock
# Author: Kindle Desk Clock
# Icon: /mnt/us/DeskClock/clock.png
# Clock entry. Shared binary and one active task.
PATH=/usr/bin:/bin:/usr/sbin:/sbin
export PATH
dir=/mnt/us/DeskClock
program=$dir/clock-preview
report=$dir/preview.txt
if [ ! -d "$dir" ] || [ -L "$dir" ] || [ -L "$report" ] ||
   { [ -e "$report" ] && [ ! -f "$report" ]; }; then
    printf '%s\n' 'Result folder unavailable'
    exit 1
fi
exec 3>>"$report" || exit 1
printf 'Desk Clock preview 1 | %s\n' "$(date -u '+%Y-%m-%d %H:%M UTC')" >&3
if [ ! -f "$program" ] || [ -L "$program" ] || [ ! -x "$program" ]; then
    printf '%s\n' 'program=unavailable' >&3
    printf '%s\n' 'Preview unavailable'
    exit 1
fi
case "$DISPLAY" in :0|:0.0) ;; *) DISPLAY=:0;; esac
export DISPLAY
"$program" >&3 3>&- </dev/null 2>/dev/null
result=$?
printf 'status=%s\n' "$result" >&3
exec 3>&-
if [ "$result" != 0 ]; then
    printf '%s\n' 'Preview stopped. Result saved.'
    sleep 3
fi
exit "$result"
