# docs/refs — local knowledge base index

Compiled/last reorganized 2026-07-10 (backlog task #121, "local knowledge base: consolidate ALL
external findings into docs/refs"). Every externally-sourced method/claim the project relies on
should have a LOCAL digest here, so a future session never needs to re-search the web for
already-settled knowledge. **REFERENCE ONLY — not ground truth**; each digest carries its own
per-entry confidence flag ([verified from document] / [search-snippet only] / [from project docs
only — verify before external citation]) — check the flag before citing externally (in an article,
a DECISIONS.md entry, or GLOSSARY.md).

The master technical reference that most digests condense is `docs/GEOMORPHOLOGY_METHODS.md`
(the "dossier") — it already carries full per-method formulas, algorithms, clean-room notes and its
own verification tags ("(verified)" / "(uncertain)" / rejected stop-flags from a prior deep-research
pass). These `docs/refs/*_DIGEST.md` files exist ALONGSIDE it as citation-only, topic-clustered,
portable summaries (no formulas/algorithm detail) matching the original two digests' compact style.

## Index of digests

| Digest | Topic |
|---|---|
| `THALWEG_CHANNEL_ALGO_DIGEST.md` | Thalweg/channel-line tracing and expected axes: contour skeletons (Thibault-Gold/Dakowicz/Moretti), CAT/BPSplit water-polygon centrelines, bay/embayment detection, plus D8-LTD/GeoNet/Thommeret/LANDMARK/LowPath dense-DEM family — compiled 2026-12-23 |
| `SYNTHETIC_FIXTURE_DESIGN_DIGEST.md` | v2 verification-fixture design: dredged-channel flat bed (PIANC/USACE/S-57), Dean equilibrium beach profile, thalweg-slope-vs-cross-slope contrast |
| `CDT_PREDICATES_DIGEST.md` | Exact geometric predicates (Shewchuk), Delaunay/CDT construction (Bowyer-Watson, Anglada, Sloan), walk-based point location, off-center Steiner refinement (Ungor), snap-rounding (Hobby, Halperin-Packer), isobath contouring/degeneracy (marching-squares lineage, Simulation of Simplicity) |
| `CONTOUR_SKELETON_MEDIAL_AXIS_DIGEST.md` | Chordal Axis Transform (Prasad 1997) + Voronoi medial axis (Thibault-Gold 2000, Dakowicz-Gold) as the thalweg/ridge PRIOR from contour shape alone (tasks 083/120) |
| `CORRESPONDENCE_SLOPE_LINES_DIGEST.md` | Contour-to-contour correspondence (Christiansen-Sederberg, Fuchs-Kedem-Uselton, Gale-Shapley stable matching) and slope-line/steepest-path reconstruction (Hormann-Spinello-Schroder, Ardiansyah-Yokoyama) — tasks 090/091/092 |
| `TERRAIN_MORPHOMETRY_FLOW_DIGEST.md` | Slope/aspect/curvature on TIN, D8/D-infinity flow, flow accumulation, drainage enforcement/carving (Hutchinson/ANUDEM, Priority-Flood), morphometric point classification (Wood 1996, TPI), surface networks + Morse-Smale/persistence (tasks #108/#113) |
| `TIN_INTERPOLATION_SMOOTHNESS_DIGEST.md` | P1/natural-neighbor/Coons/Clough-Tocher/Powell-Sabin interpolation, C0-vs-C1 smoothness measurement, crease/breakline detection, data-dependent triangulation (Dyn-Levin-Rippa ABN) |
| `CHART_STANDARDS_GENERALIZATION_DIGEST.md` | IHO S-57/S-58/S-4/S-44/S-67/S-68/S-101/S-129 chart-format semantics; Douglas-Peucker/Chaikin simplification and generalization; rule-of-V's contour-bend typing; §E sounding selection (shoal bias, fishnet, ladder) + §E.1 the S-4 safety constraint and its automated triangle/edge tests |
| `SCALE_BANDS_CROSS_SCALE_TRANSFER_DIGEST.md` | ENC usage bands and the ladder rule (S-67/S-4, NOAA ENC Design Handbook Table 3 per-band contour intervals, 16:1 nesting); one-sided contour displacement; MRDB cross-LoD matching; exemplar/training-image DEM super-resolution lessons — and the verdict on whether a prior learned on a detailed chart transfers to a coarse one (#127b) |
| `EXEMPLAR_FRACTAL_TRANSFER_DIGEST.md` | Whether exemplar/fractal/self-similarity SHAPE transfer and roughness synthesis buy accuracy or only plausibility: the 2σ²_k doubling theorem; fractal coding (Wohlberg §IV-F), self-exemplar SR (Zontak, SelfExSR), example-based/analogies (Freeman, Yang, SRGAN), terrain synthesis (Argudo's decisive 2–3×-worse-than-bicubic table); and the DERIVATIVE-prior ceiling (Renka-Cline oracle, Stead multiquadric, Goff-Jordan) — corroborates #127's negative from the literature (#127/#127b) |
| `ROUTING_UKC_CONFIDENCE_DIGEST.md` | UKC passability (PIANC 121-2014), advisory TIN routing cost (He 2024, Mannarini 2016), confidence/uncertainty field (Etherington 2020, Amante-Eakins 2016), AIS overlay background |
| `HORMANN_2003_PROFILE_DIGEST.md` | HSS-2003 shortest-distance contour profiles (091 spike source, read from the full local PDF): eq. 2/3/4/5, case taxonomy, discretization; verdict in ALGO_WIKI |
| `CHANNEL_CROSS_PROFILE_DIGEST.md` | Cross-profile channel recognition (#142, author steer 2026-07-18): bankfull rim-pair per cross-section (HydXS/Garber 2024, MDPI IJGI 2019), Steger 1998 point+orientation linking, submarine cross-section practice, V-BET/MRVBF valley-bottom, geomorphons lineage |
| `CLASSIFIER_FUSION_SOFT_LABELS_DIGEST.md` | Combining independent classifiers + per-face soft labels (#143, author steer 2026-07-18): Kittler 1998 sum-vs-product rules (our veto = the product pathology), score normalization (Tulyakov review), fuzzy landform membership (Fisher-Wood-Cheng 2004, Burrough 2000, MacMillan 2000), Dempster-Shafer considered-not-adopted |
| `LOCAL_RELAXATION_BIHARMONIC_DIGEST.md` | In-loop local 4th-order TIN relaxation (#214, BRIEF §1.1): mixed-FEM biharmonic (Jacobson 2010, Botsch-Kobbelt 2004), tension splines (Smith-Wessel 1990), natural BCs (Stein 2018), Delaunay/mean-value weights (Bobenko-Springborn 2007, Sharp 2019, Floater 2003), overlapping Schwarz (Toselli-Widlund 2005, Zhang 1996, Brenner 1996), box-constrained QP (Cryer 1971, Moré-Toraldo 1991, Hintermüller-Ito-Kunisch 2002, Jacobson 2011 BBW), and discrete maximum principle / AMLE (Ciarlet-Raviart 1973, Oberman 2005) |
| `LANDFORM_REGION_SEGMENTATION_DIGEST.md` | Continuous chart-only landform regions on P1 TIN (#219): operational definition/metrics, geomorphons + TPI/BPI/curvature, Morse–Smale/persistence/watershed/region growing, random walker/label propagation/screened Poisson, graph cuts/phase-field/convex multilabel, structure-tensor CED/flow accumulation/thalweg, directed multi-species permeability `K_{r->s}`, hydrographic vocabulary, "bad looks good" artifacts, 5-family trade-off shortlist |
| `CHANNEL_SHAPE_BEND_DIGEST.md` | Shape of a channel section and the place of the deepest part in a bend (#265): Merwade & Maidment 2004, Deutsch & Wang 1996, Maynord 1996, Odgaard 1982; what a chart alone can give for rivers, tidal and dredged channels |
| `SOUNDING_ROLES_CHANNEL_DIGEST.md` | Where chart soundings sit in a channel and on a slope (1936 SP 205, Russom & Halliwell 1978, Zoraster 1990/1992, NOAA Chart Manual §4.3, S-4 B-410, CHS 2021, Dyer 2023). Corrects the Zoraster & Bayer volume cited in the standards digest |

## Coverage table (cited-source-cluster -> digest, or reason not digested)

| Source cluster (as swept from GLOSSARY/DECISIONS/THIRD_PARTY/ALGO_WIKI/JOURNEY/backlog) | Digest file | Notes |
|---|---|---|
| Thalweg/channel-line raster papers plus vector centreline/embayment sources | `THALWEG_CHANNEL_ALGO_DIGEST.md` | re-created and expanded 2026-12-23 for expected thalwegs |
| Verification-fixture design (PIANC/USACE/Dean/Bruun/Cohen) | `SYNTHETIC_FIXTURE_DESIGN_DIGEST.md` | pre-existing, not touched by #121 |
| Exact predicates, CDT/Delaunay construction, point location, Steiner/off-center refinement, snap-rounding, contouring degeneracy (SoS) | `CDT_PREDICATES_DIGEST.md` | new (#121) |
| Chordal Axis Transform + Voronoi medial axis from contours | `CONTOUR_SKELETON_MEDIAL_AXIS_DIGEST.md` | new (#121); resolved a real gap — "Prasad 1997" had no full citation anywhere in the project's own docs before this pass |
| Contour correspondence + slope-line reconstruction | `CORRESPONDENCE_SLOPE_LINES_DIGEST.md` | new (#121) |
| Slope/aspect/curvature, D8/D-infinity, flow accumulation, drainage enforcement/carving, morphometric classification, surface networks, Morse-Smale/persistence | `TERRAIN_MORPHOMETRY_FLOW_DIGEST.md` | new (#121); largest cluster |
| TIN interpolation methods (P1/NN/Coons/CT/Powell-Sabin), smoothness measurement, crease/breakline detection, DDT | `TIN_INTERPOLATION_SMOOTHNESS_DIGEST.md` | new (#121) |
| IHO S-series chart standards; Douglas-Peucker/Chaikin/generalization | `CHART_STANDARDS_GENERALIZATION_DIGEST.md` | new (#121) |
| UKC/PIANC, advisory routing cost, confidence field, AIS background | `ROUTING_UKC_CONFIDENCE_DIGEST.md` | new (#121) |
| Agent geometry validation / CAD-loop references (#100/#103) | *(this file, section below)* | already lives directly in this README — not split into a separate digest, kept as-is |
| Dataset licensing (EMODnet/GEBCO/NOAA BlueTopo/Marine Cadastre AIS/DMA/BarentsWatch) | **not digested: already covered in `docs/DATA_SOURCES.md`** and `docs/GEOMORPHOLOGY_METHODS.md` §11 | licensing/access detail, not an external METHOD — out of #121's method-digest scope |
| `docs/GEOMORPHOLOGY_METHODS.md` itself (the "dossier") | **not digested: it IS the master technical reference** these digests condense; read it directly for formulas/algorithms/full clean-room notes, not just citations | — |
| `backlog/citation_decisions.md` (7 clean-room stop-point citations, 2026-06-27) | folded into `CORRESPONDENCE_SLOPE_LINES_DIGEST.md` + `ROUTING_UKC_CONFIDENCE_DIGEST.md` + `TIN_INTERPOLATION_SMOOTHNESS_DIGEST.md` | source sheet itself left in place, not deleted |
| "Bai-Latecki-Lee 2007" (named in the #121 task brief as an expected skeleton-cluster member) | **not digested: not actually cited anywhere in the project** (grepped GLOSSARY/DECISIONS/ALGO_WIKI/backlog/JOURNEY — zero hits) | recorded so nobody assumes it was missed; it was never adopted |

## Storage policy (important for portfolio repo)

- **Commit to git only PDFs with permissive license (CC-BY)** — its terms directly permit
  redistribution with attribution. Such files live here, in `docs/refs/`.
- **Free-to-read but NOT CC-BY** (author self-archives, institutional repositories):
  can read, cannot redistribute to repo. Downloaded to **`data/refs/` (gitignored)** —
  available locally for reading, not in repo history. Here only quote + URL provided.
- If domain blocked/link broken — all identified by DOI.

## Sources

| File / where | Work | Topic | License | URL |
|---|---|---|---|---|
| `docs/refs/Thommeret-Bailly-Puech-2010_Extraction-thalweg-networks-DTM.pdf` **(local CC-BY copy)** | Thommeret N., Bailly J.-S., Puech C. (2010). Extraction of thalweg networks from DTMs: application to badlands. *HESS* 14, 1527–1536. DOI:10.5194/hess-14-1527-2010 | Thalweg extraction from DTM: combination of morpho-indices (plan curvature / convergence index) with flow algorithm; thalweg only where DTM gives significant concavity | **CC-BY** (Copernicus) ✓ | https://hess.copernicus.org/articles/14/1527/2010/hess-14-1527-2010.pdf |
| `docs/refs/Moretti-Orlandini-2023_LANDMARK-thalweg-ridge.pdf` **(local, explicit CC-BY)** | Moretti G., Orlandini S. (2023). Thalweg and Ridge Network Extraction From Unaltered Topographic Data as a Basis for Terrain Partitioning. *JGR: Earth Surface* 128, e2022JF006943. DOI:10.1029/2022JF006943 | **LANDMARK** algorithm: thalwegs/ridges directly from unaltered data, ridge/saddle points, "average rejunction length" | **CC-BY** — verified in the publisher PDF text on 2026-12-23; corrects the older note below | https://idrologia.unimore.it/orlandini/web-archive/papers/JGR-Earth-Surface-2023.pdf |
| `data/refs/Passalacqua-etal-2010_GeoNet…_JGR.pdf` *(gitignored)* | Passalacqua P., Do Trung T., Foufoula-Georgiou E., Sapiro G., Dietrich W.E. (2010). A geometric framework for channel network extraction from lidar: Nonlinear diffusion and geodesic paths. *JGR: Earth Surface* 115, F01002. DOI:10.1029/2009JF001254 | Channels as "least effort" geodesics by accumulation+contour curvature (GeoNet foundation) | free-to-read (UMN repository); not CC-BY | https://conservancy.umn.edu/server/api/core/bitstreams/25a78eac-fa6a-4c6c-8518-f08615f72bea/content |
| `data/refs/Orlandini-etal-2003_D8-LTD…_WRR.pdf` *(gitignored)* | Orlandini S., Moretti G., Franchini M., Aldighieri B., Testa B. (2003). Path-based methods for the determination of nondispersive drainage directions in grid-based DEMs. *WRR* 39(6), 1144. DOI:10.1029/2002WR001639 | D8-LTD: non-dispersive drainage directions along slope-lines (thalweg tracing without jagging) | free-to-read (unimore self-archive); not CC-BY | http://idrologia.unimore.it/orlandini/web-archive/papers/2002WR001639.pdf |
| `data/refs/Orlandini-Moretti-2009_surface-flow-paths-D8LTD_WRR.pdf` *(gitignored)* | Orlandini S., Moretti G. (2009). Determination of surface flow paths from gridded elevation data. *WRR* 45, W03417. DOI:10.1029/2008WR007099 | Application of D8-LTD to surface flow paths | free-to-read (unimore self-archive); not CC-BY | https://idrologia.unimore.it/orlandini/web-archive/gidded%20data%20analysis/2008WR007099.pdf |


### 2026-12-23 batch — expected thalweg / water-polygon centreline / embayment sources

Digested in `THALWEG_CHANNEL_ALGO_DIGEST.md`. Explicit CC-BY PDFs may be kept in `docs/refs/`; the
others are local reading copies in `data/refs/` and are not committed.

| File / where | Work | License / access route | URL |
|---|---|---|---|
| `docs/refs/Lewandowicz-Flisek-2020_centerline-elongated-polygon.pdf` | Lewandowicz & Flisek (2020), centerline of an elongated polygon / watercourse, *ISPRS IJGI* 9(5):304 | CC-BY 4.0 | https://www.mdpi.com/2220-9964/9/5/304 |
| `docs/refs/Lewandowicz-Flisek-2020_BPSplit-lake-skeletons.pdf` | Lewandowicz & Flisek (2020), Base Point Split skeletons of complex lake polygons, *ISPRS IJGI* 9(11):680 | CC-BY 4.0 | https://www.mdpi.com/2220-9964/9/11/680 |
| `docs/refs/Wellbrock-etal-2023_ICEDAP-coastal-embayments.pdf` | Wellbrock et al. (2023), ICEDAP coastal-embayment delineation, *Remote Sensing* 15(16):4034 | CC-BY 4.0 | https://www.mdpi.com/2072-4292/15/16/4034 |
| `docs/refs/Schwenk-etal-2020_RivGraph-JOSS.pdf` | Schwenk & Hariharan (2021), RivGraph, *JOSS* 6(59):2952 | CC-BY 4.0 | https://joss.theoj.org/papers/10.21105/joss.02952 |
| `docs/refs/Thommeret-Bailly-Puech-2010_Extraction-thalweg-networks-DTM.pdf` | Thommeret et al. (2010), thalweg networks from DTMs, *HESS* 14 | CC-BY 3.0 | https://hess.copernicus.org/articles/14/1527/2010/hess-14-1527-2010.pdf |
| `docs/refs/Moretti-Orlandini-2023_LANDMARK-thalweg-ridge.pdf` | Moretti & Orlandini (2023), LANDMARK thalweg/ridge extraction | CC-BY, verified in PDF | https://doi.org/10.1029/2022JF006943 |
| `data/refs/Dakowicz-Gold-2002_Visualizing-Terrain-Models-Contours.pdf` *(gitignored)* | Dakowicz & Gold (2002), contour crust/skeleton, flat-triangle removal and ridge/valley lines | free-to-read; no explicit CC licence found | https://www.isprs.org/proceedings/XXXIV/5-W3/download/maciej.pdf |
| `data/refs/McAllister-Snoeyink_medial-axis-hydrology-networks.pdf` *(gitignored)* | McAllister & Snoeyink (1997/2000), medial-axis river/lake centrelines and opposite banks | free-to-read conference copy; no explicit CC licence found | https://cartogis.org/docs/proceedings/archive/auto-carto-13/pdf/medial-axis-generalization-of-hydrology-networks.pdf |
| `data/refs/Wu-Yin-Li-2019_skeleton-dense-junctions-strokes.pdf` *(gitignored)* | Wu, Yin & Li (2019), dense-junction skeleton strokes | SCITEPRESS copyright; free-to-read PDF | https://www.scitepress.org/PublishedPapers/2019/77126/77126.pdf |
| `data/refs/Prasad-2005_rectification-chordal-axis-transform.pdf` *(gitignored)* | Prasad (2005), CAT rectification / weak-chord suppression | Los Alamos public report; no CC licence found | https://www.osti.gov/servlets/purl/977914 |
| `data/refs/Moretti-Orlandini-2008_Drainage-Basins-Skeleton.pdf` *(gitignored)* | Moretti & Orlandini (2008), drainage basins from contour skeletons | AGU copyright / bronze OA; not CC-BY | https://doi.org/10.1029/2007WR006309 |
| `data/refs/Orlandini-etal-2003_D8-LTD.pdf` *(gitignored)* | Orlandini et al. (2003), D8-LTD | AGU copyright / bronze OA; not CC-BY | https://doi.org/10.1029/2002WR001639 |
| `data/refs/Orlandini-Moretti-2009_surface-flow-paths-D8LTD.pdf` *(gitignored)* | Orlandini & Moretti (2009), surface flow paths with D8-LTD | AGU copyright / bronze OA; not CC-BY | https://doi.org/10.1029/2008WR007099 |
| `data/refs/Passalacqua-etal-2010_GeoNet-channel-network.pdf` *(gitignored)* | Passalacqua et al. (2010), nonlinear diffusion + geodesic channel extraction | free-to-read manuscript; not CC-BY | https://conservancy.umn.edu/server/api/core/bitstreams/25a78eac-fa6a-4c6c-8518-f08615f72bea/content |
| `data/refs/Hiatt-etal-2020_estuary-channel-networks.pdf` *(gitignored)* | Hiatt et al. (2020), LowPath multichannel estuary/braided networks | EarthArXiv preprint; no explicit licence found in local text | https://doi.org/10.1029/2019JF005206 |
| — (abstract only) | Zhang et al. (2022), areal hydrographic-element skeletons with spatial/hierarchical relationships | paywalled; full text not obtained | https://doi.org/10.1080/10106049.2022.2108910 |
| — (abstract only) | Wang & Qian (2026), complex-boundary hydrological skeletons | publisher page says open access, but PDF endpoint returned HTTP 403 here | https://doi.org/10.1080/10106049.2026.2769678 |
| — (abstract + CC-BY supplementary code) | Swirad & Rees (2015), rocky-coastline headland/embayment-edge extraction | supplementary GNU Octave code is CC-BY 4.0 on T&F Figshare; paper body paywalled | https://tandf.figshare.com/articles/dataset/Geomorphometric_analysis_of_a_rocky_coastline_an_example_from_Hornsund_Svalbard/1466898 |

### #142/#143 batch — cross-profile channel + classifier-fusion sources (fetched 2026-07-19)

Digested in `CHANNEL_CROSS_PROFILE_DIGEST.md` and `CLASSIFIER_FUSION_SOFT_LABELS_DIGEST.md`; the
key claims marked [verified from document] there were checked against these PDFs verbatim.

| File / where | Work | License / access route |
|---|---|---|
| `docs/refs/DeRosa-Fredduzzi-Cencetti-2019_bankfull-detection-DEM_IJGI.pdf` **(local CC-BY copy)** | De Rosa P., Fredduzzi A., Cencetti C. (2019). A GIS-Based Tool for Automatic Bankfull Detection from Airborne High Resolution DEM. *ISPRS IJGI* 8(11):480. DOI:10.3390/ijgi8110480 | **CC-BY 4.0** (stated in the PDF) ✓; fetched via `mdpi-res.com` mirror with browser UA |
| `data/refs/Kittler-etal-1998_on-combining-classifiers_TPAMI.pdf` *(gitignored)* | Kittler J., Hatef M., Duin R.P.W., Matas J. (1998). On Combining Classifiers. *IEEE TPAMI* 20(3):226-239. DOI:10.1109/34.667881 | IEEE copyright; course-reading copy (sabanciuniv.edu) |
| `data/refs/Steger-1998_unbiased-curvilinear-detector_TPAMI.pdf` *(gitignored)* | Steger C. (1998). An Unbiased Detector of Curvilinear Structures. *IEEE TPAMI* 20(2):113-125. DOI:10.1109/34.659930 | IEEE copyright; mirror copy (howardzzh.com) |
| `data/refs/Tulyakov-etal_classifier-combination-review.pdf` *(gitignored)* | Tulyakov S., Jaeger S., Govindaraju V., Doermann D. Review of Classifier Combination Methods (in *Machine Learning in Document Analysis and Recognition*, Springer). | author self-archive (buffalo.edu) |
| `data/refs/Stepinski-Jasiewicz-2011_geomorphons_geomorphometry.pdf` *(gitignored)* | Stepinski T., Jasiewicz J. (2011). Geomorphons — a new approach to classification of landforms. *Proc. Geomorphometry 2011*. (Local copy = the proceedings version; the journal version is Jasiewicz-Stepinski 2013, *Geomorphology* 182:147-156, DOI:10.1016/j.geomorph.2012.11.005) | freely hosted by geomorphometry.org |
| — (DOI only; Wiley `pdfdirect` returns an HTML block page) | Garber J. et al. (2024). AI and Objective-Function Methods Can Identify Bankfull River Channel Extents (HydXS). *WRR* 60. DOI:10.1029/2023WR035269 | paywalled |
| — (DOI only) | Fisher P., Wood J., Cheng T. (2004). Where is Helvellyn? Fuzziness of multi-scale landscape morphometry. *TIBG* 29(1):106-128. DOI:10.1111/j.0020-2754.2004.00117.x | paywalled (Wiley) |
| — (DOI only) | Burrough P.A., van Gaans P.F.M., MacMillan R.A. (2000). High-resolution landform classification using fuzzy k-means. *Fuzzy Sets and Systems* 113(1):37-52. DOI:10.1016/S0165-0114(99)00011-1 | paywalled (Elsevier) |
| — (DOI only) | MacMillan R.A. et al. (2000). A generic procedure for automatically segmenting landforms... *Fuzzy Sets and Systems* 113:81-109. DOI:10.1016/S0165-0114(99)00014-7 | paywalled (Elsevier) |
| — (DOI only) | Gilbert J.T., Macfarlane W.W., Wheaton J.M. (2016). V-BET. *Computers & Geosciences* 97:1-14. DOI:10.1016/j.cageo.2016.07.014 | paywalled (Elsevier) |
| — (DOI only) | Gallant J.C., Dowling T.I. (2003). MRVBF. *WRR* 39(12):1347. DOI:10.1029/2002WR001426 | paywalled (AGU) |
| — (DOI only) | Hiatt M. et al. (2020). Geometry and Topology of Estuary and Braided River Channel Networks... *JGR Earth Surface*. DOI:10.1029/2019JF005206 | paywalled |
| — (DOI only) | "An improved method for semi-automated identification of submarine canyons and sea channels..." (2024). *Marine Geology*. S0025322724001233 | paywalled (Elsevier) |
| — (DOI only) | Alkoot F.M., Kittler J. (2001)... sum and product rules. *Pattern Recognition Letters*. DOI:10.1016/S0167-8655(01)00073-3 | paywalled |
| — (DOI only) | Shafer G. (1976). *A Mathematical Theory of Evidence*. Princeton UP | book; considered-not-adopted |

### #127b batch — scale-band / exemplar-transfer sources (fetched 2026-07-17, all gitignored in `data/refs/`)

Digested in `SCALE_BANDS_CROSS_SCALE_TRANSFER_DIGEST.md` and `EXEMPLAR_FRACTAL_TRANSFER_DIGEST.md`;
quotes confirmed verbatim against these PDFs.

| File | Work | License / access route |
|---|---|---|
| `peters2014_voronoi-depth-contours_marine-geodesy.pdf` | Peters, Ledoux, Meijers (2014). A Voronoi-Based Approach to Generating Depth-Contours. *Marine Geodesy* 37(2). DOI:10.1080/01490419.2014.902882 | Wiley-paywalled; **author copy at gdmc.nl** (TU Delft). Cornerstone anti-raster citation. |
| `skopeliti2020_soundings-across-scales_ijgi.pdf` | Skopeliti, Stamou, Tsoulos, Pe'eri (2020). Generalization of Soundings across Scales. *ISPRS IJGI* 9(11):693 | **CC-BY**; MDPI `www.mdpi.com` Cloudflare-blocks curl, use mirror `mdpi-res.com/d_attachment/ijgi/…` with browser UA |
| `skopeliti2021_contour-coastline-generalization_ijgi.pdf` | Skopeliti, Tsoulos, Pe'eri (2021). Depth Contours and Coastline Generalization. *ISPRS IJGI* 10(4):197 | **CC-BY**; same MDPI mirror |
| `masetti2018_chart-survey-discrepancies_ijgi.pdf` | Masetti, Faulkes, Kastrisios (2018). Automated Identification of Discrepancies between Charts and Survey Soundings. *ISPRS IJGI* 7(10):392 | **CC-BY**; same MDPI mirror |
| `noaa_enc_design_handbook_2024.pdf` | NOAA (2024). ENC Design Handbook. Office of Coast Survey | US-gov public domain (nauticalcharts.noaa.gov) |
| `gagnon2006_multifractal-topography_npg.pdf` | Gagnon, Lovejoy, Schertzer (2006). Multifractal earth topography. *NPG* 13(5) | **CC-BY** (Copernicus); also physics.mcgill.ca |
| `goff2004_abyssal-hill-morphology_oceanography.pdf` | Goff, Smith, Marks (2004). Contributions of Abyssal Hill Morphology… *Oceanography* 17(1) | open (TOS) |
| `renka-cline1984_triangle-C1-interpolation_rmjm.pdf` | Renka, Cline (1984). A triangle-based C¹ interpolation method. *Rocky Mtn J. Math.* 14(1) | open (Project Euclid) |
| *NOT obtained* | Argudo, Chica, Andújar (2018). Terrain Super-resolution through Aerial Imagery and FCNs. *CGF* 37(2). DOI:10.1111/cgf.13345 | **paywalled everywhere** (Wiley; Eurographics/UPCommons bitstreams 401/403). Table 3 was read once this session (pre-reboot) but the PDF is now lost — re-verification needs a library login. |

## What this resolves / corrects

- **Paywall-blocker for task 028 and dossier §6/§13 — resolved:** free PDF
  Moretti–Orlandini 2023 obtained, LANDMARK terms ("average rejunction length" etc.) and exact
  thalweg definition now can be verified in text (`data/refs/…2023….pdf`).
- **Correction of 2026-12-23:** the older note here said the 2023 JGR paper was closed. That was wrong
  for the obtained publisher PDF: its first page explicitly states Creative Commons Attribution.
  The CC-BY local copy is therefore treated as redistributable under the storage policy.
- **Fully free (CC-BY) alternative for thalwegs — Thommeret 2010 (HESS):** can be
  cited and redistributed without restriction; good "safe" primary source for
  curvature+accumulation method of thalweg extraction.

## Attribution

Thommeret et al. 2010 — © Authors, CC-BY 3.0 (Copernicus/EGU). Others — © rights holders
(AGU/Wiley etc.), provided for good-faith scientific use; not included in repository.

## Agent geometry validation / CAD-loop references (#100/#103)

Materials for tasks 100/103: agent verification of geometry built by code; closed-loop validation;
division “program measures facts / agent judges”; mesh-quality sanity checks.

| Where | Work | Topic | License / storage | URL |
|---|---|---|---|---|
| URL only | Barkley J., Loghmani R., Farimani A.B. (2026). **CADSmith: Multi-Agent CAD Generation with Programmatic Geometric Validation**. arXiv:2603.26512 | Close architectural analog: LLM generates CAD code, separate validation loop measures geometry via CAD kernel and returns feedback. Confirms principle “programmatic measurements, not just visual plausibility” | arXiv free-to-read; PDF not in repo | https://arxiv.org/abs/2603.26512 |
| URL only | Hu T. et al. (2026). **IterCAD: An Iterative Multimodal Agent for Visually-Grounded CAD Generation and Editing**. arXiv:2606.13368 | Agent-environment loop for CAD: action → executable CAD sandbox → compile/visual feedback → new iteration | arXiv free-to-read; PDF not in repo | https://arxiv.org/html/2606.13368v1 |
| URL only | Guan Y. et al. (2025). **CAD-Coder: Text-to-CAD Generation with Chain-of-Thought and Geometric Reward**. arXiv:2505.19713 | Example of evaluating CAD/geometry-code generation via geometric rewards/validation, not just syntax | arXiv free-to-read; PDF not in repo | https://arxiv.org/abs/2505.19713 |
| URL only | CGAL Polygon Mesh Processing — user manual / repair predicates | Separation of combinatorial/geometric defects: degenerate faces, non-manifoldness, needle triangles. For #100/#103 important as confirmation of split: smoke-check separate, sliver/needle quality separate | Online docs | https://doc.cgal.org/latest/Polygon_mesh_processing/index.html |
| URL only | CGAL Polygon Mesh Processing — shape predicates / repairing group | `is_degenerate_triangle_face`, `is_needle_triangle_face`, degenerate edges/faces. Useful for sliver-gap: `orient2d != 0` not equal “mesh quality ok” | Online docs | https://doc.cgal.org/5.2/Polygon_mesh_processing/group__PMP__repairing__grp.html |
| URL only | CGAL Polygon Mesh Repair — non-manifold vertices / repair tools | Reference on what defects count as basic mesh validity vs what requires repair/quality layer | Online docs | https://doc.cgal.org/latest/PMP_Mesh_repair/index.html |
| URL only | Shewchuk J.R. **Triangle: A Two-Dimensional Quality Mesh Generator and Delaunay Triangulator** | Classic source on constrained Delaunay and quality triangulation; “no small/large angles” separate mesh-quality goal, not same as absence of exact collinearity | Project page / docs | https://www.cs.cmu.edu/~quake/triangle.html |
| URL only | Stimpson C.J., Ernst C.D., Knupp P., Pébay P.P., Thompson D. (2007). **The Verdict Geometric Quality Library** (SAND2007-1751) | Public triangle-quality formulas: `minimum angle`, `edge ratio` (max/min edge), `radius ratio` (circumradius/inradius), `aspect ratio`, with ranges and best/worst. Citable basis for per-patch mesh-quality signal #103 (needed per CLAUDE.md §1) | Sandia report, free PDF | https://coreform.com/papers/verdict_quality_library.pdf |
| URL only | Sorgente T. et al. (2023). **A Survey of Indicators for Mesh Quality Assessment**. *Computer Graphics Forum* 42(2). DOI:10.1111/cgf.14779 | Survey of mesh-quality indicators — helps choose MINIMAL set (min-angle + edge-ratio cover sliver/needle) and avoid extras (scaled-Jacobian/condition/distortion — overkill for 2D) | Wiley, free-to-read survey | https://onlinelibrary.wiley.com/doi/10.1111/cgf.14779 |

**Conclusion for leadline.** #100/#103 should remain closed-loop validation tools: code exports
measurable facts (`z`, `diff`, sections, normals, dihedral angles, component/meta), agent/author judges
shape. Sliver/needle/min-angle — separate quality-signal beside smoke-check, not part of
auto-shape classifier.
