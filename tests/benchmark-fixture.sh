#!/usr/bin/env bash
# Generate the tagged FLAC library used for the issue #9 connected baseline.
set -euo pipefail

if (( $# != 1 )); then
    echo "Usage: $0 NEW_MUSIC_DIR" >&2
    exit 2
fi
mkdir -- "$1"
music="$(realpath "$1")"
scratch="$(mktemp -d)"
trap 'rm -rf -- "$scratch"' EXIT

ffmpeg -v error -f lavfi -i 'sine=frequency=997:sample_rate=44100:duration=180' \
    -ac 2 -c:a flac "$scratch/tone.flac"
for ((album = 0; album < 100; album++)); do
    printf -v artist_name 'Artist %02d' "$((album / 5))"
    printf -v album_name 'Album %03d' "$album"
    folder="$music/$artist_name/$album_name"
    mkdir -p -- "$folder"
    duration=4
    if (( album == 0 )); then
        duration=180
    fi
    for track in 1 2 3; do
        printf -v track_name 'Track %02d' "$track"
        ffmpeg -v error -i "$scratch/tone.flac" -t "$duration" -c copy \
            -metadata artist="$artist_name" -metadata album="$album_name" \
            -metadata title="$track_name" -metadata track="$track" "$folder/$track.flac"
    done
done
