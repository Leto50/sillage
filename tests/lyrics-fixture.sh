#!/usr/bin/env bash
# Generate the tagged FLAC library used for the issue #32 lyrics validation.
# Every lyric line is synthetic test text written for Sillage.
set -euo pipefail

if (( $# != 1 )); then
    echo "Usage: $0 NEW_MUSIC_DIR" >&2
    exit 2
fi
mkdir -- "$1"
folder="$(realpath "$1")/Sillage Lyrics/Timing Fixture"
mkdir -p -- "$folder"

track() {
    local number=$1 title=$2 frequency=$3
    shift 3
    ffmpeg -v error -f lavfi -i "sine=frequency=$frequency:sample_rate=44100:duration=60" \
        -ac 2 -c:a flac -metadata artist="Sillage Lyrics" -metadata album="Timing Fixture" \
        -metadata title="$title" -metadata track="$number" "$@" "$folder/0$number.flac"
}

# A sidecar .lrc with centisecond times, a repeated line, a gap and enhanced word tags.
track 1 "Sidecar Timing" 440
cat > "$folder/01.lrc" <<'EOF'
[ar:Sillage Lyrics]
[ti:Sidecar Timing]
[la:en]
[00:02.00]First synthetic line
[00:06.00]Second line arrives on time
[00:10.00][00:30.00]A repeated chorus line
[00:14.00]<00:14.00>Word <00:14.60>tags <00:15.20>here<00:16.00>
[00:18.00]
[00:22.00]After an instrumental gap
[00:26.00]Unicode: café, 夜空, שלום, 🎶
[00:34.00]Closing line
[00:38.00]
EOF

# LRC stored in the plain lyrics tag, with millisecond times.
track 2 "Tagged Timing" 523 -metadata LYRICS="$(printf '%s\n' \
    '[00:01.250]Tagged line one' '[00:04.500]Tagged line two' '[00:08.750]Tagged line three' \
    '[00:12.000]Tagged line four' '[00:16.000]')"

track 3 "Plain Words" 659 -metadata LYRICS="$(printf '%s\n' \
    'Plain synthetic verse' 'Without any timing' '' 'Second stanza, accents éàü')"

track 4 "No Lyrics" 784
