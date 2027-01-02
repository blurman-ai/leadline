# The Chart Says No — navigation film

English, feet, silent: the author asked for no voice for now. Fourteen scenes in one world, one palette and one title bar.
One question holds them together: **when can this ship leave?** The author accepted it on 2027-01-02 ([gate record](GATES.md)); the [premise](PREMISE.md) gives the problems.
Titles, quotes and the order are in `tools/film/film_navigation.py`. Each heading gives the scene's name there.
The voiced 25-frame version is in git at `9e8e726e`.

## 1 · open · When can this ship leave?

**Covers.** PAIN, PB1, SHIP, DATA, G1, PORT, GO, FINE, PRODUCT, STORY

**Picture.** Cooper River, South Carolina, flat chart. The ship is loaded, the depth areas that start at 18 ft are red and cut her
way twice. Three things are left to her officer: wait and pay for the hours, load less, cross the red at own risk. The camera moves
straight down to the bend. Contours appear depth by depth, then the red opens from the deepest water outward.

## 2 · strait · One wide depth area closes a strait

**Covers.** PB2, SHIP, DATA, FINE, STORY

**Picture.** Favorite Channel, Alaska. One area of 18 to 300 ft is red from shore to shore and opens from the deep axis out to
30 ft. The line is the track of a cruise ship, July 2019.

**Leads to.** The officer meets this every day and solves it with a pencil.

## 3 · hand · Today an officer does this by hand

**Covers.** PB3, PORT, DATA, STORY

**Picture.** Back at the bend, the plain chart. Crosses on the depths that are too shallow, hops between the deep ones beside the
ship's track. Then the computed contours and the open water take their place.

**Leads to.** How does the program know what lies between the numbers?

## 4 · river · How the Leadline seabed is made

**Covers.** G1, P6, REBUILD, FIXED, NAIVE, FLY3D, CHAXIS, C1, DATA, FINE, LIT, STORY

**Picture.** Louisiana, one camera move without a cut. Flat chart; flat triangles join the numbers; the chart sinks into relief and
the triangles leave a shelf across the river at 12 ft; 19 ft and 17 ft on its two sides; the deep axis between them; one vertex goes
in and the sheet settles; the next ones follow; the same camera with both surfaces; a section that travels along the river; the
confidence; a flight along the bed. Gold stays where it was in every frame.

**Leads to.** Why does the sheet settle that way?

## 5 · sheet · Four charted depths

**Covers.** S1, REBUILD, FIXED, NAIVE, LIT, STORY

**Picture.** Depths of 26 and 131 ft at the corners of a square. Two flat triangles fold, the elastic sheet bends, the four points
stay. Smith & Wessel 1990.

**Leads to.** A sheet alone is not a seabed. The rest comes from the laws of the coast.

## 6 · bay · Where does the shape come from?

**Covers.** P1, P2, P3, P5, P8, L1, L5, L6, S4, FLY3D, LIT, DATA, STORY

**Picture.** Lituya Bay, Alaska, one camera move. Headland and bay (Munk & Traylor 1947), the shore profile (Dean 1991), along the
shore (Merwade et al. 2006), no false trough (Fritsch & Carlson 1980), no invented pit (Jacobson et al. 2012), the landforms
(Favalli & Pareschi 2004), the water 120 ft lower. Red is the same export with that one rule switched off.

**Leads to.** All the rules on one sheet.

## 7 · methods · Deterministic methods only. No AI inside.

**Covers.** METHODS, NOAI, LIT, STORY

**Picture.** Fifteen squares, each method with its source.

**Leads to.** With this seabed the ship can go.

## 8 · tide · The tide goes out, the tide comes in

**Covers.** TIDE, PAIN, PB5, SHIP, PORT, GO, DATA, STORY

**Picture.** The bend on the flat chart, the camera still. A clock and the tide curve of 16 July 2024 run. On the ebb the Leadline lane
narrows and breaks; on the flood it joins up; then the ship goes through at her recorded time. Two bars under the curve
give the day: by the chart red from end to end, with Leadline open until 08:06 and from 14:24 local time.

**Leads to.** Is there really enough water under her?

## 9 · ukc · Is there enough water under the keel?

**Covers.** UKC, C3, NAIVE, PB4, SHIP, DATA, STORY

**Picture.** The same bend at 16:21 local time, one true scale. The camera turns from the bow quarter to straight ahead and stops; the
relief gives way to the drawing of the handbooks: the whole ship from ahead, clear water, water level, chart datum, tide, draught and
the required clearance under the keel. Then the seabed comes up as each source gives it. By the shallow edge of the depth area it stands
inside the ship; by flat triangles it reaches into the hull; the Leadline seabed leaves the clearance free. Only what stands in the seabed is red.

**Leads to.** The same box along the whole way.

## 10 · ship · She keeps to the deep water

**Covers.** SHIP, PORT, TIDE, UKC, C1, FLY3D, DATA, STORY

**Picture.** Cooper River in relief. The ship floats on the water of her hour with the clearance box under her and follows her recorded
way between the red banks. Then the confidence, and the camera rises until the relief is the flat chart again.

**Leads to.** The question of the first scene, with both answers.

## 11 · duo · So when can she leave?

**Covers.** PAIN, GO, PORT, FINE, DATA, STORY

**Picture.** Two strips of one camera: closed above, "By the chart: not today"; open below, "With Leadline: from 14:24". The whole way
first, then the bend. The longest pause of the film.

**Leads to.** Where does this reach the officer?

## 12 · layer · It opens on top of your chart

**Covers.** LAYER, PRODUCT, DATA, STORY

**Picture.** OpenCPN 5.12.4, NOAA chart US5SC1LO, one fixed view: without the layer, then with it. Export in S-57 and S-101.

## 13 · four · What you get

**Covers.** PRODUCT, FINE, C1, GO, DATA, STORY

**Picture.** One bend, one camera, four results: contours, seabed, confidence, where this ship can go.

## 14 · sources

**Covers.** CRED, STORY

**Picture.** Charts, tide, tracks, land and literature.

## The under-keel clearance drawing

After Figure 1 of the [AMSA fact sheet UKCM](https://www.amsa.gov.au/sites/default/files/ukcm_fs2.pdf), the factors of PIANC 121 as given in the
[International Hydrographic Review, November 2021](https://journals.lib.unb.ca/index.php/ihr/article/download/33118/1882528475/1882535105),
and the [DUKC views of OMC International](https://clearseas.org/wp-content/uploads/2026.04.21-OMCInternational-ClearSeas_Webinar_Integrated-Maritime-Risk-Management.pdf).
Drawn anew; none of their pictures is used. Length, beam and draught are those of the recorded ship, her lines are a plain drawing.

## What is display only

- The heights come from the program's exports and nothing else. The moments between two exports (the sheet settling, the vertices
  going in along the axis) are interpolated for the eye.
- Between two recorded positions the ship follows the curve given by its recorded course and speed at both of them. All 27 recorded
  positions between the berth reach and the bend lie in water deeper than the ship needs on the rebuilt bed; about 2 % of the curve
  between them crosses 22 to 24 ft.
- In relief heights are drawn 5 times taller, and with them the draught and the clearance box; the upper works 1.6 times. In the UKC
  scene everything stands at one true scale.
- The hours come from `tools/film/tide_window.py`: a lane one beam wide, one tide level for the whole river, squat inside the 3 ft margin.
- Under charted land the bed is drawn up to the land within a narrow bank.
- The comparison with flat triangles is made in Louisiana. At the Cooper River bend flat triangles also leave a lane, a narrower one.

## Run and picture references

- Cooper River departure, both port cells US5SC1MO and US5SC1LO, 16 July 2024 at 19:40 UTC.
  `go_area.py` writes `cooperport.go.json` from the AIS draught of 24.9 ft, the chosen 3 ft
  margin and NOAA station 8664022's predicted +3.4 ft tide. That gives 24.5 ft needed below chart
  datum at departure. The two break lengths are about 125 m and 545 m. The check starts 187 m off the berth and
  ends before the dredged reach at Range F. That is the extent of the connected area in scene 11.
  [Film run instructions](../../tools/film/README.md), [editorial gate record](GATES.md).
- Favorite Channel, US4AK5RJ, 18–300 ft as displayed, July 2019 cruise ship. The source files
  are `v317/ais/favorite_tracks.csv` and `favorite.route`. [Favorite Channel run](../../backlog/new/312_strait_closed_by_a_wide_band.md).
- Lituya Bay, US5AK1NB. The signed difference for P2 is −28.6 ft in `v317/sb/p2.json`;
  the headland and bay lengths and depths are from `v317/sb/head.json`; the drop is in
  `v317/sb/wat.json`. The elastic sheet is the four-point fixture described in the film instructions.
  [Film run instructions](../../tools/film/README.md).
- Louisiana coast, US5LMOEE. Scene 4 reads both exports, `lmoee` and `lmoeenaive`, and the
  deep axis of `lmoee.thalwegs`.

## Credits and quotation sources

**Charts, tide and land.** NOAA ENC US5SC1LO, US5SC1MO, US4AK5RJ, US5LMOEE and US5AK1NB.
NOAA CO-OPS predictions, station 8664022, relative to mean lower low water. U.S. Geological
Survey 3D Elevation Program. [NOAA ENC](https://www.charts.noaa.gov/ENCs/ENCs.shtml),
[NOAA tide predictions](https://tidesandcurrents.noaa.gov/noaatidepredictions.html?id=8664022),
[USGS 3DEP](https://www.usgs.gov/3d-elevation-program).

**Ship tracks.** NOAA Office for Coastal Management. (2019, 2024). Nationwide Automatic
Identification System. Marine Cadastre. Historical U.S. Coast Guard NAIS position reports
for coastal and ocean planning, selected and joined for this film. The underlying U.S.
government data are public domain in the United States. NOAA describes the public data as
CC0 1.0 and allows derived products with a source citation. The NOAA FAQ also gives the
Coast Guard's restrictions on redistribution beyond the approved disclosure and charging
for the AIS information. The film incorporates derived tracks. [Marine Cadastre](https://marinecadastre.gov/ais/),
[NOAA AIS FAQ, Appropriate Use and Citations](https://coast.noaa.gov/data/marinecadastre/ais/faq.pdf#page=10),
[2019 dataset](https://www.fisheries.noaa.gov/inport/item/62733),
[2024 dataset](https://www.fisheries.noaa.gov/inport/item/73064),
[CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/).

**Scenes 1, 8 and 10.** Marine Accident Investigation Branch and Danish Maritime Accident
Investigation Board, *Application and usability of ECDIS* (2021), printed pp. 23–24.
The three short excerpts are from the LNG tanker second officer, product tanker master and
cruise ship chief officer, respectively. Contains public sector information licensed under
the Open Government Licence v3.0 where the material is covered by MAIB's Crown copyright
licence. That licence excludes third-party rights. The interview excerpts are attributed
as brief quotations in commentary on those officers' observations. Scene 8 drops the
comma before “especially” in the report. [Joint study](https://assets.publishing.service.gov.uk/media/612e1535e90e07054107585f/ECDIS_Application_and_Usability.pdf#page=29),
[MAIB reuse policy](https://www.gov.uk/government/organisations/marine-accident-investigation-branch/about/publication-scheme),
[Open Government Licence v3.0](https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/).

**Scene 2.** Capt. Raghu Sharma, “ECDIS depth portrayal: how often do we check the underlying ENC
attributes?”, gCaptain Forum, reply 3, 24 December 2026. The quoted phrase is an unchanged excerpt
from that reply. The forum licenses user contributions under CC BY-NC-SA 3.0 Unported. Carry
the author, original post and licence with the excerpt. The forum licence permits noncommercial
reuse and requires the same or a compatible licence for adaptations of the contribution. For
commercial reuse, get permission unless a quotation exception independently applies.
[Sharma's reply](https://forum.gcaptain.com/t/ecdis-depth-portrayal-how-often-do-we-check-the-underlying-enc-attributes/79014/3),
[gCaptain terms §3](https://forum.gcaptain.com/tos),
[CC BY-NC-SA 3.0](https://creativecommons.org/licenses/by-nc-sa/3.0/).

**Scene 3.** Emiliano Caroletti, “ECDIS: (Safely) Navigating within the Safety Contour”, LinkedIn,
2021. The excerpt illustrates the extent of manual chart work in his example. LinkedIn §3.1
leaves original content with its author and grants rights to LinkedIn and its affiliates.
No separate public reuse licence was found for this article. Use the short attributed excerpt
only where a quotation exception applies, or obtain Caroletti's permission. The same
quotation standard applies to any third-party interview material outside the MAIB licence.
[Caroletti's article](https://www.linkedin.com/pulse/ecdis-safely-navigating-within-safety-contour-emiliano-caroletti-),
[LinkedIn terms §3.1](https://www.linkedin.com/legal/user-agreement#rights),
[U.S. fair use](https://www.copyright.gov/fair-use/),
[UK quotation exception](https://www.legislation.gov.uk/ukpga/1988/48/section/30).

The film uses them as short attributed quotations alongside discussion of the same
problems. These source terms give no blanket clearance for other uses, including promotional
use. Carry these credits in the release description or linked companion credits. The methods
and literature references on the method shots and the source card are listed in the film's source scripts.
[Methods and bibliography](../../tools/film/methods.py), [closing card](../../tools/film/card.py).
