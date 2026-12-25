# Routing / UKC passability / confidence field / AIS — digest

Compiled 2026-07-10. Covers Stage 5 (advisory routing, under-keel clearance) and the confidence/
uncertainty field (Stage 4 §0.5). Most citations here were adversarially verified in the 2026-06-27
citation-decision pass (`backlog/citation_decisions.md`) and cross-referenced against
`docs/GEOMORPHOLOGY_METHODS.md` §7-8. **REFERENCE ONLY — not ground truth. This project produces NO
authoritative navigation depths (CLAUDE.md §5) — every citation below backs an ADVISORY construct,
never a claim of navigational reliability.**

## A. Under-keel clearance (UKC) / passability

- **PIANC (2014).** *Harbour Approach Channels — Design Guidelines.* Report No. 121-2014, MarCom WG
  121, Brussels. ISBN 978-2-87223-210-9. Defines gross UKC = depth - draft and net UKC (after squat/
  heel/wave/density correction), with a normative minimum net UKC of 0.5 m typical, up to 1.0 m in
  rock/hazardous bottom conditions — the single citation covering BOTH the UKC formula and the margin
  numbers used in task 034's passability gate. Note: **IHO S-129** (UKCM) is a data-PRODUCT spec, not
  a design norm — explicitly NOT to be cited for margin values. **[from project docs only —
  adversarially verified per `backlog/citation_decisions.md` 2026-06-27]**
- **PIANC Bulletin n.51 Supplement (1985).** UKC factor taxonomy — optional historical-context
  citation, secondary to the 2014 report. **[from project docs only]**

## B. Advisory least-cost routing with draft/clearance over a TIN

- **He, S., Mansuy, N., Verwilligen, J., Delefortrie, G. & Lataire, E. (2024).** "Global Path Planning
  for Inland Vessels Based on Fast Marching Algorithm." *Ocean Engineering* 312:119172.
  DOI:10.1016/j.oceaneng.2024.119172. Depth enters the routing speed/cost field CONTINUOUSLY (deeper
  = cheaper); draft + UKC set a hard passability mask — a genuine depth-as-cost-surface precedent.
  **[from project docs only]**
- **Mannarini, G. et al. (2016).** "VISIR-I: Small Vessels — Least-Time Nautical Routes Using the
  Wave Field." *Geoscientific Model Development* 9:1597-1625. DOI:10.5194/gmd-9-1597-2016. Defines
  UKC = z - T as the per-graph-edge passability criterion (their eq.44); open-access, most-cited
  routing paper in this space. **[from project docs only]**
- **Honest scope note, recorded verbatim in the project's own decision log:** neither source runs its
  method over a TIN. "TIN + depth-as-cost + UKC" is leadline's OWN documented advisory construct,
  citing He et al. 2024 for the continuous-cost-field idea and Mannarini et al. 2016 for the UKC
  passability criterion — no external source claims a TIN-native navigation method, and this
  combination must never be presented as more than an advisory construct (CLAUDE.md §5).

## C. Anisotropic / non-Euclidean cost distance for routing (LVA kriging lineage, reused for edge metric)

- **Isaaks, E.H. & Srivastava, R.M. (1989).** *An Introduction to Applied Geostatistics.* Oxford
  Univ. Press. ISBN 0-19-505012-6. Textbook basis for kriging/geostatistics referenced throughout the
  anisotropic-interpolation and confidence-field work. **[from project docs only]**
- **Boisvert, J.B. & Deutsch, C.V. (2011).** "Programs for Kriging and Sequential Gaussian Simulation
  with Locally Varying Anisotropy Using Non-Euclidean Distances." *Computers & Geosciences*
  37(4):495-510. DOI:10.1016/j.cageo.2010.03.021. — and **Boisvert, J.B., Manchuk, J.G. & Deutsch,
  C.V. (2009).** "Kriging in the Presence of Locally Varying Anisotropy Using Non-Euclidean
  Distances." *Mathematical Geosciences* 41(5):585-601. DOI:10.1007/s11004-009-9229-1. Locally-varying-
  anisotropy (LVA) kriging via non-Euclidean (MDS-embedded) distances — cited for the anisotropic
  edge-metric idea behind task 035's routing cost surface; MDS embedding is required to guarantee
  positive-definiteness (skipping it gives kriging negative variances, an explicit pitfall recorded in
  the dossier). **[from project docs only]**
- **SAS/STAT PROC KRIGE2D — Geometric Anisotropy.** Rotation/scale matrices, reduced distance — cited
  as a standard-software reference implementation of the geometric-anisotropy formulas. **[from
  project docs only]**
- **Kim, J. & Deutsch, C.V. (2022).** "Calculation and Modeling of Variogram Anisotropy."
  *Geostatistics Lessons* (geostatisticslessons.com). **[from project docs only]**

## D. Confidence / uncertainty field (Stage 4 §0.5 — shown, not signed off)

- **Read for #257 (2026-12-25).** Amante & Eakins (2016), DOI:10.2112/SI76-011, through the NOAA-hosted thesis text it rests on
  (noaa_15718): interpolation is less accurate with fewer soundings, farther from the nearest one and over rougher ground; distance
  alone is not enough. **[read]**
- **IHO S-57 Ed. 3.1, attribute CATZOC.** Depth accuracy A1 0.5 m + 1 %, A2 and B 1 m + 2 %, C 2 m + 5 %. #257 uses the
  B figure as a ruler for a possible miss. It does not assign a zone. **[table read]**
- **GEBCO Type Identifier grid.** A source class (measured, interpolated, ...) stored beside every depth: precedent for keeping the
  evidence class next to the number. **[documentation read]**
- **Kastrisios & Ware (2022), AutoCarto.** Display of data quality on charts by countable textures, denser where less certain.
  **[abstract only]**
- **MacEachren et al. (2012), *IEEE TVCG* 18(12):2496-2505.** Colour value and fuzziness are read as uncertainty, saturation is
  not. Reason for the lightness ramp of the confidence map. **[abstract and secondary summary]**
- **Cressie, N.A.C. (1993).** *Statistics for Spatial Data*, rev. ed., Wiley, ch.3.
  DOI:10.1002/9781119115151.ch3. Textbook kriging-variance formulas
  (`sigma^2_OK = mu + sum w_i*gamma_i0`), noted as depending ONLY on the variogram and data geometry,
  NOT on the actual data values (homoscedastic) — an explicitly documented limitation (identical
  variance for a flat seabed and a cliff at the same point geometry). **[from project docs only]**
- **Goovaerts, P. (1997).** *Geostatistics for Natural Resources Evaluation.* Oxford Univ. Press.
  ISBN 0-19-511538-4. Companion kriging textbook. **[from project docs only]**
- **Yamamoto, J.K. (2000).** "An Alternative Measure of the Reliability of Ordinary Kriging
  Estimates." *Mathematical Geology* 32(4):489-509. DOI:10.1023/A:1007577916868. Data-dependent
  "interpolation variance" (kriging-weight-weighted mean of squared data-vs-estimate deviations) as an
  alternative to the homoscedastic OK variance above. **[from project docs only]**
- **Heuvelink, G.B.M. & Pebesma, E.J. (2002).** "Is the Ordinary Kriging Variance a Proper Measure of
  Interpolation Error?" *Proc. 5th Int. Symp. Spatial Accuracy Assessment*, RMIT, 179-186. Critiques
  the OK-variance-alone approach — supporting citation for why leadline's confidence heuristic
  combines multiple drivers rather than kriging variance alone. **[from project docs only]**
- **Journel, A.G. (1994).** "Modeling Uncertainty: Some Conceptual Thoughts." In Dimitrakopoulos
  (ed.), *Geostatistics for the Next Century*, Kluwer, 30-43. DOI:10.1007/978-94-011-0824-9_5.
  (Dossier note: original publisher is Kluwer, not Springer, a common mis-citation.) **[from project
  docs only]**
- **Etherington, T.R. (2020).** "Discrete Natural Neighbour Interpolation with Uncertainty Using
  Cross-Validation Error-Distance Fields." *PeerJ Computer Science* 6:e282.
  DOI:10.7717/peerj-cs.282 (open access, CC-BY). Leave-one-out cross-validation error, normalized by
  distance to data, interpolated as a confidence field — its main advantage (explicitly noted) is
  requiring NO variogram model, which is hard to estimate honestly on a sparse chart. Formulas
  (delta, r, e-hat) read verbatim by the dossier's own verification pass. **[from project docs only]**
- **Amante, C.J. & Eakins, B.W. (2016).** "Accuracy of Interpolated Bathymetry in Digital Elevation
  Models." *Journal of Coastal Research* 76(sp1):123-133. DOI:10.2112/SI76-011. NOAA/CIRES work:
  interpolated-bathymetry uncertainty grows with distance/slope/curvature, falls with data density —
  the primary empirical driver behind leadline's own confidence-heuristic functional form
  (`C(v) = exp(-[alpha*(d/d_ref)^2 + beta*kappa/kappa_ref]) / (1 + gamma/rho)`). **Stop-flag
  (dossier's own, carried over honestly):** this specific exp-decay COMPOSITION of distance/curvature/
  density is leadline's OWN engineering synthesis of the public error drivers above, NOT a
  reproduction of a single published formula — calibrate empirically, never present as "the Amante &
  Eakins formula". **[from project docs only]**
- **Calder, B.R. & Mayer, L.A. (2003).** "Automatic Processing of High-Rate, High-Density Multibeam
  Echosounder Data." *G-Cubed* 4(6):1048. DOI:10.1029/2002GC000486. CUBE algorithm — cited repeatedly
  as domain-LANGUAGE for per-cell uncertainty (TPU/TVU), explicitly NOT a method to copy: CUBE
  addresses MEASUREMENT uncertainty (multibeam echosounder processing), leadline's confidence field
  addresses INTERPOLATION uncertainty — a different question with the same vocabulary. Also the source
  of the shoal-bias principle used in bank/pit reconstruction (see
  TERRAIN_MORPHOMETRY_FLOW_DIGEST.md §F). **[from project docs only]**
- **Sibson, R. (1981).** Natural-neighbour interpolation, public domain — see
  TIN_INTERPOLATION_SMOOTHNESS_DIGEST.md §B (cross-referenced here, not duplicated) for the "natural
  neighbour distance" component of the confidence formula's density term. **[from project docs only]**

## E. AIS (Stage 5 overlay) risk-threshold background

- **Zhang, K., Kujala, P. & Hirdaris, S. (2022).** "A Machine Learning Method for the Evaluation of
  Ship Grounding Risk with Consideration of Human Factors." *Reliability Engineering & System Safety*
  226:108697. DOI:10.1016/j.ress.2022.108697. AIS draft vs available depth mapped to grounding risk —
  structurally similar to leadline's green/amber/red AIS overlay (task 036), but gives NO specific
  thresholds; cited as weak-to-moderate supporting language only. The threshold VALUES themselves are
  an explicit, documented PRODUCT DESIGN DECISION, not a citable method. **[from project docs only]**
- **Sederlin, M. & Flotterod, Y.-M. (2024).** "Estimation of Near-Coastal Bathymetry Using AIS Ship
  Movements." *WMU Journal of Maritime Affairs* 23:437-455. DOI:10.1007/s13437-024-00338-5. Track +
  draft -> lower-bound depth estimate; supporting citation for the AIS-overlay concept. **[from
  project docs only]**
- **AIS data licensing note (carried over verbatim, important for THIRD_PARTY.md accuracy):** the
  "CC0" label for Marine Cadastre/NOAA OCM AIS data is verbatim ONLY in the NOAA OCM GitHub repository
  README; the InPort metadata record instead says "For coastal and ocean planning" — cite the GitHub
  README specifically for any CC0 claim, do not assert CC0 from the InPort record. **[from project
  docs only — data-licensing detail, not a method citation]**

## Where this feeds the project

`src/routing/` (Stage 5, task 034/035); confidence field -> `src/geomorph/confidence.{h,cpp}` (task
031, feeding the per-cell alpha/hatching display, BRIEF §0.5). See `DECISIONS.md` 2026-06-27
"Citations approved for 7 clean-room stop-points" for the exact approval record and
`backlog/citation_decisions.md` for the full adversarial-verification notes this digest condenses.
