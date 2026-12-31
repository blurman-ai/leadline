# The Chart Says No — navigation film

**English screenplay, about 3:50, in feet.** Gate 1 of [the film rules](../../docs/FILM.md); premise in
[PREMISE.md](PREMISE.md).

**What the film shows.** Five problems a navigator has with a depth band on a chart, each from a public source, and
what the program gives for each. Every chapter has the same three beats: the problem in the navigator's words with
its source, the program's answer on the chart, and one line "You get".

| # | The problem | Source | You get |
|---|---|---|---|
| 1 | The safety contour jumps to the next charted contour and a whole band becomes no-go | [Nautical Institute](https://www.nautinst.org/resources-page/safety-contours.html), [AMSA](https://amsa.gov.au/node/13166/printable/print) | Contours every 3 ft between the charted ones |
| 2 | One wide band closes a whole strait although the soundings inside it are deep | The author's observation on Japanese charts; [Capt. R. Sharma](https://forum.gcaptain.com/t/ecdis-depth-portrayal-how-often-do-we-check-the-underlying-enc-attributes/79014) | Depth inside a wide band, taken from its own soundings |
| 3 | Crews draw their own no-go line by hand | [OCIMF](https://maritimecyprus.com/wp-content/uploads/2020/11/OCIMF_rec-on-usage-of-ecdis.pdf) | A draft of that line, shaped by the rules of the seabed |
| 4 | Nobody can tell what in a model is measured and what is guessed | The objection to any modelled depth; [BRIEF §0.5](../../BRIEF.md) | Every depth marked charted, bounded or assumed |
| 5 | A loaded ship must leave the port. The chart closes the way, so the officer draws no-go lines by hand with the tide and hops from depth to depth | [Vraga Marine](https://vragamarine.com/ecdis-in-tidal-ports/), [INTERTANKO](https://maritimecyprus.com/wp-content/uploads/2021/12/00-INTERTANKO-Guide-to-Safe-Navgation-2nd-edition-2021.pdf), [E. Caroletti](https://www.linkedin.com/pulse/ecdis-safely-navigating-within-safety-contour-emiliano-caroletti-) | The go area from berth to sea at the hour of departure |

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
| Reconstructed depth at the bend | 26.0 ft (7.94 m), confidence 0.16, Caution |
| Band opens above | +3.3 ft (+1.00 m); first window 1 January 2027, 06:46–11:29 UTC |
| Surface corridor | open at every predicted level in January 2027, Caution, never Go |
| Channel of US5LMOEE, same position | 12 → 19 ft (`section.py`, x = 3600 m) |
| Real cargo ship at the bend, display points of its track in refused faces | 19 of 147 by the band, 6 of 147 by the surface (`shot.py`) |

## 0 · 00:00–00:15 · The chart says no

**Covers.** SHIP, DATA, G1, PORT

**Picture.** `PLAN` of the river from the berth to the sea. A real cargo ship, 119 m, has loaded at the berth and leaves on
16 July 2024. The go area by the chart is one plain colour. It breaks at the bend: the depth band across the river turns red
and the marker drops there. The ship's recorded track runs through the break.

**Voice.**

> This ship is loaded and must leave the port. The chart says no. Between the berth and the sea lies one depth band:
> eighteen to thirty feet. Yet the ship went out. Five problems follow from that band. Here is what we do about each.

**On screen.** Cooper River, South Carolina · NOAA ENC US5SC1LO · 18 ft draught + 3 ft under the keel.

## 1 · 00:15–00:45 · The safety contour jumps

**Covers.** PB1, G1, DATA

**Problem chip.** "you cannot keep 15 m contour everything will be blue" — second officer, LNG tanker; MAIB/DMAIB ECDIS
study, 2021.

**Picture.** `PLAN`, locked. The 18 ft and 30 ft contours light up; a 21 ft tick sits between them with no line to
follow. The safety contour snaps to 30 ft and the whole band is red. Tilt to `OBLIQUE` and stop: the seabed rises
between the charted marks, which stay gold. Back to the locked `PLAN`: computed contours appear every 3 ft, and
the red shrinks to the water shallower than 21 ft.

**Voice.**

> Problem one. Your ECDIS can only use charted contours. Need twenty-one feet, and it jumps to thirty. The whole band
> turns into no-go. We rebuild the seabed between the charted depths. Then we draw the contours the chart leaves out.
> The no-go shrinks to where it is shallow.

**You get.** Contours every 3 ft between the charted ones.

## 2 · 00:45–01:17 · One band closes a strait

**Covers.** PB2, SHIP, DATA

**Problem chip.** "conservative shallow-water portrayal in otherwise navigable waters" — Capt. Raghu Sharma, 2026.

**Picture.** Labelled change of place: Shelter Island, Alaska. `PLAN`, locked, Favorite Channel to the east of the island
and Saginaw Channel to the west. One depth area lies across both; its encoded range appears on it, 18 to 300 ft. The
check trusts the shallow end and both channels turn red. The track of a real cruise ship, 18 July 2019, draws itself in yellow
straight across the red. Then the soundings inside the area light up with their
numbers. Tilt to `OBLIQUE` with the island and the mainland in view and stop: the surface is built through those
soundings. Back to the locked `PLAN`: the red retreats to the shores and Favorite Channel lies open. The same yellow
track now runs over open water. The program does not lay routes.

**Voice.**

> Problem two. Sometimes the band is enormous. Here one depth area runs from eighteen to three hundred feet. The check
> trusts the eighteen. So both channels round this island are closed. Yet ships use this one to reach Skagway. Most
> soundings inside the band are deep. We carry them into a surface. The channel opens where the chart itself shows deep
> water.

**On screen.** Favorite Channel, Alaska · NOAA ENC US4AK5RJ · area 18–300 ft (5.4–91.4 m) · 28 ft draught + 5 ft. Under
the ship's track: least depth 64 ft (19.5 m), none of it refused, Caution on 4.6 % of it, least confidence 0. Traffic: 276
northbound passages by ships of 100 m or more in 94 summer days of 2017 and 2019, against 44 by Saginaw Channel.
AIS from MarineCadastre; its use wording is to be checked before the film is published. Run and limits:
[#312](../../backlog/new/312_strait_closed_by_a_wide_band.md). Source of the Skagway line: Coast Pilot 8, ch. 9.

**You get.** Depth inside a wide band, taken from its own soundings.

## 3 · 01:17–02:35 · The line drawn by hand

**Covers.** PB3, S1, P1, L6, P2, P3, P8, P6, L1, L5, P5, S4, G1, DATA, LIT, METHODS, NOAI

**Problem chip.** "the mariner has to draw more or less 50 NM of lines" — E. Caroletti, 2021.

**Picture.** The question is where the seabed runs between charted points. Each rule is one shot of six to nine seconds; the
gold data never moves; red is the surface without the rule. The literature behind the rule stands in the corner.

| Shot | Place and view | What the viewer sees | Literature |
|---|---|---|---|
| Elastic sheet | Four charted points | Two flat triangles fold; the sheet between the same points settles | Smith & Wessel 1990 |
| No false trough, P1 | Lituya Bay, `SECTION` | Behind the shelf break a trough 27 ft too deep closes | Fritsch & Carlson 1980 |
| No invented pit, L6 | Lituya Bay, `SECTION` | A pit 71 ft deeper than anything beside it disappears | Smith & Wessel 1990 |
| Shore profile, P2 | Lituya Bay, `SECTION` | The bottom levels off, up to 29 ft deeper than straight lines between the same soundings | Dean 1991 |
| Headland and bay, P3 | Lituya Bay, `OBLIQUE` with the land | Contours crowd off the headland and spread in the bay | Munk & Traylor 1947 |
| Two shores, one scale, P3 | Lituya Bay, two `SECTION`s from the shore | 900 ft off the headland 287 ft of water, in the bay 63 ft | Munk & Traylor 1947 |
| Along the shore, P8 | Lituya Bay, `CLOSE` | Red and white contours: the line moves by up to 32 m | Merwade, Maidment & Goff 2006 |
| Channel bed, P6 | US5LMOEE, `OBLIQUE`, two states | Flat triangles cut the channel off; the bed follows it | Thibault & Gold 2000 |
| The cut | US5LMOEE, `SECTION` across | 12 ft becomes 19 ft between the same two charted contours | Thibault & Gold 2000 |
| Landforms, L1, L5, P5 | Lituya Bay, `OBLIQUE` | The deep axis draws itself; a bank and a pit get their names | Thibault & Gold 2000 |
| Water drop, S4 | Lituya Bay, same camera | The water falls 120 ft; its new shoreline is the 120 ft contour | — |
| The methods | The sheet of squares | Every method as a small drawing with its source; one line: deterministic methods only, no AI inside | On each square |

The steepness of a headland is already in the spacing of the charted contours, so the shot shows the shape and its numbers
and not a rule switched off and on ([#316](../../backlog/new/316_headland_rule_reads_one_vertex.md)). Every section runs through the soundings it shows.

**Voice.**

> Problem three. Crews fix the band by hand: they draw their own line. Where should it run? Flat triangles between the
> soundings fold. An elastic sheet settles. But the seabed has habits, and we build them in. Behind a shelf break the
> bottom keeps going down. Where nothing was sounded, there is no pit. The shore is steep near the land and gentle
> offshore. A headland drops off; a bay lies flat. The bottom runs along the shore, not across it. A channel keeps its
> bed. Here is its section, and here is the whole bay: its deep axis, a bank, a pit. Drop the water, and the new
> shoreline is a contour. Every step is published mathematics. There is no AI inside. The same chart always gives the
> same seabed. So the computed line is a reasoned draft of yours.

**You get.** A draft no-go line, shaped by the rules of the seabed.

## 4 · 02:35–03:00 · What is measured and what is guessed

**Covers.** PB4, C1, DATA

**Problem chip.** "you should not rely on these chartered depths" — master, product tanker; MAIB/DMAIB ECDIS study, 2021.

**Picture.** `OBLIQUE` of the bend, locked. The depth colours give way to confidence: one unbroken scale from guessed to measured,
each zone flowing into the next. Charted isobaths and soundings stay in gold. Then the marker: its depth and its confidence.

**Voice.**

> Problem four. How much of this is guessed? We show it on the surface itself. Green lies on the charted data. Away from
> it the colour fades to red. Nothing jumps; confidence fades. The side creeks are mostly guessed. So the program
> says caution there, never go.

**On screen.** At the marker: 26.0 ft · confidence 0.16 · Caution.

**You get.** Every depth marked charted, bounded or assumed.

## 5 · 03:00–03:32 · Out of the port with the tide

**Covers.** PB5, C3, SHIP, DATA, PORT, GO

**Problem chip.** "The safety contour does not consider the tide." — second officer, car carrier; MAIB/DMAIB ECDIS
study, 2021.

**Picture.** `SECTION` through the charted soundings on the shoal side of the ship's track, 23, 24 and 27 ft, up to 37 m from it; locked, bottom
fixed. The ship is the real one, 119 m, in true length against the seabed. Start at high water; water and ship go down together. Pause when
the needed 21 ft meet the charted band of 18 ft. A small tide curve shows the band's windows as bars.

**Voice.**

> Problem five. In a tidal port the chart says no at low water. When is there enough? Watch the water fall under
> the same ship. By the chart band, the window is under five hours. By the surface, a corridor stays open at every
> level. It is still marked caution.

**On screen.** 1 January 2027 · NOAA predictions, station 8664022, downriver of the bend · band window
06:46–11:29 UTC.

**You get.** Tidal windows for your draught, by the band and by the surface.

## 6 · 03:32–03:50 · What you get

**Covers.** FINE, SHIP, CRED, DATA, PORT, GO, NOAI

**Picture.** The first frame again, same camera, in two halves. By the chart: the go area broken at the bend. By the rebuilt
seabed: the go area whole from the berth to the sea, computed contours in it, the track of the same ship inside it. Then the closing
card with the sources and the line "Deterministic methods only. No AI inside."

**Voice.**

> Contours at your depth. Straits the band had closed. A draft no-go line. Tidal windows. Each with its confidence, from the
> chart you already have.

**Credits.** [NOAA electronic charts](https://www.charts.noaa.gov/ENCs/ENCs.shtml) US5SC1LO, US5LMOEE, US5AK1NB ·
[NOAA tide predictions, station 8664022](https://tidesandcurrents.noaa.gov/noaatidepredictions.html?id=8664022) ·
sources of the five problems as in the table above. The closing card also names the land (USGS 3DEP), the tracks
(AIS, MarineCadastre) and the six works of chapter 3.
