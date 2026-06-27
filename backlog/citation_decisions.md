# Citation decision sheet — clean-room stop-points (2026-06-27)

Public-source candidates found for the 7 `needs-citation` stop-point tasks. Each was
adversarially verified (does the source *actually* describe the method, not just an
adjacent one). **Author approves a citation → it is recorded in the cited doc and the
task's stop-flag lifts.** Until approved, the stop-point stands.

Targets: method citations → `GLOSSARY.md` / `docs/GEOMORPHOLOGY_METHODS.md`; design
decisions + chosen parameters → `DECISIONS.md`. This sheet does NOT edit those yet.

Legend: ☐ = awaiting your approve / veto.

---

## 034 — UKC / passability formula  → **VERDICT: solid**

**Method:** `available_depth − vessel_draft − UKC_margin`, with a normative UKC margin.

- ☐ **PIANC Report n°121 (2014), *Harbour Approach Channels — Design Guidelines*,**
  ISBN 978-2-87223-210-9. Defines **gross UKC = depth − draft** and **net UKC** (after
  squat/heel/wave/density), with normative minimum net UKC **0.5 m typical, up to 1.0 m
  rock/hazardous**. This is the formula *and* the margin numbers — the one cite needed.
- Optional historical context: PIANC Bulletin n°51 Supplement (1985), UKC factor taxonomy.
- Note: IHO S-129 (UKCM) is a data-product spec, **not** a design norm — do not cite for margins.

→ record in `GEOMORPHOLOGY_METHODS.md` §11/§12; chosen default margin → `DECISIONS.md`.

---

## 035 — advisory least-cost routing with draft/clearance  → **VERDICT: solid (constituents)**

**Method:** depth/clearance-aware cost-surface shortest path over the TIN (not bare Dijkstra).

- ☐ **He, Mansuy, Verwilligen, Delefortrie & Lataire (2024), "Global path planning for
  inland vessels based on fast marching algorithm", *Ocean Engineering* 312:119172,**
  DOI 10.1016/j.oceaneng.2024.119172. Depth enters the speed/cost field *continuously*
  (deeper = cheaper), draft+UKC set the passability mask — i.e. a real depth-as-cost surface.
- ☐ **Mannarini et al. (2016), "VISIR-I: small vessels — least-time nautical routes…",
  *Geosci. Model Dev.* 9:1597–1625,** DOI 10.5194/gmd-9-1597-2016. Defines **UKC = z − T**
  per graph edge as the passability criterion (Eq. 44). Open-access, most-cited.
- **Honest scope note (for DECISIONS):** none of these run over a *TIN*. The combination
  TIN + depth-as-cost + UKC is **our own documented construct**, citing He et al. for the
  cost-field idea and Mannarini for the UKC criterion. No source claims a TIN nav method.

→ method idea citations → `GEOMORPHOLOGY_METHODS.md`; the "our construct, advisory only"
note + chosen cost function → `DECISIONS.md`.

---

## 054 — wall as breakline (edge-based z-double)  → **VERDICT: solid (for breakline concept)**

**Method:** depth discontinuity represented as a breakline / constrained edge that
interpolation does not smooth across.

- ☐ **Hugentobler (2004), *Terrain Modelling with Triangle Based Free-Form Surfaces*,
  PhD, Univ. Zürich** (open PDF). Verbatim: "Breaklines ('hard breaklines') … across
  these lines the slope changes suddenly (only G0-continuity is reached)." Exact C0/G1 semantics.
- ☐ **Petrie & Kennie (1987), "Terrain Modelling in Surveying and Civil Engineering",
  *Computer-Aided Design* 19(4):171–187,** DOI 10.1016/0010-4485(87)90062-2. Engineering
  DTM with hard/soft breaklines — the right (quay/wall) context.
- Optional infra cite: Tsai (1993), *IJGIS* 7(6):501–524, DOI 10.1080/02693799308901979 (CDT + breaklines as forced edges).
- **Note:** "z-double" (one edge carrying two z) is **not** a standard term; standard
  practice (ESRI) models a vertical face as **two parallel breaklines** (top + bottom z).
  So: cite breakline-discontinuity (above) for the concept; the z-double data structure
  is our own design choice → `DECISIONS.md`. Also still owed: record the choice in DECISIONS.

→ breakline concept → `GLOSSARY.md`; z-double structure choice → `DECISIONS.md`.

---

## 055 — crease detection + C1 patch stitching  → **VERDICT: solid (both)**

**(A) crease detection by dihedral angle:**
- ☐ **Botsch & Kobbelt (2004), "A remeshing approach to multiresolution modeling",
  *Proc. SGP 2004*, 185–192,** DOI 10.1145/1057432.1057457. Canonical dihedral-angle
  feature-edge detection (the PMP library cites this exact paper for it).
- ☐ Secondary textbook: **Botsch, Kobbelt, Pauly, Alliez, Lévy (2010), *Polygon Mesh
  Processing*,** ISBN 9781568814261.

**(B) C1 stitching of Coons/Bézier patches across a shared boundary:**
- ☐ **Farin (2002), *Curves and Surfaces for CAGD*, 5th ed.,** ISBN 9781558607378,
  Ch. 20 (geometric continuity) + Ch. 22 (Coons patches, §22.4/§22.6 compatibility).
- ☐ Rigorous primary: **Du & Schmitt (1990), "On the G1 continuity of piecewise Bézier
  surfaces", *Computer-Aided Design* 22(9):556–573,** DOI 10.1016/0010-4485(90)90041-A.
- **Do not** cite Coons 1967 (MAC-TR-41) for stitching — it introduces the patch, not C1 joining.

→ both → `GEOMORPHOLOGY_METHODS.md` §14 + the dihedral threshold value → `DECISIONS.md`.

---

## 092 — contour correspondence + slope lines  → **VERDICT: solid (i, ii, iii)**

**(i) contour-to-contour correspondence:**
- ☐ nearest-point variant: **Christiansen & Sederberg (1978), "Conversion of complex
  contour line definitions into polygonal element mosaics", *SIGGRAPH '78*,** DOI 10.1145/800248.807388.
- ☐ optimal/min-cost: **Fuchs, Kedem & Uselton (1977), "Optimal surface reconstruction
  from planar contours", *CACM* 20(10):693–702,** DOI 10.1145/359842.359846.
- Founding prior: Keppel (1975), *IBM J. Res. Dev.* 19(1):2–11.

**(ii) slope lines / steepest path between contours:**
- ☐ **Ardiansyah & Yokoyama (2002), "DEM generation method from contour lines based on
  the steepest slope segment chain…", *ISPRS J.* 57(1):86–101,** DOI 10.1016/S0924-2716(02)00117-X.
- ☐ Voronoi/medial-axis angle: **Dakowicz & Gold (2003), "Extracting meaningful slopes
  from terrain contours", *IJCGA* 13(4):339–357,** DOI 10.1142/S0218195903001220. (ties to 083 skeleton)

**(iii) mutual-nearest = stable matching:**
- ☐ **Gale & Shapley (1962), "College admissions and the stability of marriage",
  *Amer. Math. Monthly* 69(1):9–15,** DOI 10.2307/2312726.

→ all → `GEOMORPHOLOGY_METHODS.md`; chosen correspondence rule → `DECISIONS.md`.

---

## 032 — real-obstacle vs generalization-artefact discriminator  → **VERDICT: no method source (expected)**

**The discriminator itself has NO public source** — confirmed. It stays a documented
project **frontier heuristic** (open thresholds, not claimed solved). What we *can* cite
is the background that justifies *why* the artefact exists:

- ☐ **IHO S-4** (Regulations for INT Charts & Chart Specifications), §B-411 — isobath
  generalization rule (shoal-biased: a contour may move only toward shallower).
- ☐ **IHO S-57 Ed 3.1** (DEPARE / DRVAL1 / DRVAL2 encoding) and **S-101 Ed 2.0** (d1/d2).
- ☐ **Guilbert (2016), "Feature-Driven Generalization of Isobaths…", *Transactions in GIS*
  20(1):126–143,** DOI 10.1111/tgis.12147 — the safety-constraint generalization, peer-reviewed.
- ☐ **Skopeliti, Tsoulos & Pe'eri (2021), "Depth Contours and Coastline Generalization
  for Harbour and Approach Nautical Charts", *ISPRS IJGI* 10(4):197,** DOI 10.3390/ijgi10040197
  — harbour charts, walls/quays beside generalized isobaths (most on-point).
- ☐ CATZOC uncertainty: IHO S-67 (Mariners' Guide to Accuracy) + S-68 (CATZOC allocation).
- (Guilbert & Lin 2007, *Marine Geodesy* 30(1–2):169–195 — vol/pages verified, **DOI not
  found**; cite without DOI or omit.)

→ background → `GEOMORPHOLOGY_METHODS.md`; the heuristic-stays-frontier statement → `DECISIONS.md`.

---

## 036 — AIS green/amber/red thresholds  → **VERDICT: author DECISION, not a citation**

The threshold logic is a **product design decision** (advisory figure), not a published
method — it needs your call in `DECISIONS.md`, not an external method cite. Supporting
language (weak-to-moderate, optional):

- ☐ **Zhang, Kujala & Hirdaris (2022), "A machine learning method for the evaluation of
  ship grounding risk…", *Reliab. Eng. Syst. Saf.* 226:108697,** DOI 10.1016/j.ress.2022.108697
  — AIS draft vs available depth → grounding-risk (structure matches; no thresholds given).
- ☐ **Sederlin & Flötteröd (2024), "Estimation of near-coastal bathymetry using AIS ship
  movements", *WMU J. Maritime Affairs* 23:437–455,** DOI 10.1007/s13437-024-00338-5
  — track+draft → lower-bound depth.
- **AIS data licence:** Marine Cadastre / NOAA OCM dataset confirmed. **CC0 is verbatim
  only in the NOAA OCM GitHub repo README**; InPort metadata says "For coastal and ocean
  planning". → cite the GitHub README for the CC0 claim, note the InPort wording differs.

→ thresholds → `DECISIONS.md` (your decision); supporting papers → `GEOMORPHOLOGY_METHODS.md` §11.

---

### Summary

| Task | Status | Action on approve |
|---|---|---|
| 034 | solid | cite PIANC 121; pick margin in DECISIONS |
| 035 | solid (constituents) | cite He 2024 + Mannarini 2016; note "own TIN construct" |
| 054 | solid (concept) | cite Hugentobler/Petrie; z-double = own choice in DECISIONS |
| 055 | solid (A+B) | cite Botsch&Kobbelt + Farin/Du&Schmitt |
| 092 | solid (i/ii/iii) | cite Christiansen&Sederberg / Fuchs / Ardiansyah / Gale-Shapley |
| 032 | no discriminator source | stays frontier heuristic; cite S-4/S-57/Guilbert/Skopeliti as background |
| 036 | author decision | thresholds in DECISIONS; optional support cites |

**5 of 7 stop-points can lift** with the cites above (034, 035, 054, 055, 092). **032**
and **036** are honestly *not* method-citable — 032 stays a documented heuristic, 036 is
your design decision — but both now have the supporting background to justify them cleanly.
