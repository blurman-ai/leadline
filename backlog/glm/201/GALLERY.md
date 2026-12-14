# Gallery — #201 Inverse reachability on two frozen sites (with answer)

> All figures are **with answer** (hidden charted isobath shown as dashed black `REF` alongside reconstructed `RECON` in red, source bracketing contours in cyan/blue, and charted `SOUNDG` as grey dots / amber rings for `z = L`). Regenerate with:
> ```bash
> python3 tools/plot_inverse201_gallery.py \
>   --data-dir /home/localadm/projects/leadline/data-local/crossband_typed_194 \
>   --work-dir data-local/inverse201 \
>   --out-dir gates/201
> ```

1. **`gates/201/jp44_reachability.png`** — Site 1: JP44MONC, hidden 10 m around sounding `(11136.15, 11839.27)` (`[8136, 14136] × [8839, 14839]`).
   - Top-left: `naive` / `canonical` (budget 4096) — 0 insertions in site, `unexc50=3 (180°)`, `refMax=1181 m` (`FAIL`).
   - Top-right: `#200 --sched-local-relax` (`budget=32768, --no-sched-profile, r=1000, s=32`) — angular polyline, `unexc50=6`, `refMax=796 m` (`FAIL`).
   - Bottom-left: `tension` default (`maxSpacingM=350 m, pcg=5000`) — reaches `(11136, 11839)` but with a `116°` kink (`unexc50=5`, `FAIL`).
   - Bottom-right: `tension` (`maxSpacingM=100 m, tensionScale=10, depthPower=1.5, pcg=5000`) — smooth through `(11136, 11839)` (`<40°`, scalar `gate=PASS`), but visual inspection reveals two biharmonic fake islands around neighbouring `z=10.00 m` soundings `(10095, 12286)` and `(9820, 14060)–(10136, 14780)`, and a structural ~600 m offset on the SW shelf where `REF` sits ~500 m east of pinned `z=10.00 m` sounding `(9023, 10067)`.
2. **`gates/201/gr4_reachability.png`** — Site 2: GR4APP12, hidden 100 m bend (`[26807.44, 34807.44] × [32365.42, 40365.42]`, spike at `(29874, 37204)`).
   - Top-left: `naive` — jagged spikes (`unexc50=13, 132°`, `refMax=965 m`, `FAIL`).
   - Top-right: `#200 --sched-local-relax` (`budget=32768, --no-sched-profile, r=1000, s=32`) — shifted up to `1021 m` off truth with `unexc50=17` (`FAIL`).
   - Bottom-left: `tension` default (`pcg=5000`) — simplest reaching setting (`unexc50=0, 48.3°`, `refMax=514 m`, `PASS`).
   - Bottom-right: `tension + --tension-contour-kink-hinges + --tension-aniso 3.0` (`pcg=5000`) — clean bend match (`unexc50=0, 43.2°`, `refMax=356 m`, `recMax=325 m`, `PASS`).
3. **`gates/201/gr4_section_trace.png`** — 1D vertical cross-section `(29500, 37209) → (31800, 37209)` through the GR4APP12 bend showing why `#200 LocalRelaxer` fails: `1/d` weights bias depths 15–30 m shallow across the strip and create three spurious 100 m crossings (`30097, 30155, 30437`), whereas `tension` and `canonical global` produce a smooth monotone crossing (`30475 / 30469`).
