#!/bin/sh
# Name: Clock Check
# Author: Kindle Desk Clock
# One offline check only. Use the book launcher's normal screen and exit handling.

PATH=/usr/bin:/bin:/usr/sbin:/sbin
export PATH
clockdir=/mnt/us/DeskClock
fbink=/mnt/us/libkh/bin/fbink
stamp=$(date -u '+%Y-%m-%d %H:%M UTC')
printf '%s\n' 'CLOCK CHECK' 'Launcher OK'

# FBInk prints key=value pairs. Only copy numeric display fields, never execute the output.
display='Screen unavailable'
if [ -x "$fbink" ]; then
    if state=$("$fbink" -q -e 2>/dev/null </dev/null); then
        dims=$(printf '%s\n' "$state" | awk -F= '
            BEGIN { RS=";" }
            $1=="screenWidth" && $2 ~ /^[0-9]+$/ { w=$2 }
            $1=="screenHeight" && $2 ~ /^[0-9]+$/ { h=$2 }
            END { if (w>0 && h>0) printf "%d x %d",w,h }
        ')
        if [ -n "$dims" ]; then
            display="Screen $dims"
        fi
    fi
fi
printf '%s\n' "$display"
if [ -d "$clockdir" ] && [ ! -L "$clockdir" ] && [ ! -L "$clockdir/clock-check.txt" ] &&
   printf 'Clock Check v1 | %s | Launcher OK | %s\n' "$stamp" "$display" >> "$clockdir/clock-check.txt"
then
    printf '%s\n' 'Result saved'
else
    printf '%s\n' 'Result not saved'
fi
printf '%s\n' 'Closing in 8 seconds'
sleep 8
exit 0
