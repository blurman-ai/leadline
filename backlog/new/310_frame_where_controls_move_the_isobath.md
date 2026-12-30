# 310 — A frame where every control visibly moves the isobath

- Stage: showcase; status: new.
- Module: film (#259), engineering film "What Moves an Isobath".
- Depends on: none to start. The quay control needs the branch of #264 (`bb/264-thr_e9j9abqcgj`), not yet on `master`.
- Complexity: medium.
- Filed: 2026-12-30 by the author's request.

## Question

The [engineering screenplay](../../gates/259_film/ENGINEERING_SCREENPLAY.md) switches eleven controls one at a time
and the viewer must see one computed isobath move each time. On which real chart, in which frame, does that happen?
Without the answer the film has no picture: on an arbitrary frame most controls move the line by less than its width.

A useful answer lets us fix the place and the camera of the engineering film before the style frame
([docs/FILM.md](../../docs/FILM.md), gate 2).

## What is asked

For each control of the screenplay table, a pair of states, off and on, with everything else at the product default:

1. flat triangles (`--surface naive`) against the default surface;
2. vertex insertion;
3. tension of the elastic solve (`tensionScale`);
4. monotone slope, P1 (`fcNormalWeight`, `navierContours`);
5. shore profile, P2/P10 (`adaptiveDepthPower`, `depthPower`);
6. headland and bay, P3 (`planCurvGain`);
7. smoothing along the strike, P8 (`anisoGain`);
8. channel axis and bed (#255, #258);
9. source isobaths as curves through their original vertices (#231, display only, experimental);
10. quay wall, P4 (#264);
11. slicing step (`interval`).

Parameter names and defaults: `leadline params --json` and [the flag audit](../../docs/PARAM_FLAG_AUDIT.md). Rows the
product CLI no longer carries are set through `leadline_lab` or the struct field, as the audit describes.

## Done when

- [ ] A table: control, chart, frame (centre and width in chart metres), the isobath level watched, and how far the
      line moves between off and on, in metres and in pixels at 1920×1080.
- [ ] One frame serves as many controls as possible. For each control it does not serve, the other frame and why.
- [ ] A control whose line moves less than about 8 px in every frame tried is reported as such, with the frames tried.
      Do not raise a parameter beyond its default to make it show; an exaggerated value is labelled as one.
- [ ] One contact sheet of the off and on stills, same camera within each pair, in `gates/310_isobath_controls/`.
- [ ] The charted points and source isobaths are identical in every pair, checked, not assumed. For control 9 the
      original vertices are identical and the screenplay says the curve is display only.
- [ ] The frame avoids the defects of #304 and the open visual criterion of #264 (isobaths at real quays).

## Where to look first

Existing material, not a prescription: the pairs in [gates/259_navigation_cut/](../../gates/259_navigation_cut/GALLERY.md)
(`ab_p1*.png`, `ab_p2_p10.png`, `ab_p8_*.png`, `ab_channel_beds.png`, `ab_mesh_density.png`, `ab_source_curves.png`,
`demo1_*.png`, `final_naive_vs_full_pair.png`), the channel of US5LMOEE (#303), and the synthetic berth and real-chart
crops of #264.
