# Shape of a channel section and the place of the deepest part in a bend — digest

Compiled 2026-12-25 for #265. **REFERENCE ONLY — not ground truth.** Tags as in the other digests. W = width, R = radius of the bend,
D = greatest depth of the section, a = distance of the deepest place from the nearer (outer) bank as a share of W.

## Sources with formulas

- **Merwade, V. & Maidment, D. (2004).** *A GIS framework for describing river channel bathymetry.* Texas Water Development Board report,
  contract 2003-483-002. https://www.twdb.texas.gov/publications/reports/contracted_reports/doc/2003483002.pdf **[verified from document]**
  Place of the thalweg from the left bank, t, by the radius r in metres of the bank (circle through the ends and the middle of a piece
  10..14 widths long): `t = 0.087 ln r - 0.32` where the river turns so that t < 0.5 (R2 = 0.87), `t = 1.21 - 0.076 ln r` where t > 0.5
  (R2 = 0.82). One river, the Brazos, about 60 m wide, 200 m averages. The logarithm of metres has no scale of its own: another width needs
  a scaling the authors do not give. Section: the sum of two beta densities times k, parameters by t (their table 1).
  Conditions in their words: "applicable only to meandering channels with alluvial bed"; tributaries are not covered; "the thalweg does
  not always lie in the center when the channel is straight". Greatest depth is not predicted from the plan; they take it from discharge.
  Needs beyond the chart: nothing for the place, discharge for the depth.

- **Deutsch, C.V. & Wang, L. (1996).** *Hierarchical object-based geostatistical modeling of fluvial reservoirs.* SPE 36514.
  https://ccg-server.engineering.ualberta.ca/CCG%20Publications/Other/CVD%20Papers/02-Conference/1997-1996/SPE36514.pdf
  **[verified from document, read from the page image]** For a < 0.5, w measured from the bank that the deepest place is nearer to:
  `d(w) = 4 D (w/W)^b [1 - (w/W)^b]`, `b = -ln 2 / ln a`; the mirror image for the other bank; a = 0.5 gives the parabola. Place:
  `a = (1/2)(1 - |C| / Cmax)`, C the curvature, Cmax the greatest one of the same turn in the channel. Area is 0.4..0.65 of W D.
  A modelling proposal for buried rivers, **not fitted to a survey**; at the sharpest bend it puts the deepest place on the bank itself.

- **Maynord, S. (1996).** *Toe-scour estimation in stabilized bendways.* J. Hydraulic Eng. 122(8). Formula read in NRCS NEH 654 TS14B,
  eq. 36, https://directives.nrcs.usda.gov/sites/default/files2/1712931135/7359.pdf **[formula verified in the secondary document]**
  `Dmax / yc = 1.8 - 0.051 R/W + 0.0084 W/yc`, yc the mean depth of the crossing upstream; 1.5 < R/W < 10, 20 < W/yc < 125; 215 points on several
  rivers. For bends with a protected outer bank. The same document, eq. 34, an upper bound: `Dmax / Dmean = 1.5 + 4.5 W/R`.
  Needs the mean depth of the crossing: a chart gives it only where it has soundings there. Upper bounds for design of banks: they
  err on the DEEP side, which is the dangerous one here. Not to be used for a depth on a chart surface.

- **Odgaard, A.J. (1982).** *Bed characteristics in alluvial channel bends.* J. Hydraul. Div. 108(HY11),
  https://ascelibrary.com/doi/10.1061/JYCEAJ.0005932 **[abstract as given by search only]** The slope of the bed across a bend grows
  linearly with depth / radius and nearly linearly with the Froude number of the grains (Sacramento River). Needs grain size and speed.

- **Legleiter & Kinzel (2026).** *Evaluating approximations of river channel shape using a national cross section database.* Water Resources
  Research 62(5). https://pubs.usgs.gov/publication/70275370 **[abstract verified]** 46 971 sections of gauging stations; two stacked densities (depth,
  asymmetry, bar convexity, flatness) give a median R2 of 0.77. The sample is biased to straight uniform reaches, and one channel only: no bars
  in the middle. Even four free parameters leave a quarter of the variance: a section is irregular.

- **Finotello et al. (2020).** *Remotely-sensed planform morphologies reveal fluvial and tidal nature of meandering channels.* Scientific
  Reports 10. https://www.ncbi.nlm.nih.gov/pmc/articles/PMC6952398/ **[abstract as given by search only]** About 10 000 bends: tidal and river bends
  have like ratios of width to radius and wavelength. It is about the plan; it does not show that the section is alike.

- **Dredged channels.** National Research Council, *Dredging Coastal Ports*, ch. on dredging,
  https://nap.nationalacademies.org/read/1023/chapter/11 **[search snippet only]**: side slopes are flatter in fine sediment than in sand. A 1:3 slope was
  used in our test as a common design figure; **no source for it was opened**. EM 1110-2-1613 could not be downloaded.

## What can be had from a chart alone

| statement | river | tidal channel | dredged channel |
|---|---|---|---|
| place of the deepest part from R and W | yes, sand and silt beds, R/W < 10 | not shown by any source read here | no: the cut follows the design line |
| shape: a curve with a rounded bottom | yes, on average | same family assumed, not shown | flat bottom and even slopes, right after dredging |
| greatest depth | no: needs discharge or the crossing depth | no | the depth stated on the chart |

No source read here treats a section between two isobaths; they all speak of the whole river from bank to bank. A trough inside a deep
isobath may lie by the outer bank already, so the shift inside it can be smaller. This is ours to measure.
