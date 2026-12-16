#!/usr/bin/env bash
set -euo pipefail

export QT_QPA_PLATFORM=xcb QT_QUICK_BACKEND=software
trap 'pkill -TERM -x sillage || true' EXIT

gtk-launch sillage
gdbus wait --session --timeout 15 org.mpris.MediaPlayer2.sillage
player_pid=$(pgrep -u "$(id -u)" -x sillage)
test "$(readlink "/proc/$player_pid/exe")" = /usr/bin/sillage
gdbus call --session --dest org.mpris.MediaPlayer2.sillage \
    --object-path /org/mpris/MediaPlayer2 --method org.freedesktop.DBus.Properties.Get \
    org.mpris.MediaPlayer2 Identity | grep -F Sillage
