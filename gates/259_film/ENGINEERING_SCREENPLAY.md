# Why Does This Line Break? — engineering film, assignment and screenplay

For whoever makes the film. Joined on 2027-01-02 from two drafts, as the author asked: "Why does this line run here?" (in git at `d8a7c690`) and the
draft of the ZCode session. The order of work and the general rules are in [FILM.md](../../docs/FILM.md), the decisions in [GATES.md](GATES.md).

**Viewer.** An engineer who builds geometric kernels or chart software. They know a level line that breaks at every triangle edge, and they
distrust a generated contour: did you touch my data, what did you invent, does the topology hold, how do you know.

**Story.** One computed depth contour between two charted ones, in three parts. Each part answers the question the one before leaves open.

1. **Why does this line break?** From flat triangles to a line that runs smoothly.
2. **Smooth, but is it in the right place?** The channel, the shore and the quay move it.
3. **How do you know?** A depth is hidden and comes back; the run is repeated; the first frame returns.

**Form.** English titles, metres, silent, 1920x1080, 30 fps, about four minutes. The pictures have to prove it. Names on screen: **Leadline seabed**
in comparisons, **synthetic bathymetry** once, in scene 5.

## What the viewer learns once and sees to the end

- **Gold** is the chart. It never moves. **White** is computed. **Red** is the same place without the step being shown.
- **The ring.** A white ring closes on the worst corner of the line in scene 1 and marks that place whenever the film is in Louisiana.
- **The ghost.** The line before the step stays as a thin red trace under the white one, so the distance is on screen.
- **Gold moved: 0.** One small pill at the foot of the frame from scene 2 to the end of scene 12, the same in every state. It is the one number that never changes.
  It is counted from the run files of the chart or test case on screen.
- **The depth of one vertex.** From scene 3 to scene 5 a second number stands beside it: the depth of the vertex the viewer saw go in. It waits in scene 3, changes in scene 4 and
  stands still in scene 5, where only slopes change. It leaves the frame with scene 5, because the channel rule builds another mesh.

## How it is made

These rules worked in the navigation film. Each removed a fault the author had pointed out.

1. **One question leads to the next.** A scene that only shows a feature is cut.
2. **One world.** The same renderer, materials, palette and title bar as the navigation film (`tools/film/film_navigation.py`, `shot_*.py`).
   Flat S-52 look, no plastic, no shadows, a coastline round all land.
3. **One place, one camera move.** No cut inside a place. Places change by a smooth transition and carry their name in the chip.
4. **A comparison stands still.** The camera is locked and one thing changes.
5. **First the trouble, then the remedy.** The fault is seen before its cure is named.
6. **A section is taken from a still camera.** The line of the cut is drawn on the bed, then the front part fades.
7. **Draw it as the trade draws it.** Look at textbook and paper figures of the subject before the first still.
8. **Hold.** Every finished state rests long enough to be compared; the closing one rests longest.
9. **Text.** A title and one line. The source stands in the chip. No parameter names in titles. A number only where the picture needs it.
10. **The program makes the picture.** Both states of a pair are real runs with one difference. No value is raised to make an effect show.
11. **A fault in the picture is a fault in the engine until shown otherwise** ([J3](../../docs/SURFACE_RULES.md)). Find the cause and file it. Do not move the camera away.
12. **Flat triangles are the starting point, not the yardstick** ([J1](../../docs/SURFACE_RULES.md)).

## Part one · Why does this line break?

Louisiana, US5LMOEE. The home place.

### 1 · break · Why does this line break?

**Covers.** NAIVE, G1, DATA

**Picture.** Flat chart. Two gold contours and the depths between them. A red line draws itself between the two and turns, and turns again. The camera goes in to
the worst corner and the ring closes on it. Faint triangles appear: every turn sits on an edge.

**Titles.** Why does this line break? / One depth, drawn through the chart's own points. · Every turn sits on a triangle edge / A flat face cannot bend.

**Leads to.** Then the mesh must change. What may not change?

### 2 · gold · Left or right of the edge?

**Covers.** G1, FIXED, LIT, DATA

**Picture.** Close on a gold edge, down to the grid of whole numbers the chart is stored on. A fine field of neighbouring positions, each coloured by the side it is
given. With rounded arithmetic the colours mix along the edge; with whole numbers there is one clean border. On it stands the thinnest triangle there is: three
grid points, twice its area exactly 1. Rounded, it is 0 and the side is lost. Back out: gold on its grid, and the pill "Gold moved: 0" for the first time.

The triangle is the fixture of `tests/predicates_test.cpp`, (0, 0), (2²⁷, 2²⁷ − 1), (2²⁷ + 1, 2²⁷); the chip says "test case, not a chart".
Sources: Shewchuk 1997; Kettner, Mehlhorn, Pion, Schirra & Yap 2008 for the form of the field.

**Titles.** Left or right of the edge? / Rounded numbers cannot always tell. · The thinnest triangle / Rounded: zero. Whole numbers: one. · So the gold never moves / Every charted
point keeps its place and depth.

**Leads to.** The gold is fixed. Where can the bed bend?

### 3 · mesh · Give the bed room to bend

**Covers.** REBUILD, FIXED, LIT, DATA

**Picture.** The chart sinks into relief on its flat triangles. One free vertex goes into the triangle under the ring. A thin circle is drawn through the corners of each
triangle around it; where the vertex lies inside the circle, the triangle gives way, and a fan closes round the vertex. The depth of this vertex appears beside the pill. Back out: the
whole mesh builds itself in one wave shaped like a Z, gold and free points together, in the Morton order of `delaunayConstrained`. Gold lines are then made edges. The bed has not moved yet; the red line runs where it ran.

**Titles.** Give the bed room to bend / One free vertex. A circle decides which triangles give way. · Then all of them / Always in the same order. · A charted line is always an edge / Gold
holds its depth. The free points wait.

**Sources.** Bowyer 1981, Watson 1981; Morton 1966; Anglada 1997; Ruppert 1995.

**Leads to.** At what depth do they belong?

### 4 · sheet · Let it settle

**Covers.** S1, LIT, REBUILD, DATA

**Picture.** The accepted square of four depths: two triangles fold, the sheet bends, the four points stay. Then the river again, the camera stopped: all free vertices
move to their depths at once while the gold holds. The white line leaves its red trace. Every
corner of the line carries a dot, and most of the dots go out.

**Titles.** Why a sheet? / Four charted depths. Triangles fold, a sheet bends. · Let it settle / All free points at once. The gold holds.

**Source.** Smith & Wessel 1990.

**Leads to.** Most corners are gone. Why not all?

### 5 · faces · The faces are still flat

**Covers.** S2, FINE, LIT, DATA

**Picture.** Close on a few faces under the ring. The corners of the mesh are right, the faces between them flat. A slope appears at each corner, each face becomes a curved
patch, no vertex moves. A level plane stands in the bed: the line it leaves now crosses the edge without a break. Back out to the reach, the line in white, its red trace
under it: more dots go out, the few that stay are left in the frame. More levels, more lines.

**Titles.** The faces are still flat / So the line still turns at their edges. · Give every corner a slope / Not one vertex moves. · Synthetic bathymetry / The seabed between charted
depths, computed from the chart.

**Sources.** Clough & Tocher 1966; Fritsch & Butland 1984; Schumaker & Speleers 2010.

**The count.** The dots are the corners found by `tools/isobath_corners.cpp` (`--dump`), one rule for all three states; the tool has to learn `--surface naive` for the first one.
The film does not say that every corner is gone. Measured on US5LMOEE, turns over 30 degrees on 10 m chords, per kilometre of line: flat triangles 3.8, after the
sheet 1.4, after the patches 0.8 (engine `d8a7c690`). Corners that remain beside a corner of a charted line are the subject of scene 8.

**Leads to.** It runs smoothly. Is it in the right place?

## Part two · Smooth, but is it in the right place?

### 6 · channel · A river has a bed

**Covers.** P6, L1, NAIVE, LIT, DATA

**Picture.** The same reach. Two deep soundings with a shelf between them, and the line crosses the river. The middle of the channel is found between its two gold lines, a
bed is laid along it, and no edge can join bank to bank. The line lets go and runs along the river. One section across, both beds in it: red is the depth that was missing.

**Titles.** Smooth, but is it in the right place? / A sheet knows nothing of rivers. It leaves a shelf. · Find the middle, lay a bed / No edge joins one bank to the other. · The line turns along the river / Red is
the depth that was missing.

**Sources.** Prasad 2007; Thibault & Gold 2000.

**Leads to.** A river has a middle. What shapes an open shore?

### 7 · shore · Nobody measured a fold

**Covers.** P1, P2, P3, P8, L6, LIT, DATA

**Picture.** Lituya Bay, one camera move with five stops. At each stop the red state comes first, then the rule, then the white line leaves its trace.

1. No false trough behind a shelf edge. Fritsch & Carlson 1980.
2. No pit where nothing was sounded. Jacobson et al. 2012.
3. Steep near the land, gentle offshore. Dean 1991.
4. Close off a headland, spread in a bay. Munk & Traylor 1947.
5. Smooth along the shore, not across it. Merwade et al. 2006.

The order on screen follows the camera's way. A rule whose line moves less than about 8 px in every frame #310 tries is named on the sheet of methods and gets no stop;
the author is told before the stills.

**Titles.** Nobody measured a fold / Behind the shelf edge the sheet dips and climbs back. · No depth on the chart, no pit · Steep near the land, gentle offshore · Close off a headland, spread in a bay ·
Smooth along the shore, not across it

**Leads to.** The rules shape the line we compute. What about the line we were given?

### 8 · source · A corner the chart drew

**Covers.** SRC, FIXED, DATA

**Picture.** Louisiana. Close on a bend of a gold contour, the computed line beside it with the same corner. The gold vertices light up. The straight pieces give way to a curve through
them; they do not move; the corner beside it goes.

**Titles.** A corner the chart drew / The chart stores a line as points and straight steps. · A curve through the same points / Every point stays. Experimental.

**Limit.** Display only, not in the product ([#231](../../DECISIONS.md)); there is no switch, the shot goes through the library.

**Leads to.** One edge must stay sharp.

### 9 · quay · A quay is a wall

**Covers.** G6, DATA

**Picture.** A berth dredged to 12 m, labelled "test berth, not a chart". Section square to the quay. Red: the bed climbs to the quay top, 1.7 m of water two metres from the wall.
White: the wall stands, twelve metres right against it. The pair and its numbers are in the [#264 report](../../reports/264_VERTICAL_QUAYS.md). No isobaths at a real quay until
[#311](../../backlog/new/311_isobaths_at_real_quays.md) is done.

**Titles.** A quay is a wall / Smoothing would leave a ramp: 1.7 m of water out of 12. · The wall stands / Full depth right against it.

**Leads to.** It all looks right. How do you know?

## Part three · How do you know?

### 10 · hide · Hide a depth

**Covers.** HIDE, DATA

**Picture.** One sounding fades from the chart. The seabed is computed without it, a section through the place shows the bed. The sounding comes back as a gold point, sinks from the surface
and stops at its charted depth. In the typical place it comes to rest at the bed or close to it; in the worst one it stops away from the bed and the gap carries its size. Both come from one run over every sounding of the chart that can be
hidden; typical is the median gap, worst the largest, chosen by program. The comparison is with the charted depth only.

**Titles.** How do you know? / Hide a depth. Compute the seabed without it. · Now bring it back / A typical place. · And the worst one on this chart

**Leads to.** And if you run it again?

### 11 · twice · Run it twice

**Covers.** NOAI, METHODS, LIT

**Picture.** The sheet of methods lights up in the order of the film. Then two runs on the home chart, side by side; the fingerprints of the two files are written under them and are the same.
Checked 2027-01-02 on US5LMOEE, engine `d8a7c690`: three runs, one of them on a single core, give the same SHA-256 for the isobaths and the channel axes.

**Titles.** Published methods only. No AI inside. · Run it twice / The same chart gives the same file, byte for byte.

**Leads to.** Back to the first line.

### 12 · answer · Why did it break?

**Covers.** NAIVE, REBUILD, FIXED, FINE, DATA

**Picture.** The frame of scene 1, locked, the ring in its place. The states pass in order: flat triangles, sheet, patches, channel. Each leaves its trace. Then only gold, the red line of the
first frame and the white one, and "Gold moved: 0". Held for at least eight seconds. In the short cut both lines and the pill then fade: what stays is the first frame
of scene 1, the bare chart on the same camera, so the cut loops without a seam.

**Titles.** Why did it break? / There was nothing between the gold. · Leadline seabed / Same chart. Every charted point in its place.

### 13 · sources

**Covers.** CRED, LIT

**Picture.** Charts and literature, as in the navigation film.

## Read without pictures

The titles alone must tell the story. If they do not, rewrite them.

> Why does this line break? Every turn sits on a triangle edge. Left or right of the edge? Rounded numbers cannot tell, whole numbers can, so the gold never moves. Give the bed room to bend. Let it
> settle. The faces are still flat; give every corner a slope. Smooth, but is it in the right place? A river has a bed. Nobody measured a fold. A corner the chart drew. A quay is a wall. How do you know?
> Hide a depth, bring it back. Run it twice. Why did it break? There was nothing between the gold.

## How each pair is run

Defaults are read from `leadline params --json` of the pinned engine, built for the film; an old `build/release` gives old defaults. `leadline export` takes no rule switches; `leadline densify` does and writes lines only. A pair that needs the relief is exported by a
scratch build with [`rule_switch.patch`](../../tools/film/rule_switch.patch), extended by the missing rows.

| Scene | Red state | Switch of `densify` | In the patch |
|---|---|---|---|
| 1, 12 | Flat triangles | `--surface naive`, also in `export` | not needed |
| 5 | Flat faces | `--tension-no-curved` | to add |
| 6 | No channel bed | `--tension-no-channel-beds` | `bed` |
| 7.1 | No rule against a false trough | `--tension-fc-normal 0 --no-tension-navier-contours` | `p1` |
| 7.2 | Invented pits stay | `--tension-no-limit-extrema` | `l6` |
| 7.3 | No shore profile | `--no-tension-adaptive-power` | `p2` |
| 7.4 | No headland rule | `--tension-curv-gain 0` | `p3` |
| 7.5 | No smoothing along the shore | `--tension-aniso 0` | `p8` |
| 8 | Straight source lines | none, library field `curvedSourceIsobaths` | to add |
| 9 | Ramp at the quay | none, engine before #264 | not needed |

Shown for the eye only, and said so in the credits of the run: the movement between two exported states; heights in relief drawn taller. The product places all free vertices, builds the mesh and solves once.
The film never shows the sheet settling after a single vertex ([BRIEF §1.1, known gap](../../BRIEF.md)).

## Order of work

1. **Find the frames:** [#310](../../backlog/new/310_frame_where_controls_move_the_isobath.md): which line, which corner gets the ring, and how far each rule moves the line with the current engine.
   Earlier pairs in the [navigation gallery](../259_navigation_cut/GALLERY.md#isolated-comparisons-for-visual-review) are the starting point: 27 m for the trough, 20 m for the shore profile, 35 m along the shore.
   The headland has no measured pair.
2. **Stills:** one finished frame per scene, scenes 2, 5 and 10 first because nothing like them exists yet. One sheet to the author. Nothing moves before the yes.
3. **Render** scene by scene. Labels live in the frame files, so a change of wording needs no new render.
4. **Show only the whole film,** after every check below.

From the navigation film: the flat chart, the relief, the insertion and the channel axis (`shot_river.py`), the four-point sheet, the rule pairs in the bay, the sheet of methods.
Before the sheet of methods is used again, its square "Edge flips, Lawson 1977" has to be corrected: it names the lab path `LiveCdt`, the product builds its mesh with `delaunayConstrained` (Bowyer 1981, Watson 1981).

## Done when

- [ ] `python3 tools/film/must_have.py engineering gates/259_film/ENGINEERING_SCREENPLAY.md` passes.
- [ ] In every pair the charted vertices and depths are compared by program and are identical; "Gold moved: 0" comes from that count.
- [ ] Every pair differs in one thing; it and the engine revision are written beside the run.
- [ ] No black frame and no single-frame jump over the whole file; no unintended stop longer than six seconds.
- [ ] The whole film was watched on a sheet of one frame every two seconds, each new scene more densely, and each finished state at full size.
- [ ] Inputs, runs and frames lie in one folder under `data/`, outside any worktree.

## Decided by the author, 2027-01-02

1. **Length.** About four minutes, and a short cut of 60 to 90 s from the same frames: scenes 1, 2, 4, 5, 10 and 12. Its last frame is its first, so it loops.
2. **Chinese.** A second version with Chinese titles in place of the English ones, made after the English film is accepted.
3. **The scene "Hide a depth"** is in: scene 10.

## For the author to decide

1. **Ride the line.** In scene 1 the camera runs along the red line and jolts at every corner; in scene 12 it runs the same way along the white one and glides. It makes the defect felt and not only seen.
Proposed: one still from the line's height with the other stills, after #310 gives the place, then decide.
2. **Sound without voice.** A tick for each vertex that grows into a rattle as the mesh builds, one tone when the whole numbers settle the side. Proposed: after the silent film is accepted,
   as a second sound version; the pictures must work without it.
3. **Night palette** of S-52 for the short cut. Proposed: no. Two films in one look read as one product.

## Looked at and not taken

- A tinted corridor between the gold lines with the claim that no state leaves it: rule [D3](../../docs/SURFACE_RULES.md) is held only partly, 51 vertices lie past a level (#271).
- The depth of one vertex through the whole film: it is the same vertex only in scenes 3 to 5, and there it is shown.
