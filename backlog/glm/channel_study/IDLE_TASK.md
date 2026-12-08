# Overnight Research Task — Channels, Fairways & Thalwegs in `tension_surface`

## Goal & Creative Mandate

Our `tension_surface` (`src/interpolate/tension_surface.{h,cpp}`) now has strong open-shelf geomorphology (`#159`: promoted `P1` monotone contour normals, `P2/P10` adaptive Dean coastal profile, `P3` headland/bay plan curvature, `P8` along-contour-strike anisotropy, plus the flat-face bracket fix).

**What is still weak:** **channels, fairways, submarine valleys/canyons, and narrow bays** (`P6 + P7` + `#119`).
In `#159` Phase 4, a first rough `thalwegWeight` hook slightly helped `JP34NC8G` (`ref 98.2 → 97.6 m`) but regressed `US3EC08M` (`recon 170.8 → 177.3 m`, `ref 255.3 → 259.2 m`) because `floodFlatClass` treated wide flat bays as "channel pits" and did not propagate a real longitudinal thalweg profile along the fairway.

**You are an autonomous researcher — do NOT box yourself into a single pre-baked formula.**
You are free to:
- Inspect real charts and **build your own diagnostic "eyes and hands"** (new or extended C++ tools, longitudinal & perpendicular `section_profile` cuts, channel-mouth bridging detectors, plan-view zoom crops, 3D/2D comparison panels) so you can *actually see* how channels behave before and after every idea.
- Prototype ideas fast in Python (`backlog/glm/channel_study/prototypes/`) on real channel patches before porting winners to C++.
- Modify `src/interpolate/tension_surface.{h,cpp}`, `src/geomorph/`, and `tools/` freely to test genuinely new clean-room hypotheses (e.g., medial-axis / CAT fairway filtering, longitudinal sounding-anchored thalweg guidance, channel-axis anisotropic diffusion, Rule-of-V's valley/canyon normal steering, river-bend `P9` corridor detection vs. open-coast `P3`, etc.).
- Fix any bugs you encounter along the way (with unit tests).
- **Look at every rendered image yourself** as a critical hydrographer. A better scalar metric does NOT count if the channel pinches shut, bridges across the mouth, spawns fake islands/spikes, or degrades open shelves.

---

## Real Data Available (Channels, Fairways & Full Corpus)

1. **Channel / Harbour / Canyon Focus Charts:**
   - `data/enc/crossband/trench_80.chart` (clean deep trench/channel)
   - `tests/fixtures/real/enc_us5ny1cm_sub.chart` (New York harbour: dredged fairway + quay walls + soundings)
   - `data/enc/crossband/US5BALAD.chart`, `US5BALAE.chart`, `US5BALAF.chart` (US Band-5 harbour/channel charts)
   - `data/enc/crossband/AU5CPT01.chart`, `GR5V6K02.chart`, `JP54NC8H.chart` (Band-5 harbour/approach charts)
   - Narrow bays & channels on Band-3/4 charts: `JP34NC8G.chart`, `GR4APP12.chart` (`rc=53` bay), `GR3CFQQK.chart` (`rc=22` wide bay)
2. **Existing Geomorphology Building Blocks in `src/geomorph/`:**
   - `skeleton.h` (`contourSkeleton`, `pruneSkeletonComponents`, `skeletonPolylines`, `floodFlatClass`, `thalwegOnFlats`, `thalwegFromChart`)
   - `thalweg.h` (longitudinal sounding-anchored thalweg depth)
   - `corridor.h` (`classifyCorridor`, `Corridor::Channel`, `closureStats`)
   - `carve.h`, `bank_pit.h`, `wall_zdouble.h`
3. **Full Regression Guard (5 ENC Probe Charts + 5 Cross-Band Pairs):**
   - Probe: `GR4APP12`, `GR3CFQQK`, `US3EC08M`, `AU439145`, `JP34NC8G`
   - Cross-band (`crossband_bench`): `GR4APP12__GR5V6K02`, `GR3CFQQK__GR5QQK01`, `US3EC08M__US5BALAD`, `AU439145__AU5CPT01`, `JP34NC8G__JP54NC8H`

---

## Research Questions to Answer & Verify

1. **Build Eyes First — Where Do Channels Actually Fail Today?**
   - Run current `tension_surface` on the channel/harbour charts above and render **plan-view zooms + longitudinal along-thalweg profiles + cross-channel vertical profiles** (`tools/section_profile` or a new diagnostic tool you add).
   - Identify concrete failure modes with coordinates and pictures:
     - *Channel bridging / mouth pinching* (isobath cuts straight across a canyon/bay/fairway mouth instead of extending inshore),
     - *Shallow pinching between sparse fairway soundings* (surface lifts between two deep channel soundings),
     - *False-positive channel detection on open shelves* (why old `thalwegWeight` hurt `US3EC08M`),
     - *Fluvial bend asymmetry (`P9`)* if any real river/channel bends show cut-bank vs. point-bar behavior.
2. **Design & Iterate Clean-Room Channel Mechanisms:**
   - Formulate 2–3 distinct clean-room hypotheses (citing public literature: Thibault & Gold 2000, Prasad 1997, Dakowicz & Gold 2002/2003, Merwade et al. 2006, Wood 1996, IHO C-13, etc.).
   - Prototype quickly on 2–3 concrete channel patches, inspect the rendered visuals yourself, discard what looks ugly or doesn't move the needle, and port only what genuinely improves channel geometry.
3. **Prove Zero Regression on the Full Corpus:**
   - Any change promoted to default (or kept as an improved opt-in) must:
     - Preserve all invariants (`originals == 0`, `bracket_viol == 0`, `danglingInteriorEnds == 0`, `isobathOnLand == 0`, deterministic, zero flat-face pyramid spikes).
     - Show **zero regression** on `US3EC08M` and all 5 Band-5 `p95_over` guards.
     - Clearly improve real channel/fairway reaches both **visually** (before/after crops + longitudinal/cross profiles in `backlog/glm/channel_study/crops/` and `gates/`) and **quantitatively**.
4. **Honest Documentation of Both Wins AND Rejected Ideas:**
   - Write a clear, concise `backlog/glm/channel_study/REPORT.md` with exact tables, embedded/linked before-after images, what worked, and **what was tried and rejected (and why)**.
   - Update `docs/GEOMORPH_PRINCIPLES.md` (`P6`, `P7`, `P9`) if status/numbers change.

---

## Hard Safety & Engineering Rules

1. **No git write operations:** Do NOT run `git commit`, `git push`, `git checkout`, `git reset`, or `git stash`.
2. **Memory & time caps on EVERY binary invocation:** Always run heavy binaries (`crossband_bench`, `naive_worst_probe`, `leadline_tests`, etc.) inside a subshell with `ulimit -v 6291456` (6 GB cap; use 2 GB for `leadline_tests`) and `timeout`. Never run uncapped processes.
3. **Clean-room & TIN-only:** Publicly published methods only (cite them). No depth raster/grid in `src/`. Exact integer predicates (`orient2d`/`incircle`). All pipeline logic in C++; Python only for plotting, orchestration, and `prototypes/` experiments.
4. **Code quality on any `src/` / `tools/` / `tests/` edits:**
   - `clang-format-18`, `cppcheck`, `lizard -L 30 -C 15 -a 5` clean (0 warnings).
   - `ctest --output-on-failure` 100% green (under `ulimit -v 2097152`).
   - Add unit tests for every new mechanism or bug fix.
5. **Resumable, disk-first workflow:** Save every run log, CSV, and crop under `backlog/glm/channel_study/` and update `REPORT.md` incrementally after each milestone so nothing is lost if interrupted.
6. **English-only in repository files** (`REPORT.md`, scripts, code comments).
