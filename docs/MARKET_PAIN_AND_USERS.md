# The pain and who has it

Researched 2026-12-29 from public sources (English and Chinese web). It informs the film (#259) and the tide work
(#309). Positioning stays as in [BRIEF §0.5](../BRIEF.md): an advisory layer for appraisal and simulation, never
navigation depth.

Limits of this research: open web only; the insides of commercial routing products are closed; no live forum thread
(gCaptain, Reddit) was found. "No such product found" means none surfaced, not that none exists.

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
