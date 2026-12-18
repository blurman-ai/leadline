# 119 — Navigation channels (non-DRGARE): detect ship-passage corridors that the chart does NOT mark as dredged

> **Parked 2026-12-18: corridor detection belongs to the landform track (#217–#226); revisit for Stage 5 routing.**

- Stage: 4 (geomorph / feature) → feeds Stage 5 (routing)
- Module: GEOMORPH (detection) / INGEST (S-57 objects)
- Complexity: hard (research + scoping first; author steers the method)
- Status: new (opened 2026-07-07)
- Relates: 118 (bed-lines — lays the leveled bed once a corridor is KNOWN; Case A assumes boundaries
  given), 083/108/113/028 (NATURAL thalweg/drainage channels — a different signature), 071/070
  (proper S-57 read incl. DRGARE/FAIRWY), 034/035/037 (routing — the consumer)
- Do NOT couple to 092 (092 = case-1 slope correspondence; this is a feature-detection concern)

## The steer (author, verbatim intent — 2026-07-06/07)

By "channel" the author means **not only a valley between two banks**, but also *"an area between the
SAME isobaths, or even between cross-sections — an underwater channel for ship passage"* (access to
ports, fairways). Such a corridor **may be marked `dredged area` but not necessarily**.

## The refined task (author, 2026-07-07 — BINDING)

The isobaths on the two sides are **not necessarily exactly equal** — the channel can be **inclined
(sloped along its length)**; in OUR synthetic chart it is exactly this inclined kind. So the detector
must not hard-require equal-level walls; it wants an elongated corridor of near-parallel sides whose
level may drift gradually along the axis.

Deliverable, three parts:
1. **Find the channel bed as a LINE** (русло / centerline).
2. **Remove TIN edges that cross the bed transversely** where possible — flip the diagonal to run
   ALONG the channel instead of across it. This is the **#084 data-dependent-triangulation (ABN
   gradient swap)** machinery, applied along the traced bed.
3. **Remove sharp rises of the bottom along the bed** — the transverse edges act as false dams that
   lift the bed at each crossing, giving a bumpy thalweg instead of a smooth descending channel.
   Carve them out (#029 drainage enforcement) so the bed descends monotonically. Honour the **#117
   wrinkle canon: a real seabed has NO wrinkles / no false rises** — the along-bed free-edge dihedral
   is both the eye and the target.

So #119 = detect the non-DRGARE navigation corridor + trace its bed line + straighten the TIN along
it (flip transverse edges, carve false rises). The machinery is #084 (flip) + #029 (carve) + #083
skeleton (medial axis of the corridor) — reuse, do not duplicate; 118 lays the leveled/monotone bed
once the corridor+line are known.

Binding scope split the author drew:
- **DRGARE (dredged area) = GIVEN, no geomorphology, NOT our client.** When the chart already tags a
  dredged/maintained area, it is read straight from S-57 (DRVAL1/2 = maintained depth) and handled
  separately — 118 Case A / DEPARE-reconstruction already cover the *given-boundary* case.
- **Our client = navigation channels that are NOT marked DRGARE** — the ship-passage corridor must be
  INFERRED from bathymetry because the chart does not declare it as a dredged area.

## What a navigation channel is (terminology, public sources — clean-room)

- **Navigation channel / approach channel** (engineering term): a maintained corridor of adequate
  depth+width for ship passage to/from a port. Design authority: **PIANC Report 121 "Harbour
  Approach Channels – Design Guidelines" (2014)** (supersedes PIANC-IAPH 1997 "Approach Channels – A
  Guide for Design").
- **Fairway** (IHO S-32 Hydrographic Dictionary): *"that part of a river, harbour etc., where the
  main navigable channel for vessels of larger size lies; the usual course followed by vessels
  entering or leaving harbours; sometimes called a 'ship channel'."*
- **Controlling depth** (S-32): *"the least depth in the approach or channel to an area, such as a
  port, governing the maximum draft of vessels."*
- **S-57 / ENC object classes** (what leadline ingests): **FAIRWY** (Fairway, area) = the navigable
  corridor; **DRGARE** (Dredged area, area) = *"an area of the bottom of a body of water which has
  been deepened by dredging"* (S-32 def), attr DRVAL1/DRVAL2; **CANALS** (Canal) = *"an artificial
  waterway for navigation."* Related: NAVLNE, RECTRC.

## Detection signature (the new, non-DRGARE part — what makes it OURS)

A dredged/navigation channel is **not a natural valley**: it is an artificial corridor with
**near-parallel sides**, cut through the natural seabed for ship passage. Along its length it may be
flat (maintained depth) OR **gently inclined** (our synthetic case) — the two sides need not be the
EXACT same isobath, but the corridor is elongated and its sides run roughly parallel:
- natural channel: contours of DIFFERENT levels nested, thalweg = medial axis of the nesting (083).
- navigation channel: an **elongated corridor bounded by two near-parallel isobaths** (equal, or the
  same pair drifting gradually as the channel descends), narrower than it is long. When FAIRWY/DRGARE
  is present it is given; when absent, this parallel-sided corridor is the thing to detect — then
  trace its bed line and straighten the TIN along it (see refined task above).

## Open questions (method — author's call, do NOT pick alone)

1. Is the target only the *untagged* corridor (no FAIRWY, no DRGARE), or also FAIRWY-without-DRGARE?
2. Detection primitive: equal-level parallel-isobath corridor (two same-level lines facing each other
   across a flat) vs a width/elongation test vs reading FAIRWY where present. Which, and the invariant
   test (промер) that proves it.
3. Boundary with 118: 119 DETECTS the corridor (+ its axis/sides); 118 lays the leveled bed once the
   corridor is known. Confirm this split.
4. What does routing (034/035/037) need from it — a polygon, a centerline + width, a depth?

## Sources

- IHO S-57 Appendix A, Object Catalogue (DRGARE, FAIRWY, CANALS): iho.int S-57 Ed 3.1.
- IHO S-32 Hydrographic Dictionary (fairway, channel, controlling depth): hd.iho.int.
- PIANC Report 121 (2014), Harbour Approach Channels – Design Guidelines: pianc.org.
- IHO ENCWG "Portrayal of Dredged Area depths in ECDIS" (2019) — DRVAL1/2 semantics.
- Digest to `docs/refs/` + a GLOSSARY entry ("navigation channel / fairway / dredged area") at
  implementation (per algo-wiki judgment-layer).

## Do NOT

Do not re-detect DRGARE-marked areas geomorphologically (they are given — read them). Do not duplicate
the natural-thalweg machinery (083/108/118 Case B) — this is a distinct, equal-isobath, flat-bed
corridor. Do not pick the detection method alone — scope first, author steers.
