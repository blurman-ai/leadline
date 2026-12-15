#!/usr/bin/env bash
# #217 audit runner: compile regime_audit (links existing leadline_lab/leadline_product) and run
# the frozen real charts + trench_80 + v1/v2. Deterministic; writes raw files under raw/.
set -euo pipefail
cd "$(dirname "$0")/../../.."   # repo root
ROOT="$(pwd)"
DATA_LOCAL="/home/localadm/projects/leadline/data-local/crossband_typed_194"
DATA_ENC="/home/localadm/projects/leadline/data/enc/crossband"
mkdir -p backlog/glm/217/raw
# Build lab libs if absent (LEADLINE_BUILD_LABS=ON needed for fusion_lab/profile_chain/face_set).
if [ ! -f build/labs/libleadline_lab.a ]; then
  cmake -B build/labs -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug -DLEADLINE_BUILD_LABS=ON >/dev/null
  cmake --build build/labs --target leadline_lab -j"$(nproc)" >/dev/null
fi
g++ -std=c++20 -O2 -fopenmp -I src backlog/glm/217/regime_audit.cpp \
  build/labs/libleadline_lab.a build/labs/libleadline_product.a -o backlog/glm/217/regime_audit
export OMP_NUM_THREADS="${OMP_NUM_THREADS:-$(nproc)}"
BIN=./backlog/glm/217/regime_audit
OUT=backlog/glm/217/raw

run() { echo "RUN $1"; "$BIN" "$@" ; }

run trench_80 "${DATA_ENC}/trench_80.chart" --maxsamples 300 > "$OUT/trench_80.txt"
run v1 v1 --maxsamples 200 > "$OUT/v1.txt"
run v2 v2 --zone v2_channel 300 70 800 850 --maxsamples 120 > "$OUT/v2.txt"
run GR4APP12 "${DATA_LOCAL}/GR4APP12.chart" --zone gr4_bend 26807.44 32365.42 34807.44 40365.42 --maxsamples 120 > "$OUT/GR4APP12.txt"
run GR3CFQQK "${DATA_LOCAL}/GR3CFQQK.chart" --zone gr3_basin 34340 50665 37161 52696 --maxsamples 120 > "$OUT/GR3CFQQK.txt"
run JP44MONC "${DATA_LOCAL}/JP44MONC.chart" --zone jp44_shelf 7136.15 7839.27 15136.15 15839.27 --maxsamples 120 > "$OUT/JP44MONC.txt"
run US3EC08M "${DATA_LOCAL}/US3EC08M.chart" --maxsamples 300 > "$OUT/US3EC08M.txt"
run AU439145 "${DATA_LOCAL}/AU439145.chart" --maxsamples 250 > "$OUT/AU439145.txt"
run NO3B1208 "${DATA_LOCAL}/NO3B1208.chart" --maxsamples 250 > "$OUT/NO3B1208.txt"
run JP34NC8G "${DATA_LOCAL}/JP34NC8G.chart" --zone jp34_whole 0 0 1e9 1e9 --maxsamples 250 > "$OUT/JP34NC8G.txt"
cat "$OUT"/*.txt > backlog/glm/217/audit_raw.txt
echo "wrote backlog/glm/217/audit_raw.txt"
