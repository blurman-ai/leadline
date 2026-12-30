# The Chart Says No — navigation film

**English screenplay, about 3:30, in feet.** Gate 1 of [the film rules](../../docs/FILM.md); premise in
[PREMISE.md](PREMISE.md).

**What the film shows.** Six problems a navigator has with a depth band on a chart, each from a public source, and
what the program gives for each. Every chapter has the same three beats: the problem in the navigator's words with
its source, the program's answer on the chart, and one line "You get".

| # | The problem | Source | You get |
|---|---|---|---|
| 1 | The safety contour jumps to the next charted contour and a whole band becomes no-go | [Nautical Institute](https://www.nautinst.org/resources-page/safety-contours.html), [AMSA](https://amsa.gov.au/node/13166/printable/print) | Contours every metre between the charted ones |
| 2 | One wide band closes a whole strait although the soundings inside it are deep | The author's observation on Japanese charts; [Capt. R. Sharma](https://forum.gcaptain.com/t/ecdis-depth-portrayal-how-often-do-we-check-the-underlying-enc-attributes/79014) | Depth inside a wide band, taken from its own soundings |
| 3 | Crews draw their own no-go line by hand | [OCIMF](https://maritimecyprus.com/wp-content/uploads/2020/11/OCIMF_rec-on-usage-of-ecdis.pdf) | A draft of that line, shaped by the rules of the seabed |
| 4 | Nobody can tell what in a model is measured and what is guessed | The objection to any modelled depth; [BRIEF §0.5](../../BRIEF.md) | Every depth marked charted, bounded or assumed |
| 5 | In a tidal port the chart says no while the tide gives enough water | [Vraga Marine](https://vragamarine.com/ecdis-in-tidal-ports/) | Tidal windows for a draught, by the band and by the surface |
| 6 | Automatic routes read the same bands, so routes there are laid by hand | [ChartWorld](https://www.chartworld.com/web/on-route/auto-routing/); the author's field observation | A route proposal for a person to check |

Sources, the practitioners' quotes used as chips and their limits:
[the pain and who has it](../../docs/MARKET_PAIN_AND_USERS.md#in-the-words-of-practitioners).

**Place.** Cooper River above Charleston, NOAA ENC US5SC1LO, the bend at (2100, 5305) m: opening, chapters 1, 4, 5, 6
and the close. Chapter 2 is Favorite Channel, Alaska, US4AK5RJ
([#312](../../backlog/new/312_strait_closed_by_a_wide_band.md)). Chapter 3 leaves for the channel of US5LMOEE and the shore
of Lituya Bay (US5AK1NB).

**Numbers.** Run `data/film259_cinematic/cooper_18ft` and [#309](../../backlog/completed/309_tide_window_appraisal.md);
channel pair from [#303](../../backlog/completed/303_channel_surface_remaining_folds.md). Shot scripts read them.

| Quantity | Value |
|---|---|
| Draught, margin, depth needed | 18 ft, 3 ft, 21 ft (6.40 m) |
| Chart depth band at the bend | 18 to 30 ft (5.4 to 9.1 m) |
| Reconstructed depth at the bend | 25.3 ft (7.71 m), confidence 0.09, Caution |
| Band opens above | +3.3 ft (+1.00 m); first window 1 January 2027, 06:46–11:29 UTC |
| Surface corridor | open at every predicted level in January 2027, Caution, never Go |
| Channel of US5LMOEE, same position | 3.6 m → 5.1 m, about 12 → 17 ft |

## 0 · 00:00–00:15 · The chart says no

**Picture.** `PLAN` of the bend. A ship outline at the start, the terminal marked. The depth band across the river
turns red. The marker drops on the bend.

**Voice.**

> The chart says no. This ship needs twenty-one feet of water. The chart offers a band: eighteen to thirty. Six
> problems follow from that band. Here is what we do about each.

**On screen.** Cooper River, South Carolina · NOAA ENC US5SC1LO · 18 ft draught + 3 ft under the keel.

## 1 · 00:15–00:45 · The safety contour jumps

**Problem chip.** "you cannot keep 15 m contour everything will be blue" — second officer, LNG tanker; MAIB/DMAIB ECDIS
study, 2021.

**Picture.** `PLAN`, locked. The 18 ft and 30 ft contours light up; a 21 ft tick sits between them with no line to
follow. The safety contour snaps to 30 ft and the whole band is red. Tilt to `OBLIQUE` and stop: the seabed rises
between the charted marks, which stay gold. Back to the locked `PLAN`: computed contours appear one per metre, and
the red shrinks to the water shallower than 21 ft.

**Voice.**

> Problem one. Your ECDIS can only use charted contours. Need twenty-one feet, and it jumps to thirty. The whole band
> turns into no-go. We rebuild the seabed between the charted depths. Then we draw the contours the chart leaves out.
> The no-go shrinks to where it is shallow.

**You get.** Contours every metre between the charted ones.

## 2 · 00:45–01:17 · One band closes a strait

**Problem chip.** "conservative shallow-water portrayal in otherwise navigable waters" — Capt. Raghu Sharma, 2026.

**Picture.** Labelled change of place: Shelter Island, Alaska. `PLAN`, locked, Favorite Channel to the east of the island
and Saginaw Channel to the west. One depth area lies across both; its encoded range appears on it, 18 to 300 ft. The
check trusts the shallow end and both channels turn red. Then the soundings inside the area light up with their
numbers. Tilt to `OBLIQUE` with the island and the mainland in view and stop: the surface is built through those
soundings. Back to the locked `PLAN`: the red retreats to the shores, the route line runs through Favorite Channel, and
its few amber stretches stay visible.

**Voice.**

> Problem two. Sometimes the band is enormous. Here one depth area runs from eighteen to three hundred feet. The check
> trusts the eighteen. So both channels round this island are closed. Yet ships use this one to reach Skagway. Most
> soundings inside the band are deep. We carry them into a surface. The channel opens where the chart itself shows deep
> water.

**On screen.** Favorite Channel, Alaska · NOAA ENC US4AK5RJ · area 18–300 ft (5.4–91.4 m) · 28 ft draught + 5 ft. On the
route: least depth 60 ft (18.2 m), least confidence 0.50, Caution on 1.2 % of it. Run and limits:
[#312](../../backlog/new/312_strait_closed_by_a_wide_band.md). Source of the Skagway line: Coast Pilot 8, ch. 9.

**You get.** Depth inside a wide band, taken from its own soundings.

## 3 · 01:17–01:57 · The line drawn by hand

**Problem chip.** "the mariner has to draw more or less 50 NM of lines" — E. Caroletti, 2021.

**Picture.** `PLAN` of the bend: a hand draws a no-go line through the band, hesitating. Then three pairs, each
without → with on a locked camera, ten seconds each, each labelled with its chart:

1. US5LMOEE, `SECTION` along the channel: flat triangles leave a shelf; the bed follows the channel between two
   soundings. 12 ft → 17 ft at one marker.
2. Lituya Bay, `SECTION` from the shore: a bump between two contours; a slope that only goes down.
3. Lituya Bay, `OBLIQUE` with the land: contours crowd off the headland and spread in the bay.

Return to the bend: the computed contour lies where the hand hesitated.

**Voice.**

> Problem three. Crews fix the band by hand: they draw their own line. Where should it run? The seabed has habits. A
> channel keeps its bed between two soundings. The bottom falls steadily from the shore, without bumps. It drops
> steeply off a headland and gently in a bay. We build those habits into the surface. So the computed contour is a
> reasoned draft of your line.

**You get.** A draft no-go line, shaped by the rules of the seabed.

## 4 · 01:57–02:22 · What is measured and what is guessed

**Problem chip.** "you should not rely on these chartered depths" — master, product tanker; MAIB/DMAIB ECDIS study, 2021.

**Picture.** `OBLIQUE` of the bend, locked. The depth colours give way to the confidence colours, one class at a
time with its legend line: green, amber, red with hatching. Then the marker: its depth and its confidence.

**Voice.**

> Problem four. How much of this is guessed? We show it on the surface itself. Green: charted data right here.
> Amber: held between charted data. Red hatching: assumed. At this bend our depth is an assumption. So the program
> says caution, never go.

**On screen.** At the marker: 25.3 ft · confidence 0.09 · Caution.

**You get.** Every depth marked charted, bounded or assumed.

## 5 · 02:22–02:54 · The tide

**Problem chip.** "The safety contour does not consider the tide." — second officer, car carrier; MAIB/DMAIB ECDIS
study, 2021.

**Picture.** `SECTION` at the marker, locked, bottom fixed. Ship, keel, the 3 ft line. Two gauges under the keel:
band and surface. Start at high water; water and ship go down together. Pause when the band gauge meets the line.
A small tide curve shows the band's window as a bar.

**Voice.**

> Problem five. In a tidal port the chart says no at low water. When is there enough? Watch the water fall under
> the same ship. By the chart band, the window is under five hours. By the surface, a corridor stays open at every
> level. It is still marked caution.

**On screen.** 1 January 2027 · NOAA predictions, station 8664022, downriver of the bend · band window
06:46–11:29 UTC.

**You get.** Tidal windows for your draught, by the band and by the surface.

## 6 · 02:54–03:17 · The route laid by hand

**Problem chip.** "put in a series of extra waypoints to force the route" — a sailor on chart auto-routing, 2018. Check
the wording on the page before use; no commercial officer was found saying this, so the vendor line may replace it.

**Picture.** The `PLAN` of scene 0, locked. On the band layer the route line stops at the bend and a hand places
waypoints one by one. Switch the layer to the surface: the route check runs the line through to the terminal, with
the weak stretches hatched.

**Voice.**

> Problem six. Automatic routing reads the same bands. Where the band says no, somebody lays the route by hand. On
> the surface, the check finds a corridor to the terminal. It hands you a candidate, with its weak stretches marked.

**You get.** A route proposal for a person to check.

## 7 · 03:17–03:32 · What you get

**Picture.** The same `PLAN`. The four results stay on it together: the metre contours, the draft line, the tide
bar, the route. The opened strait stands as a small inset. The six "You get" lines stand in a column. Credits over the frame.

**Voice.**

> Contours at your depth. Straits the band had closed. A draft no-go line. Tidal windows. A route candidate. Each with its confidence, from the
> chart you already have. For appraisal and simulation, not for navigation.

**Credits.** [NOAA electronic charts](https://www.charts.noaa.gov/ENCs/ENCs.shtml) US5SC1LO, US5LMOEE, US5AK1NB ·
[NOAA tide predictions, station 8664022](https://tidesandcurrents.noaa.gov/noaatidepredictions.html?id=8664022) ·
sources of the six problems as in the table above.
