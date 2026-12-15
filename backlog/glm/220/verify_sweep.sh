#!/usr/bin/env bash
# #220 self-check: regenerate the sweep and prove summary.tsv / profile TSVs are byte-identical
# and gate PNGs have identical pixels. Run from a clean worktree after checkout.
set -euo pipefail
cd "$(dirname "$0")/../../.."
TMP="$(mktemp -d)"
trap 'rm -rf "$TMP"' EXIT
bash backlog/glm/220/run_sweep.sh
cp backlog/glm/220/summary.tsv "$TMP/summary.tsv"
cp -a gates/regions220 "$TMP/gates1"
find gates/regions220/bank_in_channel/profiles -name '*.tsv' -exec sh -c 'for f; do cp "$f" "$0/$(basename "$f")"; done' "$TMP" {} +
bash backlog/glm/220/run_sweep.sh
diff -u "$TMP/summary.tsv" backlog/glm/220/summary.tsv
for f in gates/regions220/bank_in_channel/profiles/*.tsv; do
  diff -u "$TMP/$(basename "$f")" "$f"
done
python3 - "$TMP/gates1" "gates/regions220" <<'PY'
import sys
from pathlib import Path
from PIL import Image
import numpy as np
a, b = Path(sys.argv[1]), Path(sys.argv[2])
pa = sorted(p.relative_to(a) for p in a.rglob("*.png"))
pb = sorted(p.relative_to(b) for p in b.rglob("*.png"))
assert pa == pb, (len(pa), len(pb))
for rel in pa:
    ia = np.asarray(Image.open(a / rel).convert("RGB"))
    ib = np.asarray(Image.open(b / rel).convert("RGB"))
    if not np.array_equal(ia, ib):
        raise SystemExit(f"PNG pixels differ: {rel}")
print(f"PNG pixel-identical: {len(pa)}")
PY
echo "VERIFY_OK: summary.tsv, profile TSVs and gate PNG pixels deterministic"
