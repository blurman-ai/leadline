# 265: shape of the channel section and its shift in a bend — ledger

(Filed under 263 in the first commits; that number turned out to be taken in another worktree.)
Question: (a) is a channel a trough where the product draws a wedge, (b) does the deepest place move to the outer bank of a bend.
It came from three sections of one river (H13770, ledger of 259). It is checked here on other places; the engine is not touched.

## Data and split (written 2026-12-25, before any of the new surveys was downloaded)

A place is taken when the soundings of the current ENC inside the survey do not come from this survey (`SORIND`, `SORDAT` of SOUNDG).
The isobaths of the ENC carry no source, so for them only the soundings beside them speak.
Left out for this reason, the chart is made from the survey: H12748, H13387, H13795, H13838, H13839, H14211, F00889. Left out: F00840 (no
soundings on the chart), H13532 (chart only to 1.8 m), H13803 (mixed recent sources), H14206 (18 GB), Mississippi H13188..96 (variable
resolution files, not read yet; a gap, because it is the textbook alluvial river).

| group | survey | place | chart, its soundings | role |
|---|---|---|---|---|
| tidal river | H13685, 2022-23 | Chester River, MD | US4MD1EE, 1999-2006 | working |
| tidal river | H13770, 2022-23 | Rappahannock River, VA | US5VA1WE, 2003 | **held out, but its error has been seen already** |
| tidal river | H13772, 2023 | Pamunkey and Mattaponi, VA | US4VA1DC, 2001 | held out |
| tidal river | H13780, 2023 | Savannah River and Delegal Creek, GA | US5GA1II, US5GA1JI, 2003 | working |
| tidal river | H13962, 2024 | Nanticoke and Wicomico, MD | US4MD1BE, US4MD1BF, 1993-2017 | held out |
| sand river, kept channel | H14216, 2025-26 | Columbia, Pigeon Bluff to Puget Island | US5PDXOK, OL, OM, 2013-2020 | working |
| sand river, kept channel | H14218, 2025-26 | Columbia, Abernathy to Coffin Rock | US5PDXNQ, NR, MS, MT, 2006-2019 | held out |
| dredged | F00880, 2023 | Neches River, TX | US5BPTBB, 2003 and 3 soundings of 2024 (DD-42471, origin unknown) | working |
| dredged | H13794, 2023 | Elk River, MD | US5BALFJ, EI, FI, 1999-2024 | held out |
| dredged | H14202, 2025 | Cooper River, SC | US5SC1LO, MO, 2001 and DD-42120 of 2025 | working |

Rule of the split: within a group sorted by number, in turn working and held out; H13770 is outside the turn. The held-out surveys are not
downloaded until the rule of 265 is in the engine.

## Rules of the measurement (written before the download)

- Walls: the two lines where the survey itself crosses a level L, the levels being those of the chart. For a place the level is the one that
  gives most sections; ties go to the deeper one. A section counts only if the survey reaches L on both sides and misses at most 5 %.
- Axis: longest path of the skeleton of the water deeper than L, smoothed over one width. Sections across it every half width.
- x = share of the width, h = (depth - L) / (greatest depth - L). Deepest place = middle of the part with h >= 0.9 (one highest node of a flat
  bottom means nothing). Fullness = mean of h: wedge 0.50, parabola 0.67, rectangle 1.
- Bend: radius R of the circle through three points of the axis 11 widths apart end to end (Merwade: 10..14 widths, one wavelength); the same with
  5 widths as a second look. Bend = R/W < 10.
- Compared with the greatest depth GIVEN from the survey, so only the shape is judged: wedge in the middle (what the product draws), wedge at
  the place of Merwade, parabola in the middle, Deutsch and Wang at the place of Merwade, beta section of Merwade, trapezoid 1:3.
- Merwade's formula is in metres for a river 60 m wide. Used as r = 60 R/W; this scaling is ours, not his.
- Error of a section: mean |h - model| and the share where the model is deeper than the survey by more than 1 m. Interval: resampling
  pieces of the river 10 widths long.

### Added working places (written before their download)

Two working places gave next to nothing: on the Neches and at Savannah the survey stops before it reaches the charted isobaths, so there are
no walls. The held-out places stay closed. Two new WORKING places:
- H14206, Pocomoke River, MD, 2025: tidal, winding; files 2of3 and 3of3 (1of3 is 18 GB). The source of its chart US4MD1AF is to be checked.
- H13193, Mississippi, mile 104 to 78, 2018-19: the textbook case of an alluvial river with sharp bends, a control of the method. Shape only:
  the chart was not checked for independence. No chart level is agreed, so the walls are 5, 10 and 15 m below LWRP, by the same rule.
  File with variable resolution; needs a reader.
Second look added after the Cooper River: the edge of the survey is taken for a wall where the wall is not surveyed, because a steep outer bank is
just where a survey stops, and dropping such sections could hide the shift. And the same tables for every level, not only for the main one.

## Results on the working places (2026-12-25)

    GRID=2 tools/channel_sections.py OUT cooper 3.6,5.4,9.1 H14202_MB_1m_MLLW_1of1.bag        # GRID=4 for the others, 5 for the Mississippi
    tools/channel_sections.py --self-check                                                       # a sine river with a known section
    tools/channel_sections_plot.py OUT.png OUT/mississippi.npz OUT/columbia.npz ...

Python packages: numpy, scipy, h5py, scikit-image, matplotlib. Run under a memory limit: the first run on the Chester River at 2 m took 5 GB and
the machine killed other processes. Bends are R/W < 10. Shift = from the middle to the outer bank, share of the width between the walls.

| place | walls, m | sections in bends (pieces) | fullness, all | shift in bends, 95 % | on the outer half | shift where straighter | Merwade for the bends |
|---|---|---|---|---|---|---|---|
| Mississippi, sand and silt river | 15 | 83 (8) | 0.55 | **+0.19** (0.13..0.25) | 92 % | +0.17 | +0.29 |
| Columbia, sand river | 5.4 | 35 (5) | 0.60 | **+0.22** (0.18..0.25) | 100 % | +0.01 | +0.26 |
| Pocomoke, tidal | 3.6 | 78 (24) | 0.66 | +0.02 (-0.01..0.05) | 58 % | +0.04 | +0.27 |
| Cooper, tidal, dredged | 9.1 | 141 (13) | 0.58 | +0.04 (-0.02..0.10) | 52 % | +0.07 | +0.29 |
| Chester, tidal, second look | 5.4 | 24 (5) | 0.61 | +0.12 (0.00..0.28) | 79 % | +0.03 | +0.29 |

On the Chester the main level (10.9 m) has 6 sections in bends, too few. Neches: no bends and no walls at charted levels; straight, at 12 m, fullness 0.56,
shift +0.02. Savannah: too few sections. So **two of the first five places gave nothing**, and there are two alluvial rivers, not more.

Mean |h - model| in bends, and in brackets the share deeper than the bed by more than 1 m. The greatest depth is given, so this is shape only:

| place | wedge in the middle, as now | wedge at the place of Merwade | parabola in the middle | Deutsch-Wang at the place of Merwade |
|---|---|---|---|---|
| Mississippi | 0.235 (38 %) | **0.152 (26 %)** | 0.243 (59 %) | 0.183 (55 %) |
| Columbia | 0.253 (26 %) | **0.156 (18 %)** | 0.270 (41 %) | 0.157 (39 %) |
| Pocomoke | 0.179 (0.5 %) | 0.234 (7 %) | **0.109** (9 %) | 0.229 (20 %) |
| Cooper | **0.189 (10 %)** | 0.231 (12 %) | 0.194 (23 %) | 0.253 (26 %) |
| Chester, 5.4 m | 0.233 (21 %) | **0.171 (10 %)** | 0.216 (29 %) | 0.202 (29 %) |

The beta section of Merwade in bends: Mississippi 0.180 (19 %), Columbia 0.159 (10 %), so in the two rivers it is as near as the moved wedge and **the least
dangerous of all**; on the Pocomoke 0.290 (8 %) and the Cooper 0.275 (12 %) it is the worst or next to it. The 1:3 trapezoid is the worst on the Mississippi,
Columbia, Cooper and Chester, also on the dredged Cooper River.

What it says:
1. **Shift: true for the two alluvial rivers, not true for the tidal and dredged ones inside their deep trough.** The formula of the literature gives
   1.5 times the shift in the bends of the Mississippi and 1.15 times that of the Columbia, and promises a shift on straighter reaches of the Columbia where there is none.
2. **It depends on which isobath is the wall.** On the Pocomoke, with walls at 1.8 m and the edge of the survey taken for a wall, the shift is +0.20
   (0.15..0.24, 307 sections); at 3.6 m +0.04; at 5.4 m -0.03. The deep trough already lies by the outer bank, and the deepest place is in the middle of
   the trough. The first number rests on edges of the survey, only one section has both walls surveyed.
3. **Trough: half true.** Fullness is 0.55..0.66; a wedge has 0.50, a parabola 0.67. The parabola is clearly better on the Pocomoke, on the Mississippi
   and the Columbia no better than the wedge in the middle.
4. **A fuller section costs safety.** With the right greatest depth the parabola is deeper than the bed by more than 1 m on 1.4 to 2.3 times more of the section
   (on the Pocomoke from 0.5 to 9 %). Moving the wedge to the right side lowers this share, moving it to a wrong side raises it.
5. The H13770 sections that gave the idea are of a tidal river with shallow walls (3.6 m for a depth of 13 m), which fits point 2.

Not known: whether the shift can be told from the chart alone. The kind of the river is not on the chart; the side can show in a deeper isobath
or in soundings off the middle. That is the question for the rule of 265.

# First question of 265: can the side be told from the chart alone

## Rules (written 2026-12-25 before the first run)

Places: working ones only, H14216, H14202, H14206 (file 2of3), H13685, F00880, H13780. The Mississippi is out: its charts are made from H13193.
Held-out places stay closed. Soundings dated in the year the survey began or later are not used (Cooper River: DD-42120, DD-43223; Neches: DD-42471).

- **Trough**: water deeper than a charted level by the depth areas and dredged areas of the ENC. Axis and sections as before, but walls are the charted
  lines. The main set is the innermost troughs (the section crosses no deeper level), because there the product puts the bed in the middle; where a deeper
  isobath lies inside, the product already follows it (#258). Those sections are a second set, to see whether that isobath tells the side.
- **Answer** (survey only): at least 80 % of the section covered, 1 m or more of depth below the wall. s = middle of the part with h >= 0.9, minus 0.5.
  Side = the sign of s when |s| > 0.1, else "middle".
- **Signs on the chart**, each says left, right or nothing:
  S: the deepest charted sounding of the trough within 2 widths along the axis, when it is 0.1 W or more off the middle;
  A: distances from the two walls to the next shallower isobath; when they differ 1.5 times, the side of the nearer one (the steep bank);
  B: outer bank where R/W < 10; G: middle of the dredged area in the trough, 0.1 W or more off; N: middle of the deeper isobath, same (second set).
- **Rules**: each sign alone; T, the one of the ticket: B, if S, A or G agrees and none of them says the other side; M: two votes more on one side.
- **Score**: how often a rule speaks; of these, how often the bed is on that side, in the middle, on the other side. By chance the first and the third
  are equal, so the gain is their difference. Interval: resampling pieces 10 widths long; and every place by itself.
- **Cost**: bed moved by 0.2 W to the said side (the size measured in the two rivers) against the wedge in the middle: mean error in metres and the share
  deeper than the survey by more than 1 m. Shapes: wedge and beta section of Merwade. Depth twice: true (shape alone) and from the chart, the deepest
  sounding within 2 widths (as a product could know it).
- **The question is closed with "no"** if no rule has the lower end of the interval of the difference above zero on all places together, or if the rule that
  has it raises the share deeper by more than 1 m.

## Answer (2026-12-25): yes, but only on a quarter of the sections

    GRID=2 tools/channel_side.py OUT/side_cooper.npz cooper 2025 US5SC1LO.000,US5SC1MO.000 H14202_MB_1m_MLLW_1of1.bag     # GRID=4: Columbia, Chester, Pocomoke
    tools/channel_side.py --score OUT/side_*.npz

Cells: Columbia US5PDXOK, OL, OM; Chester US4MD1EE; Neches US5BPTBB; Savannah US5GA1II, JI; Pocomoke US4MD1AF, US4MD1BG, US4VA1EH. More packages: pyogrio, pyproj, pillow.

771 sections in innermost troughs, 68 pieces: Columbia 298, Cooper 276, Chester 125, Neches 57, Savannah 14, Pocomoke 1. On 77 % of them the bed is off the
middle by more than 0.1 W. Pocomoke gives nothing: the chart draws no isobaths in the river, so there are no walls. The Mississippi was left out before the run.

| rule | speaks | right | bed in the middle | wrong | right minus wrong, 95 % |
|---|---|---|---|---|---|
| **M: two votes more on one side** | 26 % | **71 %** | 19 % | **10 %** | **+61** (43..75) |
| T: bend and one agreeing sign (the ticket) | 13 % | 62 % | 23 % | 15 % | +46 (15..72) |
| G: dredged area off the middle | 17 % | 58 % | 29 % | 14 % | +44 (17..68) |
| S: deepest charted sounding | 40 % | 59 % | 22 % | 19 % | +40 (27..54) |
| B: outer bank | 26 % | 52 % | 25 % | 22 % | +30 (6..55) |
| A: steep bank | 59 % | 49 % | 24 % | 26 % | +23 (5..39) |

Right : wrong of M by place: Columbia 53:1, Chester 27:2, Cooper 59:13, Neches 4:1, **Savannah 0:3**. Seven rules were tried; that alone does not explain an interval
that begins at +43. The bend alone is a coin with a small bias (Cooper 71:37), which agrees with the measurement before: the formula by curvature is not enough.

Where a deeper isobath lies inside the trough it tells the side on 80 % (wrong 2 %), so following it, as #258 does, is right.

Price, M, 202 sections with the true depth and 185 with the depth of the charted sounding; bed moved by 0.2 W against the wedge in the middle:

| | mean error, m | deeper than the survey by > 1 m |
|---|---|---|
| true depth: wedge now -> wedge moved | 1.74 -> 1.44, **-0.30** (-0.42..-0.16) | 17.0 -> 11.5 %, **-5.5** (-7.6..-2.9) |
| true depth: -> beta section moved | 1.74 -> 1.47, -0.26 (-0.40..-0.10) | 17.0 -> 10.1 %, -6.9 (-9.4..-3.7) |
| depth of the chart: -> wedge moved | 2.23 -> 2.09, **-0.14** (-0.23..-0.05) | 13.8 -> 12.7 %, -1.1 (**-2.7..+0.7**, not proved) |
| depth of the chart: -> beta moved | 2.23 -> 2.13, -0.10 (-0.21..+0.01) | 13.8 -> 11.8 %, -1.9 (-4.0..+0.5), not proved |

True depth, by outcome: side right (143) error 1.93 -> 1.43 m, dangerous share 21.7 -> 12.4 %; bed in the middle (39) 1.25 -> 1.37 m, 3.7 -> 5.9 %; side wrong (20) 1.28 -> 1.61 m,
8.7 -> 15.6 %. A mistake costs 7 points of the dangerous share, a hit saves 9; hits are seven times more frequent.

Shape at the moved place: beta against wedge has 0.04 m more error (0.00..0.07) and 1.4 points less of the dangerous share (0.6..2.1). In the middle the beta section is
**more** dangerous than the wedge (17.0 -> 20.6 % on the same sections), so it is safe only together with the shift, not by itself.

The table of changes with intervals was added after the first look at the scores; rules, signs and thresholds were not changed.

Limits: three places carry the result (Columbia, Chester, Cooper), Savannah speaks against it with three sections of one spot. The size 0.2 W came from the Columbia and the
Mississippi, and the Columbia is judged here too. The depth of the product is a smoothed profile, not the deepest sounding used here. By the rule written
before the run the question is not closed with "no": the interval of M is above zero, and its dangerous share does not rise.

# The rule as tried on the branch (2026-12-25), deferred on 2026-12-26

Before is `1606a8ce` (#262), after is `f560a2e7`. H13770, H13772, H13794, H13962 and H14218 were not downloaded or opened; the check on them is for another session. Scripts: `scratch/`.

**Error in the channel, m; share deeper / shoaler than the survey by more than 1 m, %.** Intervals are 95 %, by blocks of 200 m.

| Survey | median | mean (interval of the change) | 90 % | deeper | shoaler |
|---|---|---|---|---|---|
| H13685 | 0.68 -> 0.67 | 1.108 -> 1.094 (-0.025..-0.006) | 2.54 -> 2.49 | 9.04, -0.18 (-0.51..+0.15) | 26.96, -0.39 |
| H14202 | 1.15 -> 1.15 | 1.629 -> 1.628 (-0.007..+0.004) | 3.62 -> 3.61 | 4.86, -0.08 (-0.23..0) | 51.29, +0.10 |
| H14216 | 1.86 -> 1.86 | 2.812 -> 2.798 (-0.028..-0.001) | 6.54 -> 6.42 | 5.48, -0.11 (-0.23..-0.01) | 66.72, +0.23 |
| F00880 | 9.66 -> 9.66 | 8.877 -> 8.878 (-0.001..+0.004) | 13.78 -> 13.78 | 1.77, +0.01 | 95.28, 0 |
| H13780 | 1.92 -> 1.89 | 2.120 -> 2.101 (-0.033..-0.005) | 4.10 -> 4.09 | 23.23, -0.40 (-0.97..+0.01) | 47.47, -0.50 |

**The same in the bends**

| Survey | median | mean (interval of the change) | 90 % | deeper | shoaler |
|---|---|---|---|---|---|
| H13685 | 0.81 -> 0.79 | 1.454 -> 1.430 (-0.043..-0.004) | 3.32 -> 3.21 | 8.28, **+0.47** (-0.74..+2.05) | 35.31, -0.87 |
| H14202 | 1.21 -> 1.21 | 1.647 -> 1.646 (-0.008..+0.009) | 3.61 -> 3.58 | 6.90, -0.10 (-0.21..-0.01) | 51.25, +0.10 |
| H14216 | 0.70 -> 0.71 | 1.448 -> 1.446 (-0.005..+0.001) | 4.11 -> 4.11 | 18.24, **+0.21** (+0.05..+0.45) | 20.81, -0.15 |
| F00880 | 8.12 -> 8.13 | 7.057 -> 7.059 | 9.04 -> 9.04 | 0, 0 | 100, 0 |
| H13780 | 3.04 -> 3.03 | 3.453 -> 3.446 (-0.024..+0.008) | 7.17 -> 7.17 | 4.41, -0.15 (-0.40..0) | 71.89, -0.15 |

So the condition "not higher on any survey" holds for the channel (F00880 +0.01, level) and does not hold for the bends of H14216 taken alone.

**Isobaths, mean distance to the survey, m** (capped at 100): US4MD1EE 43.00 -> 42.51, US5GA1II 81.89 -> 81.58, US5GA1JI 68.06 -> 68.04, US5PDXOK 76.91 -> 76.90, US5PDXOL 80.50 -> 80.25, US5SC1MO 40.04 -> 40.01,
US5BPTBB level. Farther: US5SC1LO 38.52 -> 38.86, US5PDXOM 71.07 -> 71.24.

**Hidden soundings** (rule of #254, 8 folds; the four US5VA1/HPWCM charts are in): 2015 points, mean 1.682 -> 1.680 m (change -0.003, -0.008..+0.003), so level. Too deep by more than 1 m 154 -> 150, too shallow 779 -> 782; better 70, worse 78.
Worst single ones: US5VA1WE sounding of 13.4 m, 10.8 -> 8.7; US5BPTBB 10.9 m, 3.0 -> 2.0; NO5E1209 23 m, 22.8 -> 21.9.

**Edges from wall to wall**: the same number on every chart, outer level and all levels. The first form of the rule made them grow on AU439145 (19 -> 29) and AU5HAS01 (0 -> 1); a move that gives up a cut of the middle line now goes back to the middle there.

**The gate found a fault.** First run, AU439145 / AU5HAS01: error on soundings 1.393 -> 1.428 m (1.025, over the guard of 2 %), all of it round (21000, 74800). The middle line cuts nothing there and the product has no bed; the
moved line met other edges and laid a new one beside a sounding of 10 m. Now a moved edge is laid only where the same edge in the middle is needed: 1.394 m, worst cell of the gate 1.0007. Test: `channel_side_move_opens_no_bed_where_the_middle_needs_none`.

**Largest changes of the surface**, all looked at on the maps: 

| Chart | deeper, m | shoaler, m | what it is |
|---|---|---|---|
| NO3B1208 | 145.8 (78568, 8359), depth 1241 | 95.8 (97627, 114538) | fjord walls: the bed is 0.2 W off, the wall is steep |
| JP34NC8G | 12.9 (62876, 22916) | 9.5 (63376, 22718) | strait, bed to the deeper side |
| US5VA1VG | 8.2 (2950, 6932) | 7.1 (3182, 6903) | bend, bed to the outer bank |
| JP54NC8J | 7.6 (2843, 17488) | 4.8 (2627, 17883) | water without soundings, no bed near: noise of the spline (#267) |
| US3EC08M | 2.0 (9502, 222565) | 2.7 (8906, 222754) | trough, bed to the deeper side |
| US5VA1WE | 4.8 (2255, 7506) | 2.6 (1706, 2730) | bend, outer bank |
| GR4APP12 | 4.3 (15943, 23162) | 7.7 (16033, 23105) | strait, bed to the deeper side |
| AU439145 | 3.7 (31011, 82382) | 2.8 (30727, 81095) | tidal creek |
| US5HPWCM | 3.1 (1005, 2863) | 3.9 (880, 2297) | river |

**Variants** (measured before the last two rules; same line and votes, change of the share deeper by more than 1 m): wedge at the moved place H13780 +0.11, beta -0.40, the rest level; line through the deepest sounding H14216 +0.21; a depth sign required: no gain.

**Weak.** The gain is small, since most of the error is the greatest depth itself. The side is told on about a quarter of the sections. The bends of H14216 get slightly more dangerous.
