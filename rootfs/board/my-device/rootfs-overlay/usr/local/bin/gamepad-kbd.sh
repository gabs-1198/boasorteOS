#!/bin/sh
# Bridges GA36-MB Gamepad evdev events to virtual keyboard events via evsieve.
# Detects the gamepad dynamically instead of hardcoding /dev/input/event2.
# Emulator modes do NOT grab the device so triggerhappy hotkeys (START+SELECT,
# POWER, FN+VOL) continue to work.

MODE=${1:-mednafen}

PAD=
for e in /sys/class/input/event*; do
    [ -r "$e/device/name" ] || continue
    if [ "$(cat "$e/device/name" 2>/dev/null)" = "GA36-MB Gamepad" ]; then
        PAD="/dev/input/${e##*/}"
        break
    fi
done
[ -n "$PAD" ] || PAD=/dev/input/event2

case "$MODE" in
    mednafen)
        exec doas evsieve --input "$PAD" \
            --map btn:dpad_up key:up \
            --map btn:dpad_down key:down \
            --map btn:dpad_left key:left \
            --map btn:dpad_right key:right \
            --map btn:south key:z \
            --map btn:east key:x \
            --map btn:west key:a \
            --map btn:north key:s \
            --map btn:tl key:q \
            --map btn:tr key:w \
            --map btn:start key:enter \
            --map btn:select key:rightshift \
            --output
        ;;
    picodrive)
        exec doas evsieve --input "$PAD" \
            --map btn:dpad_up key:up \
            --map btn:dpad_down key:down \
            --map btn:dpad_left key:left \
            --map btn:dpad_right key:right \
            --map btn:west key:z \
            --map btn:south key:x \
            --map btn:east key:c \
            --map btn:north key:a \
            --map btn:tl key:s \
            --map btn:tr key:d \
            --map btn:start key:enter \
            --map btn:select key:escape \
            --output
        ;;
    tui-less)
        exec doas evsieve --input "$PAD" grab \
            --map btn:dpad_up key:up \
            --map btn:dpad_down key:down \
            --output repeat=enable
        ;;
    tui-pager)
        exec doas evsieve --input "$PAD" grab \
            --map btn:dpad_up key:up \
            --map btn:dpad_down key:down \
            --map btn:dpad_left key:pageup \
            --map btn:dpad_right key:pagedown \
            --map btn:south key:q \
            --output repeat=enable
        ;;
    tui-alsa)
        exec doas evsieve --input "$PAD" grab \
            --map btn:dpad_up key:up \
            --map btn:dpad_down key:down \
            --map btn:dpad_right key:right \
            --map btn:dpad_left key:left \
            --map btn:south key:esc \
            --output repeat=enable
        ;;
    *)
        echo "Usage: $0 {mednafen|picodrive|tui-less|tui-pager|tui-alsa}" >&2
        exit 1
        ;;
esac
