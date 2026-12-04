#!/bin/sh
# Monta cartões SD externos (TF-2 em /media/external e cartões/USB extras em /media/external-<dev>)
# e notifica o Puppy (SIGUSR1) para recarregar a lista de jogos automaticamente.

M_PRIMARY=/media/external
L=/run/external-card.lock

n=0
until mkdir "$L" 2>/dev/null; do n=$((n + 1)); [ $n -ge 30 ] && break; sleep 1; done
trap 'rmdir "$L" 2>/dev/null' EXIT

mtp() {
    local action="$1" label="$2"
    [ -f /run/umtprd.pid ] && kill -0 "$(cat /run/umtprd.pid)" 2>/dev/null && umtprd "-cmd:$action:$label" >/dev/null 2>&1
}

notify_puppy() {
    for pid in $(pidof puppy 2>/dev/null); do
        kill -USR1 "$pid" 2>/dev/null || true
    done
}

ensure_roms_dirs() {
    local root="$1"
    if [ ! -d "$root/roms" ]; then
        for d in nes snes gba gbc gb psx psp genesis sms gg segacd dos; do
            mkdir -p "$root/roms/$d/icons"
        done
    fi
}

mount_best_fat() {
    local base_dev="$1" target="$2" label="$3"
    mountpoint -q "$target" && df "$target" >/dev/null 2>&1 && return 0
    while mountpoint -q "$target"; do umount -l "$target" 2>/dev/null; done

    set -- /sys/block/"$base_dev"/"$base_dev"p*
    [ -e "$1" ] || set -- /sys/block/"$base_dev"/"$base_dev"[0-9]*
    [ -e "$1" ] || set -- /sys/block/"$base_dev"

    best=""; size=0; btype=""
    for p in "$@"; do
        [ -e "$p" ] || continue
        d=${p##*/}
        s=$(cat "$p/size" 2>/dev/null)
        [ -n "$s" ] || continue
        t=$(blkid "/dev/$d" 2>/dev/null | sed -n 's/.*TYPE="\([^"]*\)".*/\1/p')
        case "$t" in vfat|exfat) ;; *) continue ;; esac
        [ "$s" -gt "$size" ] && { best=$d; size=$s; btype=$t; }
    done
    [ -n "$best" ] || return 1

    mkdir -p "$target"
    mount -t "$btype" -o rw,noatime,uid=1000,gid=1000,umask=022 "/dev/$best" "$target" || return 1
    ensure_roms_dirs "$target"
    mtp mount "$label"
    return 0
}

dev_base() {
    case "$1" in
        mmcblk[0-9]*) echo "${1%%p*}" ;;
        sd[a-z]*)     echo "${1%%[0-9]*}" ;;
        *)            echo "$1" ;;
    esac
}

case "$1" in
    add)
        base=$(dev_base "${2:-mmcblk1}")
        if [ "$base" = "mmcblk1" ]; then
            mount_best_fat "mmcblk1" "$M_PRIMARY" "External card" && notify_puppy
        else
            mount_best_fat "$base" "/media/external-$base" "External ($base)" && notify_puppy
        fi
        ;;
    remove)
        base=$(dev_base "${2:-mmcblk1}")
        if [ "$base" = "mmcblk1" ]; then
            target="$M_PRIMARY"; label="External card"
        else
            target="/media/external-$base"; label="External ($base)"
        fi
        mountpoint -q "$target" && mtp unmount "$label"
        sync
        while mountpoint -q "$target"; do umount "$target" 2>/dev/null || umount -l "$target"; done
        [ "$base" != "mmcblk1" ] && rmdir "$target" 2>/dev/null
        notify_puppy
        ;;
    scan)
        for blk in /sys/block/mmcblk[1-9] /sys/block/sd[a-z]; do
            [ -e "$blk" ] || continue
            base=${blk##*/}
            if [ "$base" = "mmcblk1" ]; then
                mount_best_fat "mmcblk1" "$M_PRIMARY" "External card"
            else
                mount_best_fat "$base" "/media/external-$base" "External ($base)"
            fi
        done
        notify_puppy
        ;;
    mtp)
        mountpoint -q "$M_PRIMARY" && mtp mount "External card"
        for d in /media/external-*; do
            mountpoint -q "$d" && mtp mount "External (${d##*-})"
        done
        ;;
esac
exit 0
