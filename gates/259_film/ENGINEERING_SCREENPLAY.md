# Why Does This Line Run Here? — engineering film, assignment and screenplay

For whoever makes the film. It replaces the voiced version of 2026-12-30, which is in git at `e507ec25`. The author accepted its open points
on 2027-01-02 ([gate record](GATES.md)). The order of work and the general rules are in [FILM.md](../../docs/FILM.md).

**Viewer.** An engineer who builds geometric kernels or chart software. They distrust a generated contour and ask five things: did you
touch my data, why this shape and not another, what did you invent, does the topology hold, how do you know.

**Question.** One computed depth contour lies between two charted ones. **Why does it run here?** The film opens on that line, takes it
back to straight joins and brings it to its final place one decision at a time. It closes on the same frame.

**Form.** English titles, metres, silent, 1920x1080, 30 fps, about four minutes. The pictures have to prove it; a number appears only
where the picture needs it. Names on screen: **Leadline seabed** in comparisons, **synthetic bathymetry** once, where the method is introduced.

## How it is made

These are the rules that worked in the navigation film. Each one removed a fault the author had pointed out.

1. **One question from the first frame to the last.** Each scene answers the one before it and raises the next. A scene that only shows a feature is cut.
2. **One world.** The same renderer, materials, palette and title bar as the navigation film (`tools/film/film_navigation.py` and the `shot_*.py` files).
   Flat S-52 look, no plastic, no shadows, a coastline round all land.
3. **One place, one camera move.** No cut inside a place. Places change by a smooth transition.
4. **A comparison stands still.** The camera is locked and one rule changes. The line before the change stays as a thin ghost, so the viewer sees how far it moved.
5. **Gold never moves.** Charted contours and soundings are gold and keep their place in every frame. Computed contours are white. The line the film follows is the one thicker line.
6. **First the trouble, then the rule, then the line moves.** The fault is seen before its remedy is named.
7. **A section is taken from a still camera.** The line of the cut is drawn on the bed, then the front part fades. No plane travels through the ground.
8. **Draw it as the trade draws it.** Look at textbook and paper figures of the subject before the first still.
9. **Hold.** Every finished state rests long enough to be compared; the closing comparison rests longest.
10. **Text.** A title and one line. The rule's source stands in the chip at the top right. Parameter names stay out of the titles; where a control is turned, its value stands beside the line.
11. **The program makes the picture.** Both states of every pair are real runs that differ in one setting. Defaults are read from `leadline params --json`. No value is raised to make an effect show.
12. **A fault in the picture is a fault in the engine until shown otherwise** ([J3](../../docs/SURFACE_RULES.md)). Find the cause and file it. Do not move the camera away from it.
13. **Flat triangles are the starting point, not the yardstick** ([J1](../../docs/SURFACE_RULES.md)). The film never says "better than triangles" as proof.

## Scenes

Places: the channel in Louisiana (US5LMOEE), Lituya Bay in Alaska (US5AK1NB), one quay. No fourth place.

### 1 · line · Why does this line run here?

**Covers.** DATA, FIXED

**Picture.** Louisiana, flat chart, gold contours and depths. One white line draws itself between two gold ones. Everything else computed is absent.

**Leads to.** The chart does not hold this line. What is the simplest way to get it?

### 2 · joins · Straight joins break it

**Covers.** NAIVE, G1, DATA

**Picture.** The chart sinks into relief. Flat triangles join the charted depths; the line turns at every edge and crosses the channel. The gold has not moved.

**Leads to.** The mesh is too coarse here. It needs more vertices, and each must land on the right side of every edge.

### 3 · side · Left or right of the edge?

**Covers.** LIT, DATA

**Picture.** Close on one vertex beside a gold edge. A fine field of neighbouring positions, each coloured by the side it is given: with rounded arithmetic the
colours mix along the edge, with the exact test one clean border. Then back out to the mesh. The rounded field is ordinary floating point and is labelled so;
the exact one comes from the program's own predicate.
Sources: Shewchuk 1997; Kettner, Mehlhorn, Pion, Schirra & Yap 2008 for the form of the figure.

**Leads to.** Now a vertex can go in safely. At what depth?

### 4 · insert · One vertex, then the next

**Covers.** REBUILD, FIXED, DATA

**Picture.** One vertex goes in, only the faces round it change, it settles. Then the next ones, in the order the program chose. The line loses its corners as they arrive.

**Leads to.** What does "settles" mean?

### 5 · sheet · It settles like an elastic sheet

**Covers.** S1, LIT, REBUILD, DATA

**Picture.** The accepted square of four depths: two triangles fold, the sheet bends, the four points stay. Then the channel again: the tension is turned
from loose to its default, the value stands beside the line, the line swings and comes to rest. Smith & Wessel 1990.

**Leads to.** A sheet knows nothing of rivers. Between two deep soundings it leaves a shelf.

### 6 · channel · The line turns up the channel

**Covers.** P6, L1, DATA

**Picture.** Two deep soundings, the deep axis found between them, the bed carried along it. The line that crossed the river now runs along it.
One section across the channel from a still camera, both beds in it.

**Leads to.** A river has an axis. What shapes an open shore?

### 7 · shore · Five rules of the seabed

**Covers.** P1, P2, P3, P8, L6, LIT, DATA

**Picture.** Lituya Bay, one camera move with five stops. At each stop the rule is off, the fault is seen, the rule goes on, the line moves from its ghost:
steep near the land and gentle offshore (Dean 1991); close off the headland, spread in the bay (Munk & Traylor 1947); smooth along the shore and not across it
(Merwade et al. 2006); no false trough (Fritsch & Carlson 1980); no pit where nothing was sounded (Jacobson et al. 2012).
The order follows the camera's way.

**Leads to.** The rules shape the line we computed. What about the line we were given?

### 8 · source · The charted line has corners too

**Covers.** SRC, FIXED, DATA

**Picture.** Close on a bend of a gold contour. Its vertices light up. The straight pieces give way to a curve through the same vertices, which do not move.
Chip: experimental, display only ([#231](../../DECISIONS.md)).

**Leads to.** One line must stay sharp.

### 9 · quay · A quay is a wall

**Covers.** G6, DATA

**Picture.** A section square to a quay. Without the wall rule the bottom ramps up to the berth; with it the wall is vertical and the full depth stands against it.
Use the matched pair of [#264](../264_VERTICAL_QUAYS_GALLERY.md). A synthetic berth is labelled as one. No isobaths at a real quay until [#311](../../backlog/new/311_isobaths_at_real_quays.md) is done.

**Leads to.** The seabed is ready. Where does the line come from?

### 10 · cut · The line is a cut

**Covers.** S2, FINE, DATA

**Picture.** Louisiana again. A level plane comes down to the depth of our line and leaves it on the bed. More levels, more lines.

**Leads to.** It looks right. How do you know?

### 11 · hide · Hide a depth

**Covers.** HIDE, DATA

**Picture.** One charted sounding fades from the chart. The seabed is computed without it, the line settles, and a section through the place shows the bed.
Then the sounding comes back at its charted depth beside the bed, and the gap between them is marked with its size. Twice: a typical place, then the worst one.
Both come from one run over every sounding of the chart that can be hidden; typical is the median gap and worst is the largest, chosen by program and not by eye.
The comparison is with the charted depth only, not with flat triangles.

**Leads to.** Back to the first frame.

### 12 · answer · That is why it runs here

**Covers.** NAIVE, REBUILD, FIXED, FINE, DATA

**Picture.** The frame of scene 1, locked. The stages pass in order: straight joins, vertices, sheet, channel, final. Every earlier line stays as a ghost.
Then only gold and the final line, held for at least eight seconds.

### 13 · methods · Deterministic methods only. No AI inside.

**Covers.** METHODS, NOAI, LIT, CRED

**Picture.** The sheet of methods with their sources from the navigation film, then the credits.

## Order of work

1. **Find the frames:** [#310](../../backlog/new/310_frame_where_controls_move_the_isobath.md). Start from the pairs already measured in the
   [navigation gallery](../259_navigation_cut/GALLERY.md#isolated-comparisons-for-visual-review): at the 5 m contour P1 moves the line by 27 m, P2/P10 by 20 m, P8 by 35 m.
   They were made with engine `3c159c5e`; run them again with the current one. Headland and bay (P3) has no measured pair. Result: which line the film follows.
   A rule that moves it by less than about 8 px in every frame is reported to the author before its scene is drawn.
2. **Stills:** one finished frame per scene, scenes 3 and 11 first because nothing like them exists yet. One sheet to the author. Nothing moves before the yes.
3. **Render** scene by scene. Labels live in the frame files, so a change of wording needs no new render.
4. **Show only the whole film,** after every check below.

What can be taken from the navigation film: the flat chart, the relief, the insertion and the deep axis (`shot_river.py`), the four-point sheet, the rule pairs in the bay, the sheet of methods.
New: scenes 1, 3, 8, 9, 10, 11, 12, the ghost line, the headland pair.

## Done when

- [ ] `python3 tools/film/must_have.py engineering gates/259_film/ENGINEERING_SCREENPLAY.md` passes.
- [ ] In every pair the charted vertices and depths are compared by program and are identical.
- [ ] Every pair differs in one setting; the setting and the engine revision are written beside the run.
- [ ] No black frame and no single-frame jump over the whole file; no unintended stop longer than six seconds.
- [ ] The whole film was watched on a sheet of one frame every two seconds, each new scene more densely, and each finished state at full size.
- [ ] Shown without explanation, scene by scene, the titles alone tell why the line runs where it does.
- [ ] Inputs, runs and frames lie in one folder under `data/`, outside any worktree.

## Decided by the author, 2027-01-02

1. **Length.** About four minutes, and a short cut of 60 to 90 s from the same frames: scenes 1, 3, 4, 6 and 12.
2. **Chinese.** A second version with Chinese titles in place of the English ones, made after the English film is accepted.
3. **The scene "Hide a depth"** is in: scene 11.
