# 312 — A strait closed by one wide depth band, on a Japanese chart

- Stage: showcase; status: new.
- Module: film (#259), navigation film, chapter 2; route appraisal.
- Depends on: none.
- Complexity: medium.
- Filed: 2026-12-30 by the author's request.

## Why

A depth area is encoded as one range. Where the range is very wide, 20 to 200 m for example, a check that trusts its
shallow end closes the whole area, although the soundings inside it read 50 to 70 m. The author has seen this on
Japanese charts: whole straits between islands become impassable for that reason alone (author, 2026-12-30). A
practitioner describes the same portrayal on ENCs:
[Capt. Raghu Sharma, 2026](https://forum.gcaptain.com/t/ecdis-depth-portrayal-how-often-do-we-check-the-underlying-enc-attributes/79014).
More in [the pain and who has it](../../docs/MARKET_PAIN_AND_USERS.md#in-the-words-of-practitioners).

The author calls it a very large problem. The navigation film gives it a chapter, and the chapter needs a real place.

## Question

On which Japanese ENC does one wide depth band close a strait between islands, and what does the program give there?

## Done when

- [ ] A list of candidate places from Japanese ENCs (the corpus and `data/` hold `JP*` cells; more may be converted
      with `tools/enc_to_chart.py`): chart, position, the encoded range of the area, the soundings inside it, the width
      of the strait. Found by a search over the charts, not by eye alone.
- [ ] For the best one or two: `leadline route` through the strait for a stated draught and margin in the three modes
      (raw band, naive, surface). The band must refuse and the surface must give a way; if it does not, say so.
- [ ] The confidence along that way, and the status (Go or Caution). Soundings inside the band should make it better
      supported than the Cooper River bend; report the number, whatever it is.
- [ ] A check that the place is one ships use, from a public source, or the plain statement that it was not checked.
- [ ] Two stills on one camera, band and surface, in `gates/312_wide_band_strait/`, and the numbers for the
      [screenplay](../../gates/259_film/NAVIGATION_SCREENPLAY.md), whose chapter 2 holds placeholders until then.
- [ ] Whether the seabed rules of chapter 3 can be shown on the same chart, so that the film needs no fourth place.

## First search, 2026-12-30

A scan of every depth area in the six Japanese cells held in `data/enc/crossband/` (2590 areas), with the soundings
inside each. Corridors below are a grid search between soundings, not `leadline route`; no surface was built.

- **No sounded area is encoded 0–50 or 0–200.** The wide ranges present are 20–200 m (JP54NC8H: 17 areas, JP54NC8J: 9,
  JP34NC8G: 3) and 30–200 m. So the band refuses only a ship that needs more than 20 m, a draught of about 18 m or more.
- **The 0–200 areas of JP34NC8G hold no soundings.** They are placeholders: the chart's caution says bathymetry is
  omitted and a larger-scale cell should be used. One fills the O-Shiba strait at Akitsu (34.287 N 132.800 E, 398 m wide,
  RCID 804). We hold no larger-scale cell for it.
- JP54MONC and JP54MOND have nothing deeper than 10–20 m.

| Place | Cell, RCID | Position | Range, area | Soundings: count, min / median / max | Strait | Port |
|---|---|---|---|---|---|---|
| Off Kikuma, Imabari | JP54NC8J 1537 | 34.054 N 132.825 E | 20–200 m, 18.3 km² | 439: 20.1 / 27 / 50 m | none, open coast | Sea berth and dolphins at the edge |
| Between Etajima and Higashi-Nomi | JP54NC8H 4571 | 34.164 N 132.422 E | 20–200 m, 11.3 km² | 204: 20.2 / 27 / 54 m | 1130 m | Kanokawa sea berth, 460 m outside |
| Kurushima Strait, Namikata | JP54NC8J 1963 | 34.125 N 132.902 E | 20–200 m, 55.6 km² | 699: 20.3 / 40 / 132 m | 640–950 m | Namikata sea berth |
| Off Iwakuni and Otake | JP54NC8H 1480 | 34.166 N 132.324 E | 20–200 m, 180 km² | 603: 21 / 27 / 48 m | 4.1 km | Harbour limits of Iwakuni and Otake |
| Mitarai, Osaki-Kami to Okamura | JP54NC8J 1960 | 34.203 N 132.869 E | 20–200 m, 3.7 km² | 187: 20.1 / 28 / 54 m | 903 m | Mitarai, a small harbour |

- **Kikuma** has the best ship: a [shipping-data page](https://shipnext.com/port/kikuma-jpkik-jpn) gives the sea berth a
  20 m maximum draught. Draught 19.5 m plus 2 m needs about 22 m; the band starts at 20 and refuses; a 5 km corridor from
  the west edge keeps clear of every sounding under 22 m. It is not a strait.
- **Etajima** is the strait with a port, but the corridor stops 735 m short of the berth, which lies in 10–20 m water.
- **Kurushima** is the best-known place with the deepest soundings; no ship of 19 m draught is known to use it.

Open: none of these is the picture the author described, a strait closed outright; that needs cells we do not hold.
No free source of Japanese cells was found ([JHA](https://jha.or.jp/en/jha/purchase/enc.html) sells them, S-63
encrypted). The repository does not record where the six cells came from: settle that before they appear in a film.

## Second search, 2026-12-30: NOAA charts

3,080 cells of usage bands 3 to 5 (Alaska, Washington, Maine, Hawaii, Puerto Rico and the Virgin Islands, Southeast US,
Pacific islands) were scanned for one depth area that cuts the water in two at 8, 12 or 15 m needed. Not scanned:
Oregon, California, the rest of the East and Gulf coasts, bands 1 and 2.

**Chosen for the film: Favorite and Saginaw Channels round Shelter Island, north of Juneau, US4AK5RJ (edition 2,
1:45,000).** One area encoded 5.4 to 91.4 m (18 to 300 ft), 101.5 km², holds 397 soundings, 6.0 / 38 / 91 m. It closes
both channels. [Coast Pilot 8, ch. 9](https://nauticalcharts.noaa.gov/publications/coast-pilot/files/cp8/CPB8_C09_WEB.pdf)
on Favorite Channel: "It is the channel used by vessels going from Stephens Passage to upper Lynn Canal points and
Skagway."

**Second: the mouth of Rudyerd Bay, Misty Fjords, US4AK5IP (edition 1, 1:45,000).** One area of 5.4 to 182.8 m spans the
only entrance, 0.95 km wide; 10 soundings at the narrows, 24 / 55 / 135 m. A fjord mouth, not a strait between islands.

`leadline route`, run twice independently, defaults, margin 1.5 m, water at chart datum:

| Passage, draught | Raw band | Naive | Leadline surface |
|---|---|---|---|
| Favorite, 8.5 m | no route | 25.6 km, least depth 15.5 m | 24.6 km, least depth 18.2 m, least confidence 0.50, 1.2 % Caution |
| Favorite, 11 m | no route | same | same |
| Rudyerd, 8.5 m | no route | no route | 6.7 km, least depth 12.5 m, least confidence 0.53, 2.1 % Caution |
| Rudyerd, 11 m | no route | no route | same, 0.03 m to spare |

Limits:

- At Favorite Channel flat triangles open the strait too. The chapter shows band against soundings, not Leadline against
  naive; Rudyerd is the place for that.
- US5AK1KU, KV and JV (1:12,000) cover part of the Favorite route, with the same wide band by the first scan. The route
  was run on US4AK5RJ alone. Check the US5 cells before the shot: an ECDIS would show them.
- The band crosses the strait in bars, with deep water between them. Do not say it fills the whole strait.
- A way round Admiralty Island exists outside the chart. Say "closes these channels", not "closes the way to Skagway".
- The 8.5 m draught is ours, chosen as plausible for a cruise ship; no ship was looked up.
- Rejected: Searsport, Maine (the surface opens it at confidence 0.0); Tracy Arm (larger-scale cells keep it open).

Reproduce: cells from `https://www.charts.noaa.gov/ENCs/<CELL>.zip`; convert with
`OGR_S57_OPTIONS="SPLIT_MULTIPOINT=ON,ADD_SOUNDG_DEPTH=ON" python3 tools/enc_to_chart.py <CELL>.000 <CELL>.chart` (needs
geopandas and pyogrio); then

```sh
leadline route US4AK5RJ.chart favorite --from 15771 15028 --to 6133 32617 --draft 8.5 --ukc 1.5
leadline route US4AK5IP.chart rudyerd  --from 30067 5566  --to 35092 6178 --draft 8.5 --ukc 1.5
```

Pictures: [gallery](../../gates/312_wide_band_strait/GALLERY.md).

## Charts with licence terms

Japanese or UKHO-supplied cells do not go into the film without written permission, even if only a computed line is
shown. The [UKHO licence 2.8](https://assets.admiralty.co.uk/public/documents/2024-12/End-User-Licence-Agreement-for-ADMIRALTY-digital-data-services.pdf),
clause 6.4.4, forbids to "create derivative works based on the whole or any part of the Data". The Japan Coast Guard
[asks for an application](https://www.kaiho.mlit.go.jp/ope/apply/hyd01.html) for paid publications and an
acknowledgement for free ones; video and ENC are not named. This is a reading of the texts, not legal advice.
