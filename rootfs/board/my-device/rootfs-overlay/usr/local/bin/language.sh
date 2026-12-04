#!/bin/sh
# language.sh get|set <code>
# Supported codes: zh, es, en, fr, pt, ru, id, de, ja, sw
# Persists the console language in /etc/player-flags/language and
# updates RetroArch's user_language setting.

LANG_FILE=/etc/player-flags/language
RA_CFG=/home/player/.config/retroarch/retroarch.cfg

is_valid_lang() {
    case "$1" in
        zh|es|en|fr|pt|ru|id|de|ja|sw) return 0 ;;
        *) return 1 ;;
    esac
}

ra_lang_id() {
    case "$1" in
        en) echo 0 ;;  # RETRO_LANGUAGE_ENGLISH
        ja) echo 1 ;;  # RETRO_LANGUAGE_JAPANESE
        fr) echo 2 ;;  # RETRO_LANGUAGE_FRENCH
        es) echo 3 ;;  # RETRO_LANGUAGE_SPANISH
        de) echo 4 ;;  # RETRO_LANGUAGE_GERMAN
        pt) echo 7 ;;  # RETRO_LANGUAGE_PORTUGUESE_BRAZIL
        ru) echo 9 ;;  # RETRO_LANGUAGE_RUSSIAN
        zh) echo 12 ;; # RETRO_LANGUAGE_CHINESE_SIMPLIFIED
        id) echo 24 ;; # RETRO_LANGUAGE_INDONESIAN
        sw) echo 0 ;;  # Fallback to English in RetroArch
        *)  echo 0 ;;
    esac
}

cur=$(tr -d ' \t\r\n' < "$LANG_FILE" 2>/dev/null)
is_valid_lang "$cur" || cur=en

case "$1" in
    get)
        echo "$cur"
        exit 0
        ;;
    set)
        new=$2
        if ! is_valid_lang "$new"; then
            echo "unsupported language: $new" >&2
            exit 2
        fi
        mkdir -p /etc/player-flags
        printf '%s\n' "$new" > "$LANG_FILE"
        if [ -f "$RA_CFG" ]; then
            ra_id=$(ra_lang_id "$new")
            if grep -q '^user_language =' "$RA_CFG"; then
                sed -i "s/^user_language = .*/user_language = \"$ra_id\"/" "$RA_CFG"
            else
                printf '\nuser_language = "%s"\n' "$ra_id" >> "$RA_CFG"
            fi
        fi
        exit 0
        ;;
    *)
        echo "usage: $0 get|set <code>" >&2
        exit 2
        ;;
esac
