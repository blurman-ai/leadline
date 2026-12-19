# Hydrographic detection + charting of banks, shoals and depressions — digest

Compiled 2026-12-11. Covers how hydrographic survey and nautical-chart practice detect, verify and
portray banks/shoals and depressions, and what contour-interpretation and terrain-reconstruction
literature justify inferring from closed versus merely bending contours. **REFERENCE ONLY — not
ground truth.** Source statements and leadline inference are separated explicitly. This file does not
replace `CHART_STANDARDS_GENERALIZATION_DIGEST.md`; that digest owns the general sounding-selection
and contour-generalization lineage.

## A. Hydrographic survey practice — features are searched for, then measured

- **IHO (2008).** *IHO Standards for Hydrographic Surveys*, Special Publication S-44, 5th ed.,
  February 2008. URL: https://iho.int/uploads/user/pubs/standards/s-44/S-44_5E.pdf.
  The glossary defines a survey “feature” in this standard as “any object, whether manmade or not,
  projecting above the sea floor, which may be a danger for surface navigation.” Full sea-floor search
  is required for Special Order and Order 1a; it is not required for Orders 1b/2, where Table 1 gives
  maximum line spacing of 3 × average depth or 25 m (whichever greater) and 4 × average depth
  respectively. §3.5 says a system must demonstrably detect the tabulated cubic features, that the
  Special/1a requirements are 1 m and 2 m cubes respectively as *minimum* requirements, and that even
  with a suitable system “100% detection of features can never be guaranteed.” §3.6 adds that seabed
  nature and navigation requirements both control sounding density. **[verified from document]**
- **IHO (2022).** *IHO Standards for Hydrographic Surveys*, S-44, Edition 6.1.0, October 2022.
  URL: https://iho.int/uploads/user/pubs/standards/s-44/S-44_Edition_6.1.0.pdf. Edition 6 separates
  feature search from bathymetric coverage. §3.5.1: “A 100% bathymetric coverage should be interpreted
  as ‘full’ bathymetric coverage,” but it “does not guarantee continuous depth measurements,” because
  measurements remain discrete. §3.5.2: below 100% coverage the survey must use a systematic pattern,
  at least 5% coverage, with horizontal spacing of registered depths no greater than 3 × water depth
  or 25 m, whichever greater; for Order 1a reduced coverage is appropriate only if “the least depths
  over all significant features are obtained” and bottom topography is adequately depicted. §3.6:
  sufficient data must be acquired over hazards so that “the least depth and position are adequately
  determined.” **[verified from document]**
- **IHO (2011 correction of 2005 ed.).** *Manual on Hydrography*, Publication C-13, Chapter 4,
  “Seafloor Classification and Feature Detection.”
  URL: https://iho.int/uploads/user/pubs/cb/c-13/english/C-13_Chapter_4.pdf. §2.1.1 defines a feature
  as anything distinctly different from the surrounding seafloor, “from an isolated rock on a flat sand
  seafloor to a wreck or obstruction.” §2.1.2 says multibeam or side-scan imagery may detect features
  between sounding lines, but such features “will usually require a more positive check of its position
  and the least depth”; §2.2.1.2 repeats that a significant detected feature should have its position
  and least depth determined. **[verified from document]**
- **de Jong, C.D., Lachapelle, G., Skone, S. & Elema, I.A. (2003; corrected ebook 2010).**
  *Hydrography*, 2nd ed. Delft University Press / VSSD. ISBN 90-407-2359-1. Public PDF:
  https://www.ucalgary.ca/engo_webdocs/SpecialPublications/Hydrography_2ndEdition_eBook_2010.pdf.
  Chapter 8 restates the operational rule: anomalous features reported before or detected during a
  survey “should be examined in greater detail and, if confirmed, their least depth should be
  determined.” It also warns that “No method, not even 100% search, which is desirable, guarantees by
  itself the reliability of a survey.” **[verified from document]**
- **NOAA Office of Coast Survey (2024).** *Hydrographic Survey Specifications and Deliverables*,
  version 2024.1.01. URL: https://nauticalcharts.noaa.gov/publications/documents/HSSD_2024-1-01.pdf.
  §6.6 requires enough data to define horizontal and vertical extents of “shoals, contours, and/or
  significant deeps.” In depths below 20 m, if a charted sounding between two survey lines is shoaler
  than the linearly interpolated depth by more than the allowable TVU, the field unit “must acquire
  additional data to verify or disprove the potential shoal depth.” §7.0: any point feature derived
  from point-cloud data “must have the least depth of the feature measured”; for multibeam surveys this
  is supported by a perpendicular line over the feature or water-column data above it. Table 6.11.0
  lists “Shoalest Depth” and “Shoalest Depth true position” as preferred gridding algorithms.
  **[verified from document]**

**Source-backed synthesis.** Detection coverage is probabilistic and survey-order dependent. Once a
potential shallow feature is suspected, practice is to return and measure its least depth. The normative
object of safety search is asymmetric: proud hazards and least depths are mandatory.

**Leadline inference.** A contour bend is not survey-grade proof of a bank. Deeps matter mainly where
they affect channels, routes, or the required seabed description; they should not borrow the authority
of shoal-hazard search.

## B. Nautical-chart practice — banks are safety-critical, depressions are secondary but real

- **IHO (2021).** *Regulations of the IHO for International (INT) Charts and Chart Specifications of
  the IHO*, S-4, Edition 4.9.0, March 2021.
  URL: https://iho.int/uploads/user/pubs/standards/s-4/S4_V4-9-0_March_2021.pdf.
  §B-410(a): sounding selection is based on a “shoal biased” pattern; for well surveyed areas the
  triangular method requires that no omitted actual sounding inside a triangle, or along an edge of
  adjacent charted soundings, be shoaler than the interpolation implied by selected soundings. Its
  final test is that “no source material should contain depths shoaler than the mariner would expect by
  interpolating the depth in any position from the charted soundings and depth contours.” §B-410(b):
  “The least depth over shoals and banks, and over sills (bars) in navigable channels, must be shown”;
  maximum depths should also be shown where possible, e.g. the line of deepest water in narrow channels;
  but deeper soundings on the sloping side of a bank near the crest should not be selected if they imply
  a deeper passage across the crest. §B-410(c)-(d): soundings and contours complement each other and
  density depends on seabed type. **[verified from document]**
- **Skopeliti, A., Stamou, L., Tsoulos, L. & Pe’eri, S. (2020).** “Generalization of Soundings across
  Scales: From DTM to Harbour and Approach Nautical Charts.” *ISPRS International Journal of
  Geo-Information* 9(11):693. DOI:10.3390/ijgi9110693. Open access:
  https://www.mdpi.com/2220-9964/9/11/693. They summarize NOAA practice: least/critical soundings
  represent shallowest areas; deep soundings are portrayed for navigational purposes; supportive
  soundings communicate feature disposition, seafloor topology and the value of depth contours. They
  quote Oraas's rules as selection of shoalest soundings, regular spacing, depth-dependent spacing, and
  “all small closed depth contours should have a sounding within them.” NOAA selection begins with shoal
  areas and natural navigation channels and works toward deeper water. **[verified from document]**
- **Dyer, N., Kastrisios, C. & De Floriani, L. (2024; online 2023).** “Chart features, data quality, and scale in
  cartographic sounding selection from composite bathymetric data.” *Geo-spatial Information Science* 27(5):1542-1567.
  DOI:10.1080/10095020.2023.2266222. Open NOAA repository PDF:
  https://repository.library.noaa.gov/view/noaa/58668. Their taxonomy distinguishes **least depth**
  (shallowest sounding of a feature delineated by a closed depth contour), **shoal** (local shallow
  sounding whether or not contour-delineated), **deep** (local deepest sounding, e.g. a depression or
  transportation route), **supportive**, and **fill** soundings. They state that least-depth soundings
  “are only found inside the shallowest closed depth contours”; shoals may occur inside or outside depth
  contours; deep soundings represent “‘pits’ in the seafloor topography.” **[verified from document]**
- **NOAA Office of Coast Survey.** *Nautical Chart Manual*, Volume 1, 7th ed. 1992, maintained through
  cartographic orders; indexed mirrors identify web version 2022.3 (16 December 2022). Repository record:
  https://repository.library.noaa.gov/view/noaa/49956; indexed host PDF:
  https://ocsdata.ncd.noaa.gov/mcs/ncm_vol1.pdf. The primary PDF at
  https://ocsdata.ncd.noaa.gov/mcs/04_ncm_vol1.pdf was read on 2026-12-16.
  Channel, slope, supportive, and fill wording from that PDF is in
  `SOUNDING_ROLES_CHANNEL_DIGEST.md`, tagged verified from document. The five-category summary in
  Skopeliti et al. 2020 and Dyer et al. 2024 matches that PDF. **[verified from document for the
  passages quoted in the sounding-roles digest; this entry does not re-quote them]**
- **Skopeliti, A., Tsoulos, L. & Pe’eri, S. (2021).** “Depth Contours and Coastline Generalization for
  Harbour and Approach Nautical Charts.” *ISPRS International Journal of Geo-Information* 10(4):197.
  DOI:10.3390/ijgi10040197. Open access: https://www.mdpi.com/2220-9964/10/4/197. They emphasize that
  depth values in a chart are rounded to less depth for safety and that depth content is more schematic
  than topographic relief. The functional constraint is that “a reported depth cannot be greater than
  the real depth.” Most importantly for the bank/depression asymmetry, their literature review reports
  that pits in a DEM “are removed from the chart, while peaks are either preserved in the chart or
  integrated with another contour.” They also repeat that same-value soundings normally must not lie on
  the deep-water side of their contour unless they are isolated shoals, in which case they are encircled
  by a contour of the same value or a danger line. **[verified from document]**

**Source-backed synthesis.** Banks and shoals are preserved aggressively because under-reporting them
is unsafe. Depressions exist in the sounding taxonomy and can be charted, especially as route-relevant
deeps, but chart generalization may remove small pits.

**Leadline inference.** Chart practice is not a symmetric extremum-extraction algorithm. The reader is
meant to use soundings + contours conservatively; nothing here licenses inferring a geometric crater
merely because a contour bends.

## C. Contour interpretation — closure carries extremum topology

- **Rowland, J.B. (1955).** *Features Shown on Topographic Maps*, USGS Circular 368.
  URL: https://pubs.usgs.gov/circ/1955/0368/report.pdf. Contours “always are continuous lines, and, if
  the map is large enough, they return to the points of beginning to form closed loops.” This is the
  basic topological caution: a contour segment open only because it leaves the mapped or digitized
  domain is not evidence, by itself, that no closed loop exists beyond the boundary. **[verified from document]**
- **USGS.** *Topographic Map Symbols* pamphlet. URL:
  https://pubs.usgs.gov/gip/TopographicMapSymbols/topomapsymbols.pdf. Contours connect equal elevation;
  close spacing means steep slope, wide spacing means level terrain. The associated USGS/FGDC symbol
  standard states that hachures are added to indicate “closed areas of low values” (FGDC Digital
  Cartographic Standard, TM 11-A2 §30.1). URL:
  https://pubs.usgs.gov/tm/2006/11A02/FGDCgeostdTM11A2web_Sec30.pdf. The same FGDC section also defines
  bathymetric depression-contour symbols, with ticks/hachures on the lowest contour(s) to indicate a
  closed depression; that is a US federal symbol standard, not the IHO S-4 INT-chart specification.
  Either way, the depression convention is attached to closed low areas, not to any concave contour
  segment. **[verified from document]**
- **Johnson, C. et al.** “7.3: Contour Lines.” In *Introduction to Historical Geology*, Maricopa Open
  Digital Press / LibreTexts, revised 2024.
  URL: https://geo.libretexts.org/Bookshelves/Geology/Introduction_to_Historical_Geology_(Johnson_et_al.)/07:_Geologic_and_Topographic_Mapping/7.03:_Contour_Lines.
  Teaching-level statement of the rule of V's: contour lines form a V when crossing a stream valley and
  the bottom of the V points upstream; hachured contours indicate a closed depression. This is useful as
  map-reading doctrine, but it concerns valley/ridge course direction, not crater-like extremum depth.
  **[verified from document — teaching-level secondary source, not a research standard]**
- **Kweon, I.S. & Kanade, T. (1994).** “Extracting Topographic Terrain Features from Elevation Maps.”
  *CVGIP: Image Understanding* 59(2):171-182. DOI:10.1006/ciun.1994.1011. Public CMU PDF:
  https://publications.ri.cmu.edu/storage/publications/pub_files/pub3/kweon_in_so_1994_1/kweon_in_so_1994_1.pdf.
  They define terrain features through a contour/topographic-change tree and state: “Peaks or pits can
  be defined as a series of closed contours,” distinguished by ascending or descending elevations. Their
  extraction section likewise says peaks and pits are extracted “by finding a series of closed contours”
  from the tree. **[verified from document]**
- **Hu, J., Liu, X. & Wu, B. (2024).** “Detection of terrain feature points from digital elevation
  models using contour context.” *Geocarto International* 39(1):2351904.
  DOI:10.1080/10106049.2024.2351904. Open institutional PDF:
  https://ira.lib.polyu.edu.hk/bitstream/10397/110473/1/Hu_Detection_Terrain_Feature.pdf. Their model
  treats contour names as referring both to lines and to “the area enclosed by the contour lines,” a
  “closed region with the boundary.” Peaks, pits and saddles are then defined by containment/separation
  relationships among self-, higher-, and lower-contour regions. They note that in a DEM their connected
  region boundaries are made “self-closed within the DEM range” by including the DEM boundary, because
  ensuring closure is otherwise a known contour-tree problem. **[verified from document]**
- **Lindsay, J.B. (2016).** “Efficient hybrid breaching-filling sink removal methods for flow path
  enforcement in digital elevation models.” *Hydrological Processes* 30(6):846-857.
  DOI:10.1002/hyp.10648. Author preprint:
  https://jblindsay.github.io/ghrg/pubs/Lindsay-HP-preprint.pdf. Lindsay distinguishes a closed
  topographic depression from a mere one-cell pit or flat area: depressions are “bowl-like features,”
  internally draining, “completely surrounded by grid cells of higher elevations,” with extent defined
  by the outlet/spill elevation. **[verified from document]**
- **Imhof, E. (1982).** *Cartographic Relief Presentation*. The full text was not obtained in this pass.
  Hu et al. 2024 cite Imhof for basic contour-line definitions, but this digest cannot verify what Imhof
  himself says about partial enclosure. **[not found — do not quote directly]**
- **Robinson, A.H. et al.** *Elements of Cartography*. Often used as the textbook citation for the
  “rule of V's” in project notes, but no specific edition/page was verified in this pass. **[not found —
  do not quote directly]**

**Source-backed synthesis.** In formal contour topology, peaks/pits are containment phenomena.
Depression semantics in hydrology are even stricter: an internally draining bowl with a spill/outlet,
not simply a concavity in one contour.

**Leadline inference.** Closure may occur beyond the data window, so an open contour is weaker positive
evidence than a closed contour; it is not evidence that closure is absent.

## D. Surface reconstruction — open bends support axes, but heights are model assumptions

- **Dakowicz, M. & Gold, C.M. (2002).** “Visualizing Terrain Models from Contours — Plausible Ridge,
  Valley and Slope Estimation.” *ISPRS Archives* XXXIV-5/W3, International Workshop on Visualization
  and Animation of Landscape, Kunming, China, 26-28 February 2002. Open PDF:
  https://www.isprs.org/proceedings/XXXIV/5-W3/download/maciej.pdf. They generate crust/skeleton
  structure from sampled contours. Skeleton branches that separate points on the *same* contour remove
  flat triangles, so “ridge and valley lines are readily generated automatically,” and the same is true
  for closed summits. This is direct computational support that a bend or paired parts of one contour
  can reveal an axial feature without requiring a fully closed contour. However, they then say the
  challenge is assigning meaningful elevations. One method follows Thibault & Gold / Blum: height is a
  function of distance from the boundary, with highest elevations at the skeleton crest, “based on the
  idea that all slopes are identical.” Another valley method assigns heights by distance along the valley
  skeleton. These are reconstruction assumptions, not observations of real terrain. **[verified from
  document; proceedings metadata verified from ISPRS index]**
- **Dakowicz, M. & Gold, C.M. (2003).** “Extracting Meaningful Slopes from Terrain Contours.”
  *International Journal of Computational Geometry & Applications* 13(4):339-357.
  DOI:10.1142/S0218195903001220. Journal text not downloaded; the open manuscript above appears to be a
  closely related version. Use it for the method, not for exact journal pagination. **[search-snippet
  only for journal metadata; method verified from open related PDF]**
- **Thibault, D. & Gold, C.M. (2000).** “Terrain Reconstruction from Contours by Skeleton Construction.”
  *GeoInformatica* 4(4):349-373. DOI:10.1023/A:1026509828354. Already digested in the project. Their
  skeleton construction supplies intermediate slope/skeleton elevations for TIN reconstruction; those
  elevations are inferred under monotonic/local-slope assumptions. **[from project docs only in this
  digest; see existing skeleton digest]**
- **Gousie, M.B. & Franklin, W.R. (1998).** “Converting Elevation Contours to a Grid.” *Proceedings,
  8th International Symposium on Spatial Data Handling*, pp. 647-656. Public author PDF:
  https://wrfranklin.org/p/89-vancouver-sdh98-contour-gousie.pdf. They interpolate along gradient lines
  that should cross contours perpendicularly, then fit Catmull-Rom splines through known contour
  crossings. This supports continuation along slope lines as a reconstruction device. It does not state
  that a partial contour wrap implies crater-like radial deepening. **[verified from document]**
- **Hörmann, K., Spinello, S. & Schroeder, P. (2003).** “C1-Continuous Terrain Reconstruction from
  Sparse Contours.” *Proceedings VMV 2003*, pp. 289-297. Public author PDF:
  https://multires.caltech.edu/pubs/TerrRecon.pdf. Already deeply digested in
  `HORMANN_2003_PROFILE_DIGEST.md`. Their model assumes nested, closed C1 contours. In the summit/pit
  region — defined as a region with no interior boundary — they continue inward as `h = h1 + s·d1` (or
  symmetrically for a pit), with `s` a free constant. This is the closest published analogue to
  leadline's closed-ring continuation, but it is a reconstruction choice inside a formally closed case,
  not a hydrographic inference rule for a partial bend. **[from project docs only — see existing digest]**

**Source-backed synthesis.** Computational morphologists use partial contour geometry: V-shaped bends
and same-contour skeleton branches can define ridge/valley axes. The reviewed algorithms then invent or
propagate heights using explicit assumptions.

**Leadline inference.** This supports axial reconstruction hypotheses, but it is weaker and different
evidence than a rule saying real terrain must deepen crater-like inward.

## E. Seafloor morphology — real depressions vary; open forms exist

- **Hillman, J.I.T., Watson, S.J., Maier, K.L., Hoffmann, J.J.L., Bland, K.J., Warnke, F., Pecher,
  I.A., Gorman, A.R., Davy, B., Bull, S. & Woelz, S. (2023).** “The diverse morphology of pockmarks
  around Aotearoa New Zealand.” *Frontiers in Marine Science* 10. DOI:10.3389/fmars.2023.1235928.
  Open access. They use “pockmark” for multibeam features that are “discrete, enclosed depressions,”
  while tracing the term to King & MacLean's small concave, craterlike depressions. This supports the
  intuition that many real seafloor pits are bowl/crater forms. **[verified from document]**
- **King, L.H. & MacLean, B. (1970).** “Pockmarks on the Scotian Shelf.” *GSA Bulletin* 81(10):3141-3148.
  DOI:10.1130/0016-7606(1970)81[3141:POTSS]2.0.CO;2. Abstract: pockmarks are cone-shaped depressions,
  typically 15-45 m diameter and 5-10 m deep. **[search-snippet only]**
- **Macdonald, H.A., Wynn, R.B., Huvenne, V.A.I., Peakall, J., Masson, D.G., Weaver, P.P.E. & McPhail,
  S.D. (2011).** “New insights into the morphology, fill, and remarkable longevity (>0.2 m.y.) of modern
  deep-water erosional scours along the northeast Atlantic margin.” *Geosphere* 7(4):845-867.
  DOI:10.1130/GES00611.1. They identify spoon-, heel-, crescent-, and oval-shaped scours 40-3170 m wide
  and 8-48 m deep. Crescent/spoon forms need not be closed radial bowls in planform, yet they are real
  erosional depressions. **[search-snippet only — abstract/metadata, full text not read]**
**Source-backed synthesis.** Seafloor depressions can be enclosed craters, elongated scours, crescents,
channels, or amalgamated fields.

**Leadline inference.** This prevents a universal morphology rule in either direction. Open or
crescentic depressions may deepen inward, but that geomorphic fact does not turn every partial contour
bend into a crater.

## F. Key question: does partial enclosure justify crater-like inward deepening?

### Evidence for using partial enclosure at all

1. Open contour bends are meaningful map geometry. The teaching-level rule of V's uses the bend of a
   contour crossing a valley to read upstream direction, and hence downstream flow direction. In the
   computational literature, Dakowicz & Gold generate ridge/valley lines from same-contour skeleton
   branches without waiting for a closed contour. Together these support partial-wrap detection of a
   *linear axial feature* and its local slope direction.
2. Hydrographic practice treats linear interpolation between sparse lines as non-authoritative when a
   potential shoal anomaly exists: NOAA requires additional measurement if a charted sounding is much
   shoaler than interpolation. This shows that local extrema can be missed by interpolation; it does not
   by itself validate a shape inference from a contour bend.
3. Real open or crescentic seafloor depressions exist; excluding every non-closed depression would miss
   real morphology.
4. A finite chart/domain clips contours. Since every contour is topologically continuous somewhere, an
   open segment may be part of a loop whose remainder lies outside the data. Closure within the data is
   stronger positive evidence; lack of closure within the data is not evidence that no loop exists.

### Evidence against crater-like radial continuation from partial enclosure alone

1. Formal contour-tree and feature-point literature defines peaks/pits by enclosed regions and nested or
   containing contours. Kweon-Kanade and Hu-Liu-Wu are explicit; Lindsay's depression definition is even
   stronger.
2. Hydrographic standards are asymmetrically concerned with proud hazards. They require search and
   measurement of least depth; they do not say to infer depression depth or shape from contour curvature.
3. Nautical-chart generalization may remove pits while preserving or aggregating peaks. A chart contour
   therefore is not a complete morphological census of depressions.
4. Terrain-reconstruction methods that continue heights inward explicitly call those heights assumptions
   (equal slopes, valley length, distance-to-boundary). They are interpolation/modeling devices, not
   empirical laws.
5. Crater-like radial continuation is stronger than needed for the partial-wrap evidence. A bend most
   directly indicates curvature of the level set and possibly a ridge/valley axis. It does not determine
   the extremum sign (bank versus pit), magnitude, lateral extent, slope decay, or centrality of an
   extremum.

### Verdict

**Verified-source verdict:** partial contour wrap-around can justify treating the location as a
candidate ridge/valley/bank/deep feature, reading local slope direction in favorable cases, and estimating
a slope-line or skeleton-axis continuation as a low-confidence reconstruction hypothesis. It does **not**,
by itself, justify crater-like radial inward deepening. No verified hydrographic, cartographic, or
terrain-reconstruction source found in this pass states that rule. Closed enclosure supports a stronger
extremum interpretation, but even there published continuation formulas are model choices, not measurements.

This narrows `backlog/new/059_invalid_flat_methods_catalog.md` §A7. That file already records the
author-facing doctrine “PARTIAL wrapping sets sign (bank vs pit)” and cites rule-of-V's, Kweon-Kanade,
and Dakowicz-Gold. The sources verified here support a weaker statement: partial wrapping can help
locate and orient a feature axis; sign still requires elevation context or soundings; closure remains
the strong topological extremum cue. The missing Robinson/Imhof citation for a general rule-of-V's
statement remains a research gap.

### Bank/pit mirror doctrine

The sources support two different kinds of mirror symmetry:

1. **Geomorphic/topological symmetry:** peaks and pits, ridges and ravines are dual feature classes in
   contour topology and morphometry. At that abstraction level, bank/pit mirroring is legitimate.
2. **Hydrographic/charting asymmetry:** survey and chart standards are not symmetric. The S-44 feature
   definition is a proud object projecting above the seafloor; least-depth measurement and shoal-biased
   selection are mandatory safety machinery; chart generalization may discard pits while preserving or
   aggregating peaks. Deep soundings exist, but they do not receive mirror-image safety priority.

**Leadline inference.** Use mirror symmetry for geometry and sign detection, not for evidentiary weight
or operational priority. A bank hypothesis may inherit conservative shoal-bias treatment; a pit/deep
hypothesis needs its own measured sounding support and geomorphic/channel context.

## G. Implications for leadline

These are leadline inferences, not source statements.

1. **Keep the closed-ring requirement for strong radial continuation.** The present
   `closedContourContinuationDepth(level, slopeOut, distanceInM, radiusM)` implementation in
   `src/interpolate/closed_contour_guide.cpp` is more defensible as a closed-contour reconstruction
   heuristic than as a general partial-wrap rule. Its taper `distanceInM · (1 - 0.5·distanceInM/radiusM)`
   remains uncited in the literature reviewed here; it should stay marked as a project heuristic.
2. **Do not relax the same machinery to every bend.** A partial wrap should not trigger radial crater
   continuation merely because it encloses angularly or locally. That would convert a weak axial cue
   into an unsupported areal morphology.
3. **If partial wraps are implemented, model them as axes first.** The literature-supported shape is a
   ridge/thalweg/skeleton or slope-line corridor inside the bend, not an all-directions crater. Heights
   along that axis must come from measured soundings where available, or be explicitly low-confidence
   reconstruction values.
4. **Use soundings as amplitude evidence.** Hydrographic practice supports returning to the measured
   least depth for shoals/banks. Leadline's bank amplitude should therefore remain anchored to the
   relevant shallowest visible sounding. For deeps/pits, a deepest sounding can identify a local deep,
   but chart literature gives less safety-driven priority to pits; use a stricter geomorphic or
   channel-context test before shaping them.
5. **No measurement, no strong amplitude.** This is already the 042 doctrine and remains consistent
   with all sources here. Closed or partial geometry can propose a feature; it cannot measure how deep
   or shallow it is.
6. **Respect asymmetry.** Bank/shoal preservation is a safety rule. Depression preservation is not the
   mirror-image safety rule in nautical charting. “Mirror” algorithms are useful geomorphologically but
   must not borrow the authority of shoal bias.
7. **Treat open bends near data boundaries specially.** Because contours may close outside the domain,
   a partial bend at the boundary is weaker than an interior closed ring but not meaningless. Confidence
   should say “possible clipped extremum/axis,” not “pit” or “bank.”
8. **A useful falsifiable implementation distinction:** closed ring → areal extremum hypothesis;
   partial wrap → axial ridge/thalweg or clipped-extremum hypothesis; sounding sign → bank/pit sign;
   measured sounding → amplitude. Keeping these separate prevents detector confidence from being
   laundered into depth confidence.

## H. GLOSSARY coverage and contradictions — notes only

- `GLOSSARY.md` already covers **safe-side / shoal bias**, **ridge / bank**, **deep-bias / shoal-bias**,
  and **medial axis / skeleton**. Those entries are broadly consistent with this digest.
- The glossary's “mirror” language for bank/channel is geomorphologically useful but can overstate the
  hydrographic symmetry. Chart standards make shoal bias normative for safety; deep bias is contextual
  and secondary. A future glossary edit should say that explicitly, but no edit was made here.
- There is no verified glossary-grade citation yet for the strong rule-of-V's wording in backlog §A7.
  Until Imhof/Robinson or another textbook page is verified, the defensible wording is: partial contour
  curvature is evidence for local ridge/valley axis geometry, not proof of a closed extremum.
- No contradiction was found with the existing closed-loop amplitude doctrine in completed task 042:
  measurement/no-op semantics remain correct. The contradiction risk is only in extending crater-like
  continuation to partial wraps without labeling it as a heuristic.

## I. Dead ends / not found

- NOAA *Nautical Chart Manual* primary PDF: not downloaded; the direct NOAA host failed. Bibliographic
  records and text mirrors were found, but only secondary methodological summaries in Skopeliti 2020 /
  Dyer 2024 were verified.
- Imhof 1982 full text: not found in accessible form during this pass.
- Robinson et al. rule-of-V's edition/page: not found.
- No direct source found saying: “a partially enclosing isobath implies crater-like inward deepening.”
  That absence is part of the verdict, not proof that no such source exists anywhere.

## Where this feeds the project

`src/interpolate/closed_contour_guide.{h,cpp}` and the closedContourWeight/ring-bootstrap decisions in
`DECISIONS.md`; `backlog/new/059_invalid_flat_methods_catalog.md` §A7 partial-wrap detector;
`backlog/completed/042_closed_contour_extremum_banks_pits.md` bank/pit amplitude doctrine;
`docs/GEOMORPH_PRINCIPLES.md` bankWeight/radial-dome discussion; future design of any partial-wrap
ridge/thalweg detector. For chart generalization and sounding-selection lineage, continue to use
`CHART_STANDARDS_GENERALIZATION_DIGEST.md`; this file adds the bank/depression detection and
closure-versus-partial-wrap evidence.

---

## H. Mainline reviewer critique (2026-12-11, author-ordered review)

The author ordered this digest critically reviewed rather than accepted. Verdict of the review:
**the citations survive; the verdict section overreaches and partially misframes the doctrinal question.**

1. **The strawman flaw.** The verdict answers "does any source license radial crater deepening WITH
   computable amplitude from partial enclosure" — no, and none was claimed. The actual doctrinal
   question is narrower: given a contour wrapping a deeper area (soundings supply the sign), should the
   reconstruction CONTINUE deepening inward or FLATTEN at the rung? On that question the published
   record is not silent at all:
   - **Anti-terrace doctrine.** Ware 1998 (already in TIN_INTERPOLATION_SMOOTHNESS_DIGEST): flat
     triangles in triangulated contour data are INVALID artifacts requiring correction. "No-op without
     soundings" does not produce neutrality — it manufactures exactly this artifact class. Every
     reconstruction choice is a shape decision; flattening is a choice with no evidential support either.
   - **Topographic reading doctrine.** "Contours always close (except at map edges)" is textbook
     map-reading doctrine (open geology lab manuals, easily verified — the digest's "rule of V's not
     found" is a search miss; the topographic version is standard: contour V-deflections point
     upstream/uphill and mark the continuation of valleys/ridges INWARD of the bend). A partially
     charted wrap is a charting artifact of coverage/generalization, not evidence that the feature ends.
   - **Slope-line monotone doctrine** (Inaba/Gousie, already project-cited): profiles are monotone
     unless evidence says otherwise — continuation along the slope line is the default, flattening
     requires justification.
2. **What the literature genuinely does NOT provide** — and the author's correction never claimed it
   did: amplitude formulas and radial symmetry. The closed-ring continuation taper stays a project
   heuristic; partial wrap contributes axis orientation and the inward-continuation direction, not depth
   magnitude. Amplitude comes from soundings and the strip/slope profile; uncertainty belongs in the
   confidence field (BRIEF §0.5), not in a no-op default.
3. **The mirror-asymmetry section is correct and valuable** — shoal bias is normative safety machinery,
   deep evidence is contextual — but it governs CHARTING practice, not reconstruction fidelity: where
   the chart DOES carry deep evidence, honoring it is fidelity, not unsafe bias.
4. **Net effect on the doctrine recorded in DECISIONS 2026-12-11:** the author's correction survives
   review in axial/monotone-continuation form (partial wrap licenses inward continuation — never
   flattening-by-default), while the digest's useful service is killing any radial-symmetric or
   amplitude-prescriptive reading of "crater". For #191-B this means: profile-warp along the slope
   line is the citable mechanism; crater-like shapes may EMERGE from multi-directional slope lines
   converging into a depression but are not imposed as a radial template.
