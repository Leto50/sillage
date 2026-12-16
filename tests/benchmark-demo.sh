#!/usr/bin/env bash
# Run paired process-clean launches followed by the built-in transition workload.
set -euo pipefail

if (( $# != 5 )); then
    echo "Usage: $0 SILLAGE OUTPUT_DIR REVISION REFRESH_HZ ENVIRONMENT_DESCRIPTION" >&2
    exit 2
fi
runner="$(dirname "$(realpath "$0")")/benchmark.py"
app="$(realpath "$1")"
out="$2"
revision="$3"
refresh="$4"
description="$5"
mkdir -- "$out"
profile="$(mktemp -d)"
trap 'rm -rf -- "$profile"' EXIT
export XDG_CONFIG_HOME="$profile/config"
export XDG_CACHE_HOME="$profile/cache"
export XDG_DATA_HOME="$profile/data"
export XDG_STATE_HOME="$profile/state"

measure() {
    local name="$1"
    shift
    python3 "$runner" --out "$out/$name.jsonl" --revision "$revision" --refresh "$refresh" \
        --describe "$description" "$@"
}
for trial in 1 2 3; do
    export XDG_CACHE_HOME="$profile/cache-$trial"
    measure "startup-fresh-$trial" --phase idle=3 -- "$app" --demo
    measure "startup-reused-$trial" --phase idle=3 -- "$app" --demo
done
measure demo-idle --phase idle=30 -- "$app" --demo
for trial in 1 2 3; do
    measure "demo-transitions-$trial" --phase transitions=10 --interval 0.5 --allow-exit -- "$app" --smoke
done
