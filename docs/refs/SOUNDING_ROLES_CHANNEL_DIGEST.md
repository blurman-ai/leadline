# Chart sounding roles, and where a channel's soundings sit — digest

Compiled 2026-12-16 from the primary texts opened that day. **REFERENCE ONLY — not ground truth.**
Each entry is tagged. This file does not replace `CHART_STANDARDS_GENERALIZATION_DIGEST.md`
(S-4 triangle test, Oraas, Zoraster & Bayer as prior art) or
`HYDROGRAPHIC_BANKS_DEPRESSIONS_DIGEST.md` (banks vs depressions, contour closure). It records
the channel and slope placement rules those digests do not quote, and it corrects two stale
points: the NOAA manual PDF was read, and the Zoraster & Bayer venue in the standards digest
is the wrong volume.

## Placements named in the sources

- the line of greatest depth along the channel;
- the least depth of the passage (controlling / limiting depth);
- soundings along the sides, or inside the navigable width, spaced more closely than outside;
- beyond that width, on a gentle slope, a uniform spacing;
- on the sloping side of a bank near the crest, a deeper sounding is left off when it would
  read as a deeper passage across the crest.

## Sources

- **U.S. Coast and Geodetic Survey (1936).** *Cartography*, Special Publication No. 205.
  Extract reprinted as "Selection of Soundings", *International Hydrographic Review*:
  https://journals.lib.unb.ca/index.php/ihr/article/download/27508/1882520264/1882520510.
  Channel soundings are selected from the line of maximum depths running with the channel; a
  hydrographic curve on the survey sheet usually supplies that line. If channel ranges exist,
  a line of soundings is selected on the range. An intermediate temporary curve may then bound
  the water a vessel of about the controlling draught can use, and soundings inside that bound
  are spaced more closely than elsewhere. Beyond it, after channels and shoals are plotted,
  "no hard-and-fast rules can be stated." Gentle slopes get as uniform a spacing as the survey
  allows. On an undulating bottom of ridges and valleys, selecting only least depths
  misrepresents the bottom, so some deeper soundings are shown. A deep sounding must not sit
  so close to a danger that it hides it. A sounding of the same depth as a curve, close to or
  on the curve, is omitted. **[verified from document]**

- **Russom, D. & Halliwell, H.R.W. (1978).** "Some Basic Principles in the Compilation of
  Nautical Charts." *International Hydrographic Review* LV(2), July 1978. UK Hydrographic
  Department, Taunton. https://journals.lib.unb.ca/index.php/ihr/article/download/23664/27437/.
  Order of insertion: least depths on shoals and in navigable channels first; then the depth
  contours; then soundings that show bottom trends the contours do not, including shoal areas,
  the channels between them, and changes of slope. "In narrow channels of limited depth,
  soundings should be shown along the line of maximum depth as well as along the sides."
  Soundings that merely repeat a nearby contour are not inserted. **[verified from document]**

- **Zoraster, S. (1990).** "The Automatic Selection of Prime Soundings for Nautical Chart
  Compilation." *Lighthouse*, Edition 41, Spring 1990, pp. as printed in
  http://fohcan.org/lighthouse/ed41low.pdf. Three cartographic roles. Prime soundings detail
  significant fine structure between depth curves; for a user navigating outside designated
  channels they are the most important soundings. Controlling depths, also called limiting
  depths, are the shallowest depths encountered when following the deepest part of a natural
  channel or river. Prime and controlling soundings are sometimes grouped as critical
  soundings. Everything else on the chart is a background sounding, which shows where the
  survey was and how dense it was. A prime sounding is a large deviation from the depth
  expected by linear interpolation between depth curves and already selected soundings.
  Soundings selected on one side of a depth curve have little influence on selection on the
  other side. The prototype smooths a grid with a biharmonic operator, or a combined
  biharmonic-Laplacian operator. **[verified from document]**

- **Zoraster, S. & Bayer, S. (1992).** "Automated Cartographic Sounding Selection."
  *International Hydrographic Review* LXIX(1), March 1992.
  https://journals.lib.unb.ca/index.php/ihr/article/download/23255/27030.
  Same three roles, stated as the basic split. Prime soundings mark bottom that deviates
  significantly from linear interpolation between charted depth curves; they are irregular and
  concentrated in high relief, and are selected with a shoal bias. They are a small percentage
  of the chart, and they are the important ones for navigation outside designated channels.
  Background soundings make a triangular or rectangular pattern over the whole chart, spacing
  increasing with depth. They do not delineate significant features, but a particular one is
  often chosen because it does deviate from interpolation between curves, again with a shoal
  bias. They are usually the most numerous. Limiting depths are the least depths encountered
  along the deepest part of a natural channel or river, and they are a small percentage.
  The programs select prime and background soundings. Limiting depths are not part of that
  automatic selection. Importance is how far a sounding's depth is from interpolation between
  the bracketing depth curves. The bottom model is a grid. **[verified from document]**
  The standards digest cites this paper as *IHR* 59, 57–61. That volume number does not match
  this reprint. Cite LXIX(1), March 1992, until a page-confirmed print copy says otherwise.

- **NOAA Office of Coast Survey.** *Nautical Chart Manual*, Volume 1, §4.3.1–4.3.2, text as
  hosted at https://ocsdata.ncd.noaa.gov/mcs/04_ncm_vol1.pdf (read 2026-12-16). The 1992
  seventh edition is the base; cartographic orders are filed into it (one order in this PDF is
  dated 21 January 2003 and replaces pp. 4-35–4-38). This is the primary text.
  The NOAA bullet in `HYDROGRAPHIC_BANKS_DEPRESSIONS_DIGEST.md` points here and does not
  re-quote these passages.
  **[verified from document]**
  - A channel or passage is a relatively deeper navigable route through otherwise shallow
    water. Natural channels are charted with both soundings and depth contours (§4.3.1.5).
  - Selection starts with shoal areas and natural navigational channels and works toward
    deeper water.
  - Least depth: one for every charted shoal feature, and the controlling depth of every
    natural channel. Every natural channel has at least one controlling sounding.
  - Critical sounding: the shoalest seaward sounding inside a feature bounded by a depth
    curve. A least depth is not always critical; location matters. Between two adjoining
    critical soundings the water is no shoaler than the lesser of the two.
  - Deep sounding: a local deep, at least one sounding of its maximum depth. Soundings about
    10 to 20 percent deeper than their surroundings are usually selected. A deep does not
    normally outrank an adjacent critical shoal.
  - Supportive soundings (not fill) show bottom shape, identify depth curves, and show slope
    changes away from shoals or deeps. Slopes need more of them than flat areas. Around a
    shoal they are selected after the least depth and the critical soundings, working out
    toward the boundary. Inside the depth curve they show the sloping character. Closely
    spaced supportive soundings outside an isolated shoal's depth curve show the slope of the
    bottom near the shoal. For a natural channel, when scale permits, they are dense enough
    to show both the width and the depth of the navigable portion. Water between two adjacent
    selected supportive soundings must be the least depth of the immediate area they
    represent.
  - Fill soundings portray smooth bottom, or deep areas between shoals that supportive
    soundings do not cover, including large gradually sloping depressions not deep enough to
    close a depth curve. They radiate from the deep sounding. On a large flat area every
    selected sounding is of this kind. Spacing is wider than for supportive soundings
    (generally 15 mm to 30 mm apart on the chart). Critical and supportive soundings mark
    departures from the trend; depth curves and fill soundings mark the trend.
  - If a range is charted as the channel centreline, a line of soundings is selected on the
    range. Not applied to dredged channels whose depths are a tabulation or a note.
  - In a navigable tributary, select both controlling depths and the soundings that portray
    the best navigable channel. If scale allows only one, the controlling depths take
    precedence.

- **IHO (2026).** *Regulations of the IHO for International (INT) Charts and Chart
  Specifications of the IHO*, S-4, Edition 4.10.0, March 2026.
  https://iho.int/uploads/user/pubs/standards/s-4/S-4%20Ed%204.10.0_FINAL.pdf.
  The same clauses are in Edition 4.9.0 (March 2021), already digested for banks. Read here
  from 4.10.0. **[verified from document]**
  - B-410(a). Shoal-biased selection. Triangle test: no actual sounding inside a triangle of
    charted soundings is shoaler than the least of the soundings that define the edges. Edge
    test: no actual sounding between two adjacent charted soundings is shoaler than the lesser
    of those two. Final test: no source depth is shoaler than the depth a mariner would get by
    interpolating charted soundings and depth contours.
  - B-410(b). Least depth over shoals, banks, and sills (bars) in navigable channels must be
    shown. Where possible, maximum as well as minimum depth is shown, "for example to show the
    line of deepest water in narrow channels." Deeper soundings on the sloping side of a bank
    near the crest line are not selected if they could imply a deeper passage across the crest
    between shoaler soundings.
  - B-410(c), B-411.5. Soundings and contours together show the seabed, including significant
    breaks of slope. Contours are smoothed only to remove intricacies that would confuse
    mariners, and the smoothing is shoal-biased: it includes deeper water inside shoaler
    contours.
  - B-410(d). Flat or evenly sloping areas, and banks of unconsolidated sediment, get a
    minimum of soundings, evenly spaced, wider as depth increases. Irregular bottom gets a
    denser, irregular pattern. A steep gradient is shown by close contours, not by soundings
    crowded onto them.

- **Larrivee, J., Cavanagh, G. & Cove, K. (2021).** "Canadian Hydrographic Service's Modern
  Approach for Bathymetry Compilation." *International Hydrographic Review*, 30 November 2021.
  https://ihr.iho.int/articles/canadian-hydrographic-services-modern-approach-for-bathymetry-compilation/.
  Their Process Designer sounding order includes: shoalest sounding in each isolated shoal;
  deepest sounding in each isolated deep; soundings along ranges and routes; local shoals
  (shoaler than their neighbours); then significant and background soundings. Soundings deeper
  than their depth area are suppressed. Soundings too close to a depth contour are suppressed
  on the deep side, and later on both sides.
  **[verified from the open IHR HTML, 2026-12-16; not a local PDF]**

- **Dyer, N., Kastrisios, C. & De Floriani, L. (2023; journal 2024).** "Chart features, data
  quality, and scale in cartographic sounding selection from composite bathymetric data."
  *Geo-spatial Information Science* 27(5):1542–1567. DOI:10.1080/10095020.2023.2266222.
  They collapse NOAA practice and S-4 into five roles, descending: least depth, shoal, deep,
  supportive, fill. Least depth is the shallowest sounding of a feature inside a closed depth
  contour, kept even when it equals the contour. A shoal is a local shallow sounding and need
  not lie inside a closed contour. A deep is a local deepest sounding. Supportive soundings
  show slope changes away from the other three. Fill soundings estimate depth between widely
  spaced contours and portray a smooth seafloor. In their bathymetric-surface mapping,
  least-depth and shoal soundings are local maxima, deep soundings are local minima, and
  supportive soundings are saddle points.
  **[verified from the publisher HTML extract read 2026-12-16]**

- **Yan, J., Guilbert, E. & Saux, E. (2014).** "An Ontology of the Submarine Relief for Analysis
  and Representation on Nautical Charts." *The Cartographic Journal* 51(2).
  DOI:10.1179/1743277413Y.0000000050. They cite Zoraster & Bayer 1993 for the three sounding
  classes (the 1992 paper; the year in their citation does not match the IHR issue above) and
  Maxim 1997 for supportive, deep, and fill soundings. On morphometry they say a pit or peak
  is at least one sounding, most often enclosed by an isobath, and a ridge or channel is
  soundings on the critical line bordered by one or several isobaths.
  **[verified from the publisher HTML extract read 2026-12-16; the Maxim 1997 manual itself
  was not opened]**
