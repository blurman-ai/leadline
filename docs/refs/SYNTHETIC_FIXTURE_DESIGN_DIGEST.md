# Synthetic verification fixture — design sources digest

Compiled 2026-07-10 (web-search pass; PDFs NOT fetched — quotes below come from search
extracts of the named documents; the two lower-confidence anchors are flagged). Purpose:
citable basis for the v2 verification seabed (author steer 2026-07-10): a dredged
navigation channel has a HORIZONTAL bed at project depth; the nearshore is a GENTLE
convex slope; the thalweg's longitudinal slope is orders gentler than cross slopes.
**REFERENCE ONLY — verify anchors against the documents before citing in DECISIONS.md.**

## A. Dredged channel bed is horizontal at a maintained "project depth" — VERIFIED

- **PIANC (2014). Harbour Approach Channels — Design Guidelines. Report No. 121-2014,
  MarCom WG 121, Brussels.** Channel depth is a single design value h (used as h/T
  against design draught); width is defined "at nominal bed level"; for concept design
  the dredged channel is idealized as a rectangular cross-section (flat bed + side
  slopes → trapezoid). [Flag: the "rectangular idealization" sentence is
  snippet-confidence — check the PDF section before quoting.]
- **USACE (2006). Hydraulic Design of Deep-Draft Navigation Projects. EM 1110-2-1613.**
  "The authorized channel level" is one project-wide level; dredging tolerance /
  advance maintenance are uniform vertical additions to that horizontal surface.
  Dredged side slopes in Corps practice ~1V:3H. [Flag: chapter number for the depth
  chapter unconfirmed from snippets.]
- **IHO S-57 charting semantics: DRGARE (dredged area) carries ONE maintained depth.**
  Object Catalogue Ed. 3.1 (DRGARE, DRVAL1/DRVAL2); Use of the Object Catalogue for ENC
  Ed. 4.1.0 §5.5: design depth → DRVAL2, actual depth → DRVAL1; an area silted
  unevenly must be SPLIT into separate DRGAREs — i.e. per charted area the bed is one
  flat level. (Cross-ref S-4 B-414; see also backlog #119 for the non-DRGARE case.)

Fixture consequence: the v2 channel = trapezoid cut into the terrain — flat bed at
constant project depth (bed does NOT follow the base slope), side slopes ~1:3.

## B. Nearshore gentle slope: Dean equilibrium beach profile — VERIFIED

- **Dean, R.G. (1991). "Equilibrium Beach Profiles: Characteristics and Applications."
  J. Coastal Research 7(1):53–84.** h(y) = A·y^(2/3), h depth at distance y from the
  shoreline; A sediment-dependent (Moore 1982 curve), sand typically A ≈ 0.07–0.2
  m^(1/3) → fixture value A = 0.1.
- **Dean, R.G. (1977). Equilibrium Beach Profiles: U.S. Atlantic and Gulf Coasts. Ocean
  Eng. Report 12, Univ. of Delaware.** The 502-profile fit establishing the 2/3 law.
- **Bruun, P. (1954). Coast Erosion and the Development of Beach Profiles. BEB Tech.
  Memo 44, USACE.** Founding prior for the x^(2/3) law.

Fixture consequence: shoreline strip depth = A·(distance from shore)^(2/3); the chart
carries coastline + isobaths only, NO soundings in the strip — reconstruction must
recover the convex profile from isobath spacing (the case-1 profile mechanism 091/092).

## C. Thalweg longitudinal slope << cross-sectional slopes — VERIFIED

- **Cohen, S. et al. (2018). "Global river slope: a new geospatial dataset and
  global-scale analysis." J. Hydrology 563:1057–1067. DOI 10.1016/j.jhydrol.2018.06.066.**
  World-average river reach slope 2.6 m/km (0.26%) — vs dredged side slopes ~1V:3H
  (~33%) or granular repose (~30°): 2–3 orders gentler along-axis than across.
- **Leopold, Wolman & Miller (1964). Fluvial Processes in Geomorphology. Freeman.**
  Standard textbook citation for concave longitudinal profiles, gradients 1e-4..1e-2.
  [No single quotable "long << cross" sentence located; let Cohen 2018 carry numbers.]

Fixture consequence: a natural (non-dredged) channel variant may keep a small
along-axis gradient (<=0.3%), but the DREDGED verification channel is exactly flat.

## Source links

PIANC 121-2014 (PCA mirror): https://files.pca-cpa.org/pcadocs/ua-ru/04.%20UA%20Rejoinder%20Memorial/01.%20Exhibits/UA-88.pdf
USACE EM 1110-2-1613: https://www.publications.usace.army.mil/Portals/76/Publications/EngineerManuals/EM_1110-2-1613.pdf
S-57 Object Catalogue Ed 3.1: https://iho.int/uploads/user/pubs/standards/s-57/31ApAch1.pdf
S-57 UOC Ed 4.1.0: https://iho.int/iho_pubs/standard/S-57Ed3.1/S-57%20Appendix%20B.1%20Annex%20A%20UOC%20Edition%204.1.0_Jan18_EN.pdf
Dean 1991 (open): https://journals.flvc.org/jcr/article/download/78405/75816/
Bruun 1954 (ERDC): https://erdc-library.erdc.dren.mil/jspui/handle/11681/3426
Cohen et al. 2018 (author PDF): https://sdml.ua.edu/wp-content/uploads/2018/08/Cohen_et_al_JofHydrology2018_GloRS.pdf
Leopold et al. 1964 (USGS record): https://pubs.usgs.gov/publication/70185663
