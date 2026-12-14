# Gallery — #204 scheduler starvation and flat-sounding fake islands

> All figures are **with answer** (hidden charted isobath `REF` dashed black, reconstructed `RECON` red,
> bracketing source contours cyan/blue, charted soundings grey with amber rings for `z = L`). Regenerate with:
> ```bash
> PYTHONPATH=tools python3 tools/plot_inverse204_gallery.py \
>   --data-dir /home/localadm/projects/leadline/data-local/crossband_typed_194 \
>   --work-dir data-local/inverse204 \
>   --out-dir gates/204
> ```

1. **`gates/204/jp44_starvation.png`** — Site 1: JP44MONC hidden 10 m, `canonical` with the Dean strip profile
   ON (`--holdout 10 --sample-step 25`), 4 panels = `budget ∈ {4096, 16384} × needGain ∈ {0, 10}`.
   - Top row (`needGain = 0`): **0 site insertions** at both budgets, `segs = 13`, local `ref→rec` max
     `1181.3 m` — the missing 10 m branch east of the site sounding and the straight-edged polyline are
     identical at 4096 and 16384.
   - Bottom-left (`budget 4096, needGain 10`): 5 site insertions, `segs = 16`, local max still `1181.3 m`.
   - Bottom-right (`budget 16384, needGain 10`): 8 site insertions, `segs = 15`, local `ref→rec`
     `291.1 / 651.5 / 813.6 m` (mean / p95 / max) — the site is no longer starved.
2. **`gates/204/jp44_fake_islands.png`** — Site 1: `tension maxSpacing=100 m, tensionScale=10, depthPower=1.5,
   pcg=5000`.
   - Top-left (`--tension-flat-sounding-tension` off): **two closed fake 10 m rings** — an elongated one
     around `(9817, 14057)–(10138, 14785)` (area 0.55 km², a +7 cm lens) and a small one at `(10095, 12286)`
     (a +1.7 mm bump); `unexc50 = 1 (57.5°)` sits on the small ring; local max `878.6 m`.
   - Top-right (`--tension-flat-sounding-tension 100`): **both rings gone**, `unexc50 = 0` (`maxTurn10 32.2°`),
     local `ref→rec` `296.4 / 606.5 / 624.2 m`; the reconstructed 10 m line follows the hidden `REF` through
     the shelf. `wiggleRatio = 2.06` fails the #198 gate — the guard's measured cost (LEDGER).
   - Bottom row: zoom of the loop region for the same two runs.
3. **`gates/204/gr4_starvation.png`** — Site 2: GR4APP12 hidden 100 m bend (`--holdout 100`).
   - Top-left: `canonical` profile ON, `budget 4096`, `needGain = 0` — the bend is starved: 122 crop nodes,
     `unexc50 = 11 (133.8°)`, crop `ref→rec` max `964.9 m`, jagged turn at `(29874, 37204)`.
   - Top-right: `needGain = 10`, same budget — 169 crop nodes, local max `526.5 m`, the bend turn smooths.
   - Bottom-left: `needGain = 10`, `budget 16384` — 903 crop nodes, `unexc50 = 1`, max `498.0 m`.
   - Bottom-right: `tension` default (`pcg = 5000`), the #201 reaching reference (`unexc50 = 0`, max `513.9 m`).
