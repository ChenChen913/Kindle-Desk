#!/bin/sh
# Name: Screen Check
# Author: Kindle Desk Clock
# One offline measurement. Never evaluate command output or save raw diagnostics.
PATH=/usr/bin:/bin:/usr/sbin:/sbin
export PATH
dir=/mnt/us/DeskClock
native=$dir/screenprobe
fbink=/mnt/us/libkh/bin/fbink
modefile=/sys/class/graphics/fb0/mode
report=$dir/screen-check.txt

if [ ! -d "$dir" ] || [ -L "$dir" ] || [ -L "$report" ] ||
   { [ -e "$report" ] && [ ! -f "$report" ]; }; then
    printf '%s\n' 'Result folder unavailable'
    exit 1
fi
exec 3>>"$report" || exit 1
record() {
    printf '%s\n' "$1" >&3 || exit 1
    printf '%s\n' "$1"
}

# Return only two positive ASCII integers. Do not mistake padded virtual sizes for visible sizes.
valid_dim() {
    case "$1" in ''|*[!0-9]*|0*|??????*) return 1;; esac
    [ "$1" -le 16384 ]
}
valid_size() {
    case "$1" in *x*) valid_dim "${1%%x*}" && valid_dim "${1#*x}";; *) return 1;; esac
}
record "Screen Check v2 | $(date -u '+%Y-%m-%d %H:%M UTC') | Launcher OK"
if command -v awk >/dev/null 2>&1; then record 'awk=present'; else record 'awk=missing'; fi

native_size=
if [ ! -f "$native" ]; then
    record 'native=missing'
elif [ ! -x "$native" ]; then
    record 'native=not-executable'
else
    value=$("$native" 3>&- </dev/null 2>/dev/null)
    rc=$?
    if [ "$rc" = 0 ] && valid_size "$value"; then
        native_size=$value
        record "native=$value"
    else
        case "$value" in
            open-error-*|ioctl-error-*)
                n=${value##*-}
                if valid_dim "$n"; then record "native=${value%%-*}-error-$n"
                else record "native=exit-$rc"; fi;;
            *) record "native=exit-$rc";;
        esac
    fi
fi

fb_size=
if [ ! -f "$fbink" ]; then
    record 'fbink=missing'
elif [ ! -x "$fbink" ]; then
    record 'fbink=not-executable'
else
    state=$("$fbink" -e 3>&- </dev/null 2>/dev/null)
    rc=$?
    if [ "$rc" != 0 ]; then
        record "fbink=exit-$rc"
    elif [ -z "$state" ]; then
        record 'fbink=empty'
    else
        w=${state#*screenWidth=}
        h=${state#*screenHeight=}
        w=${w%%;*}
        h=${h%%;*}
        case "$state" in
            *screenWidth=*screenHeight=*|*screenHeight=*screenWidth=*)
                if valid_dim "$w" && valid_dim "$h"; then fb_size="${w}x${h}"; fi;;
        esac
        if [ -n "$fb_size" ]; then record "fbink=$fb_size"
        else record 'fbink=unrecognized'; fi
    fi
fi

mode_size=
if [ -r "$modefile" ]; then
    value=
    IFS= read -r value < "$modefile" || :
    value=${value#*:}
    value=${value%%[pi-]*}
    if valid_size "$value"; then mode_size=$value; fi
fi
record "mode=${mode_size:-unavailable}"
chosen=
for size in "$native_size" "$fb_size" "$mode_size"; do
    [ -n "$size" ] || continue
    if [ -n "$chosen" ] && [ "$chosen" != "$size" ]; then chosen=disagree; break; fi
    chosen=$size
done
record "Screen ${chosen:-unavailable}"
record 'Complete'
exec 3>&-
sleep 6
exit 0
