# 042 — Bank/pit detection by closed contour + lift/depress to measured amplitude

- Stage: 4 (geomorphology)
- Module: GEOMORPH / CONTOUR / INTERPOLATE
- Complexity: medium
- Depends on: 021 (contours), 025 (signed `planCurvatureAt`), `sample`/`sampleDepth`
- Blocks: — (complements 025/053 banks; mirrors 051 channels)

## Context (read first)

Public geomorphometric fact: closed contour (or one enclosing a point) = local extremum—bank (rise) or pit (depression). This is the **second, independent** sign from signed curvature (Wood 1996; rule of slope hachures / depression hachures).

Any outcome is a result. No soundings inside loop—nothing to deepen/raise, naive is right, honest finding.

## What to do

- **A. Detect closed loops** in the isobath set (topology: closed, no self-intersections).
- **B. Bank/pit classification:** sign by enclosed soundings relative to loop level **+** confirmation by signed curvature (kc) from 025. Agree → accept; disagree → don't touch.
- **C. Amplitude—only from soundings inside loop** (measurement). No soundings → don't invent: geometric fallback with **low confidence**, or naive.
  - **SHOAL-BIAS (hydrography, safety):** raise bank to **SHALLOWEST** sounding inside, NOT average (can't average shoals—IHO S-44, CUBE shoal-bias; see DECISIONS 2026-06-21). Pit—symmetrically to deepest. Current classif. in `bank_pit.cpp` by average = TPI-sign (bank/pit), but amplitude—by shoal-bias.
- **D. Lift/depress** surface to measured shallow/deep with **bracket clamp**; originals-exact.
- Determinism: fixed traversal; export layer + section to viewer (050/052).

## Acceptance (DoD)

- **Gate contribution:** in viewer bank/pit highlighted; dynamic section naive vs lift vs truth; toggle naive/improved.
- **Invariant tests** (`tests/closed_contour_test.cpp`, `LL_TEST`):
  - *Detection/sign:* fixture with one closed bank and one pit—classifies correctly (2–3 manual cases).
  - *Measurement:* amplitude from soundings; **no soundings in loop → == naive** (0 changes).
  - *Bracket* + *originals-exact* + *determinism*.
- (project rule: a stage doesn't exist without a gate image AND invariant tests)

## Public sources

- docs/GEOMORPHOLOGY_METHODS.md §14.2, §3.
- **Wood, J. (1996).** The Geomorphological Characterisation of Digital Elevation Models. PhD
  thesis, Univ. of Leicester. (verified—peak/pit/pass/channel/ridge/planar by local quadric; open access)
- **USGS Topographic Map Symbols**—closed contour rule / depression hachures. (verified)
- **Peckham (2011)**—signed curvature (§3). (verified)
- **TPI — Weiss (2001)** ESRI UC poster; **Guisan, Weiss & Weiss (1999)** *Plant Ecology* 143:107–122,
  DOI:10.1023/A:1009841519580—Topographic Position Index (height−mean surroundings; +bank/−pit; our classif. = TPI). (verified-search)
- **Lecours, Dolan, Micallef & Lucieer (2016)** "A review of marine geomorphometry", *HESS* 20:3207–3244,
  DOI:10.5194/hess-20-3207-2016—TPI/LTP for seafloor. (verified-search)
- **Calder & Mayer (2003)** *G3* 4(6):1048, DOI:10.1029/2002GC000486 (CUBE, shoal-bias); **IHO S-44**—bank amplitude from shallowest sounding (safety), not average. (verified-search)

## Clean-room notes

- Extremum detection is public (Wood 1996 + closed contour rule). Narrow triangles at bank base treated by 041 (flat/swap).
- Amplitude measured, not invented; no data → naive / low confidence.
- TIN-only; bracket; originals-exact; determinism; per-commit limits.

## Link with 041 (author's idea, 2026-06-21)—"flat bridge = signature of bank/pit"

Geometric signal to HUNT for (complements A/B above, works even without explicit loop): **free edge/triangle between points at ONE isobath level—flat (equal z), and if isobath passed through it, it can't be flat**→this is triangulation artifact at site of bump/pit, not real plateau. I.e., flat bridge ([041](041_flat_triangle_correction.md)) enclosing sounding at different level ([this task](042_closed_contour_extremum_banks_pits.md)) = **bank/pit with gentle summit**.
- If isobath even partially encircles sounding → closed form → dome with gentle summit (or pit symmetrically) → don't stretch flat bridge, lift/depress to measured amplitude (C/D above).
- Implementation order (when we get there): first 041 removes false flat bridges (edge-swap, where legal), then 042 lifts/depresses by soundings inside loop. Measure of flat remainders—spikes/flat faces—counted by self-test 057.

> **Gate (author, 2026-06-21):** do banks/pits ONLY after surface smoothness question closed. Status 2026-06-21: smoothness researched—naive P1 not beaten by any upscale (055/058, TIMELOG), so this task NOT in work yet; setup-link done, implementation—by author's word.

## C/D evolution: region-lift = bank PROBABILITY + linking SENSIBLE vertices (author's idea, 2026-06-22)

Per-triangle dome (`bankDomeAt`) yields scattered bumps (gate B/JOURNEY 22, 26)—not a CONNECTED bank. Author: "detect bank PROBABILITY by literary sign, then connect to it all SENSIBLE isobath vertices; sensibleness—pick/work out." Literature provides both:

- **Bank probability (fuzzy membership), not boolean flag:** Fisher, Wood & Cheng (2004) "Where is Helvellyn? Fuzziness of multi-scale landscape morphometry", *Trans. Inst. British Geographers* 29(1):106–128 (verified-search). Point assigned fuzzy membership to {peak/pit/pass/ridge/channel/plane} by curvature signs on RANGE of scales (Wood 1996 quadric). "Bank" = high peak membership. For TIN: per-vertex membership from signed curvature (025) on 2–3 window scales.
  - **TESTED on seafloor (JOURNEY 29): SINGLE-scale insufficient**—kc>1.5 gives only 46% points at bank, centroid scattered over channel/meander shoulders. Multi-scale mandatory, OR curvature = sign confirmation (042 B), localization—by flat artifact + visible sounding (B4, truly local).
- **"Sensible" vertex linking—circumradius/medial disk:** Thibault & Gold (2000), Dakowicz & Gold (2003) (see 059 A2). Vertex/sounding "sensibly" belongs to dome if in LARGEST EMPTY CIRCLE of skeleton point (medial axis), touching contour; skeleton radius ∝ its height, slope—from next level circumradius (equal-slope hypothesis). I.e., "sensible" = circumradius, not arbitrary distance threshold.
- **Link:** (1) compute bank probability at vertices; (2) group connected flat faces + vertices inside medial disk around membership local max; (3) lift ENTIRE region with single dome to measured shallow (shoal-bias, C above), not each face. Visibility (059 B4)—filter which soundings/vertices legally link (one monotone band).
- Implementation—separate small steps (membership → grouping → region-dome), each checked on real seafloor with gate. DON'T start without author's word on dome form.

## Plan (2026-06-23, agent 042—bank/pit amplitude by shoal-bias)
First ASSESS src/geomorph/bank_pit.{h,cpp} + test (bank/pit detection, likely exists). OPEN (DECISIONS, end of file): AMPLITUDE of bank lift must go from SHOAL-BIAS (shallowest sounding inside closed contour), NOT from average—else we clip safe shoal (IHO S-44, Calder–Mayer 2003 CUBE). Pit—to deepest sounding inside. No sounding inside loop—don't invent (naive / low confidence). Bring amplitude to shoal-bias. Test: bank lifted to SHALLOWEST sounding inside (not average); without sounding—no-op; originals exact; determinism. Gate bank_render before/after. ALLOWED: bank_pit.{h,cpp}, contour_loop.{h,cpp}, bank_pit_test, contour_loop_test, bank_render, gates/. FORBIDDEN: CMake/JOURNEY/DECISIONS/core, commit. Source: Calder–Mayer 2003 / IHO S-44 (in DECISIONS).


## ✅ Completed (2026-06-23)
Commit 844f227. Bank amplitude → SHOAL-BIAS (shallowest visible sounding, not nearest/average; IHO S-44). Preserves safe shoal. no-op without sounding, originals exact. Gate bank_lift_shoal_bias. Region-lift via loops (C/D)—open.
