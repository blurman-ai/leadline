#!/bin/bash
# Render the #259 clarity stills from data/film259_style.
# Usage: bash clear.sh /shared/path/gpu.lock [50|100]
set -euo pipefail
lock=${1:?Pass the shared Blender lock path}
percent=${2:-100}
case "$percent" in
    50) samples=32 ;;
    100) samples=96 ;;
    *) exit 2 ;;
esac
mkdir -p sb out
render() {
    local frame=$1 camera=$2
    shift 2
    flock "$lock" dl/blender-5.0.1-linux-x64/blender -b -t 4 --python-exit-code 1 \
        -P shot.py -- lituya bed "$camera" "$PWD/sb/$frame.png" "$percent" "$samples" "$@"
    cp "sb/$frame.png" "sb/$frame.json" out/
    uv run -q --no-project --with pillow python notes.py "out/$frame.png"
}
render head SHORE lines cut=Headland:3605:5013:3700:5341,Bay:4700:4497:4690:4838
render p8 ALONG lines transects=1857:5278:2077:4383:2772:5277:1856.94:5136.31:1994.24:5225.62
render wat DROP drop=120 post=4450:6540
