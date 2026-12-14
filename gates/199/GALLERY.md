# #199 gallery — excused vs unexcused breaks of the hidden reference isobath

Gitignored images (gates/*.png, gates/**/*_GALLERY.md by convention); regenerate with:

```sh
for c in GR4APP12 JP44MONC NO5D1211 AU439145; do
  ./build/debug/iso_quality --chart data/enc/crossband/$c.chart --all-rungs --worst 5 \
      --gallery gates/199/cases_$c.tsv --out gates/199/promer_$c.txt
  python3 tools/plot_break_gallery.py gates/199/cases_$c.tsv gates/199/gallery/$c 900
done
```

Per case: blue = shallow bracket rung, orange = deep bracket rung, green = the hidden reference (held-out)
rung, red X = the break under judgement, dashed red circle = the derived near (the reach of the source break
that covers it). A break is *excused* when it lies inside that circle.

| cell | reference breaks | excused | unexcused |
|---|---|---|---|
| GR4APP12 | 109 | 30 (27 %) | 79 |
| JP44MONC | 12 | 1 (8 %) | 11 |
| NO5D1211 | 70 | 52 (74 %) | 18 |
| AU439145 (held back) | 284 | 231 (81 %) | 53 |

What the pictures show:

- GR4APP12 `00_excused`: a 5 m **foldback** 782 m from a 10 m corner inside a 1665 m strip. Excused, but the
  distance is along the line, not across the strip: the reach is a cross-strip quantity and is generous in a
  wide strip. Limitation recorded in DECISIONS, not tuned away.
- GR4APP12 `05_unexcused`: a 154 deg foldback of the 20 m line at (14132, 16872); neither 10 m nor 30 m turns
  within 1566 m, so it is refused. As a hydrographer I would question the charted hairpin itself.
- GR4APP12 `06_unexcused`: a 10 m foldback at (28940, 7468), 5786 m from any 5/20 m break (reach 88 m) — the
  level-only feature the rule refuses; the same shape as the 5 m shoal ring near (14125, 4106) found in the
  exploration, 6.4 km from any 2/10 m break.
- AU439145 `00_excused`: the 2 m corner at (33001, 83147) sits under the 0 m rung's own fold — an inherited
  corner, excused at 2011 m because the 0/5 m strip is 2527 m wide there.
- NO5D1211 `00_excused`: 123.8 deg at d = 11.6 m inside a 19 m reach — a tight, unambiguous excuse.
