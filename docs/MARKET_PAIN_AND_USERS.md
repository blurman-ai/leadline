# The pain and who has it

Researched 2026-12-29 from public sources (English and Chinese web). It informs the film (#259, `../leadline-film`) and the tide work
(#309). Positioning stays as in [BRIEF §0.5](../BRIEF.md): an advisory layer for appraisal and simulation, never
navigation depth.

Limits of this research: open web only; the insides of commercial routing products are closed. The first pass found no
live forum thread; the second, 2026-12-30, found the quotes below. "No such product found" means none surfaced, not that none exists.

## The pain

A chart gives a depth area as a range. A vessel with a 12.5 m draught meets a 10–20 m area, and the whole area counts
as too shallow, although ships cross it daily.

- **ECDIS takes the next deeper contour.** With only 10 m and 20 m contours in the cell, a required 12.5 m becomes a
  20 m safety contour ([Nautical Institute](https://www.nautinst.org/resources-page/safety-contours.html),
  [AMSA](https://amsa.gov.au/node/13166/printable/print)).
- **Crews work around it by hand.** OCIMF advises drawing a manual alarmable No-Go line and lowering the contour
  setting ([OCIMF](https://maritimecyprus.com/wp-content/uploads/2020/11/OCIMF_rec-on-usage-of-ecdis.pdf)).
  The mismatch also produces false alerts
  ([Admiralty](https://www.admiralty.co.uk/understanding-ecdis-beyond-default-30m-safety-contour)).
- **Tidal ports make it worse.** Charted depth is often below the safety contour while the water at the actual tide
  is enough ([Vraga Marine](https://vragamarine.com/ecdis-in-tidal-ports/)). The usual rule is
  safety depth = draught + UKC + dynamic allowance − height of tide.
- **The industry has raised it formally.** INTERTANKO took the setting of safety contour and depth to the IHO
  ([HSSC9 paper](https://legacy.iho.int/mtg_docs/com_wg/HSSC/HSSC9/HSSC9-05.2D_INTERTANKO%20Final.pdf)).
- **Automatic routes inherit it.** Server-side routing runs on a prepared route network plus ENC bathymetry
  ([ChartWorld MyRA](https://chartworld.com/web/on-route/myra/),
  [Auto-Routing](https://www.chartworld.com/web/on-route/auto-routing/)). The author's own field observation is the
  same: where the chart formally forbids a passage that ships use, routes were laid by hand, point to point.
  Generated routes can still contain unrealistic turns
  ([Maritime Executive](https://maritime-executive.com/features/astro-to-ai)).

## In the words of practitioners

Searched 2026-12-30 (English and Chinese; forums, LinkedIn, accident studies). The richest source is the joint
[MAIB/DMAIB ECDIS study](https://assets.publishing.service.gov.uk/media/612e1535e90e07054107585f/ECDIS_Application_and_Usability.pdf) (2021; 155 users on 31 ships), which prints anonymised quotes by rank; "MAIB p." below is
its printed page. Quotes are exact. "Unchecked" means the wording came through a page reader and was not compared with
the raw page: check it before it goes on screen. Not covered: Reddit, Cruisers Forum, most accident reports.

| Problem | Quote | Who, where |
|---|---|---|
| The contour jumps | "you cannot keep 15 m contour everything will be blue" | Second officer, LNG tanker, MAIB p.24 |
| The contour jumps | "We need more contours, so we can fit in all kinds of drafts for all sizes of ships." | Chief officer, oil/chemical tanker, MAIB p.24 |
| The contour jumps | "your otherwise useful alarm is now a nuisance." | David Burch, navigation instructor, [2021](https://davidburchnavigation.blogspot.com/2021/11/depths-contours-soundings-and.html) |
| The contour jumps | "the ECDIS will select the next available contour, the 18.2 meters line, marking the entire area as non-navigable." | Emiliano Caroletti, [LinkedIn 2021](https://www.linkedin.com/pulse/ecdis-safely-navigating-within-safety-contour-emiliano-caroletti-) |
| The line by hand | "the mariner has to draw more or less 50 NM of lines for the entire transit, from the Pilot boarding position to the berth." | Caroletti, same article |
| The line by hand | "add a manual correction to make my safety contour 11 m." | Second officer, LNG tanker, MAIB p.24 |
| The line by hand | "需要NO(Navigating Officer)将深色水深点用人工图画出不可航水域(NGA)" — the navigating officer must draw the no-go areas by hand | Capt. Liao Caiming, tanker master, [54seaman 2019](https://www.54seaman.com/mob/forum/postdetail/id/37985.html) |
| Measured or guessed | "you should not rely on these chartered depths" | Master, product tanker, on CATZOC U charts, MAIB p.23 |
| The tide | "The safety contour does not consider the tide." | Second officer, car carrier, MAIB p.34 |
| The tide | "I am always working outside of what it defines as the safe waters especially in tidal ports" | Chief officer, cruise ship, MAIB p.24 |
| Routes | "When you click on 150 warnings, of which 149 are all fine, you can miss something serious." | Chief officer, cruise ship, on the route check, MAIB p.37 |
| Routes | "put in a series of extra waypoints to force the route to go the right way." | Leisure sailor on Navionics auto-routing, [YBW 2018](https://forums.ybw.com/threads/navionics-auto-routing.497669/); unchecked |

What was not found: a commercial deck officer saying that ECDIS auto-routing is blocked by depth areas; anyone
complaining of guessing where the hand-drawn line goes; first-hand distrust of interpolated depths. The study itself
found that few users understood CATZOC.

The encoded range of a depth area is too broad. The author has seen it close whole straits between islands on
Japanese charts and calls it a very large problem (2026-12-30); film chapter and place: #312. One cause is the set of
standard contours: the Japan Coast Guard [guide](https://www1.kaiho.mlit.go.jp/pic/zushitebiki_20260605.pdf) lists 2, 5,
10, 20, 30 and 200 m, the 30 m one being added only as new surveys come in, so nothing stands between 20 or 30 and 200. Soundings of 50 to 70 m are drawn as
shallow water because the area is encoded 20 to 200 m, and "repeated exposure to conservative shallow-water portrayal
in otherwise navigable waters may gradually desensitise officers" (Capt. Raghu Sharma,
[gCaptain 2026](https://forum.gcaptain.com/t/ecdis-depth-portrayal-how-often-do-we-check-the-underlying-enc-attributes/79014)).

## What exists next to us

| What | Who | How it differs |
|---|---|---|
| High-density ENC, 1 m contours | Hydrographic offices; [SevenCs](https://www.sevencs.com/enc-production-tools/enc-bathymetry-plotter/), [CARIS](https://ihr.iho.int/articles/semi-automated-generation-of-depth-contours-for-encs/) tooling | Built from a real survey, port by port ([IHO S-65 Annex A](https://iho.int/uploads/user/pubs/standards/s-65/S-65%20Annex%20A_Ed%201.1.0_Final.pdf)) |
| S-102 surfaces, S-129 UKC | IHO, [NOAA](https://content.govdelivery.com/accounts/USNOAANOS/bulletins/4076434) | Need a survey; type-approved S-100 ECDIS expected about 2028, mandatory for new installations from 2029 ([SAFETY4SEA](https://safety4sea.com/s-100-ecdis-implementation-timeline-key-dates-for-operators-and-ecdis-manufacturers/)) |
| Automatic route planning | ChartWorld MyRA, [Wärtsilä Navi-Planner](https://www.wartsila.com/marine/products/marine-navigation-solutions/navi-planner), [ECDIS-Link](https://get-enc.com/features/auto-routing) | Route network and chart bands; no surface between contours |
| Satellite-derived bathymetry | [TCarta](https://www.hydro-international.com/content/news/tcarta-launches-sdb-solution-to-enhance-nautical-charts-in-shallow-waters), EOMAP | Real data, shallow clear water only, not for direct navigation use |
| Dynamic under-keel clearance | [OMC DUKC](https://aapa.files.cms-plus.com/SeminarPresentations/2016Seminars/2016CargoOptimization/Capt%20Pearce.pdf), 25 ports by the vendor's count | Sold to ports; needs survey and met-ocean data |

People pay to resolve a depth band where a survey exists. In Cairns a prototype with 1 m contours let a class of
cruise ships enter the port
([AHO](https://legacy.iho.int/mtg_docs/com_wg/ENCWG/ENCWG3/ENCWG3-5.2.1_AHO_experience_producing_HD_Bathymetric_ENCs.pdf));
Milford Haven gained navigable space
([Admiralty](https://www.admiralty.co.uk/news/supporting-precision-navigation-milford-haven)).
Where no survey is published, the gap stays. No product was found that densifies between charted contours while
keeping the chart exact.

## Who could use it

1. **Makers of automatic routing and voyage planning.** Their pain is the hand-kept route network in port approaches.
   The most likely buyer. The output must be framed as a route proposal that a person checks.
2. **Simulator makers and V&V benches for autonomous vessels.** They need a plausible seabed and carry no grounding
   liability. Wärtsilä's [Model Wizard](https://www.wartsila.com/marine/products/simulation-and-training/simulation-development-tools/model-wizard)
   already builds a seabed from charts; Rheinmetall described a similar pipeline
   ([ITEC paper](https://cdn.asp.events/CLIENT_Clarion__96F66098_5056_B733_492B7F3A0E159DC7/sites/itec-2024/media/libraries/2018-presentations/Paper-Joachim-Hahn.pdf)).
   The easiest sale.
3. **Autonomous-navigation developers.** Published planners grid ENC soundings with inverse distance weighting or
   splines ([MDPI 2025](https://www.mdpi.com/2077-1312/14/7/603), [USV safe depth](https://doi.org/10.3390/app9163228),
   [δ-corridor](https://doi.org/10.3390/electronics15194539)) and say that contours 2–30 m apart are too coarse
   ([DQN coastal planning](https://www.researchgate.net/publication/380728726_Optimal_path_planning_for_a_ship_in_coastal_waters_with_deep_Q_network)).
4. **Not ports and pilots.** They have their own surveys.
5. **Not masters on the bridge.** They may not navigate on uncertified depth.

## The second audience: CAD-kernel employers in China

The film also serves as a portfolio for a developer of a geometric kernel.

- A June 2026 Chinese article says the domestic kernels (ZWSoft Overdrive, Huatian DGM, Jiushao AMCAX) are still
  weak in algorithm robustness and numerical stability on non-ideal geometry
  ([china.com](https://mtz.china.com/touzi/2026/0614/241237.html)).
- That is what this project shows: exact predicates, degenerate cases, constrained triangulation, curved patches and
  surface–plane sections.
- Advertised pay for kernel algorithm roles is about 30–65 thousand CNY a month
  ([Liepin](https://www.liepin.com/zpjhjssfgcs1f2i/)); CrownCAD's maker hires for kernel algorithms
  ([Huayun 3D](https://jobcareer.sdu.edu.cn/eweb/jygl/index.so?modcode=jygl_zpxxck&subsyscode=zpfw&type=ssoViewZpxx&id=XvBQ2JUhATcvYSdqDiFoik)).
  These are listed figures, not paid ones.
- YouTube does not open in China. Deliver on Bilibili or as a file, with Chinese subtitles.

## What follows

- The film opens with the pain, not with "the space between chart lines": the chart says no, ships go here daily.
- Tide is part of the same story: a band cannot give a tidal window, a surface can. See #309.
- Two cuts from the same shots: a navigation cut and a geometry-engine cut. See #259.
