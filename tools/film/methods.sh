#!/usr/bin/env bash
# Run from data/film259_style. Build the product probe, draw the still, or write the reveal frames.
set -euo pipefail
root=$(git rev-parse --show-toplevel)
build="$root/build/film"
export PYTHONDONTWRITEBYTECODE=1 OPENBLAS_NUM_THREADS=1

case "${1:-still}" in
    data)
        mkdir -p met
        cmake -S "$root" -B "$build" -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF
        cmake --build "$build" --target leadline_product -j 4
        "${CXX:-c++}" -std=c++20 -O2 -I"$root/src" "$root/tools/film/methods.cpp" \
            "$build/libleadline_product.a" -pthread -o "$build/methods"
        "$build/methods" mesh lituya.chart 2000 4000 8500 7400 > met/lituya.json &
        mesh=$!
        "$build/methods" axis lmoee.chart 2200 4200 5200 5700 > met/lmoee.json &
        axis=$!
        "$build/methods" scene fc 0:0 300:10 600:25 1500:40:s > met/slope.json &
        slope=$!
        "$build/methods" scene power 0:0 1000:20 2000:31.7 3000:41.6 > met/shore.json &
        shore=$!
        failed=0
        for job in "$mesh" "$axis" "$slope" "$shore"; do
            wait "$job" || failed=1
        done
        exit "$failed"
        ;;
    still)
        mkdir -p sb
        uv run -q --no-project --with numpy --with pillow python methods.py still sb/met.png
        ;;
    frames)
        uv run -q --no-project --with numpy --with pillow python methods.py frames "${2:?frames directory required}" "${3:-30}"
        ;;
    *) exit 2 ;;
esac
