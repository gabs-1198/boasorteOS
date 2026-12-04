#!/bin/sh
# Opens the localized User Guide for the active console language.

LANG_CODE=$(tr -d ' \t\r\n' < /etc/player-flags/language 2>/dev/null)
DOC="/usr/share/doc/user_guide.txt"

if [ -n "$LANG_CODE" ] && [ -f "/usr/share/doc/user_guide.${LANG_CODE}.txt" ]; then
    DOC="/usr/share/doc/user_guide.${LANG_CODE}.txt"
fi

doas evsieve --input /dev/input/event2 grab --map btn:dpad_up key:up --map btn:dpad_down key:down --output repeat=enable &
EVSIEVE_PID=$!
less "$DOC"
kill "$EVSIEVE_PID" 2>/dev/null
