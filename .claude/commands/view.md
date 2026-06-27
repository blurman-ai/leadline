Build, export data, and open interactive three.js viewer in browser "right now".

No arguments. Run as `/view`.

This is **pure visualization** (backlog task 052): viewer only reads already computed
naive/geomorph surfaces and renders them. No reconstruction logic here.

## What it does

Run one script — it does everything:

```
scripts/view.sh
```

Script: (1) builds `build/debug` (configures if needed), (2) `leadline viewer-export
tools/viewer` → `viewer_data.js` + `section_golden.txt`, (3) starts local
`python3 -m http.server` (ES-modules blocked on `file://`, so http is needed),
(4) opens `http://localhost:8777/viewer.html` via `xdg-open`.

Run `scripts/view.sh` in background (`run_in_background`) since http-server does not terminate.
Tell user the URL from output. Server persists between runs; repeat `/view`
re-exports data and reuses server (refresh browser tab).

## What author will see (gate for task 052)

- Mouse orbit (OrbitControls), wheel zoom.
- Radio **naive / geomorph** — changes surface z on the fly (same triangulation).
- Slider **L** — isobath (face-marching, contract `src/contour_tin.cpp`) slides in real time.
- Layer checkboxes: truth, TIN edges, constrained (own color), walls (own color), contours, soundings, section.
- Vertical exaggeration slider.

## Stop server

```
kill $(cat /tmp/leadline_viewer.pid)
```

For ParaView variant (slicing slider out of box, no browser) — `/view-paraview`.