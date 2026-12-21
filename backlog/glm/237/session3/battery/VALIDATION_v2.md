# battery_v2 validation (#237)

Generator: `make_battery_v2.py` (seed 23701 closed, 23702 final_blind); validator: `validate_battery_v2.py`. All checks reconstruct the analytic scene from `params.json` and inspect the on-disk chart, TSV, truth mask and manifest.

## Checks

- chart: >= 2 contour levels with segments, >= 1 sounding, >= 2 levels cut the feature band
- TSV: loads, row count == nx*ny, x/y coordinates == manifest grid
- positives (P1-P4): truth mask non-empty and equal to the analytic mask; every truth axis inside the grid and length >= 6 x width; analytic floor deeper than both banks at >= 20 clean samples along each axis (junction zones excluded)
- spec parameter ranges: P1/P2/P4 width 80-250 m, relief 3-10 m; P3 width 50-120 m, relief 1.2-2.0 m, bed depth <= 3 m; P4 band width 50-150 m, crossing 40-90 deg
- P2: no sounding within 2 widths of any axis; >= 10 soundings remain on the chart
- P4: NaN cells in z_p1 == declared band, band crosses the truth axis/mask, channel cells near both axis ends outside the band are not NaN
- negatives (N1-N4): truth mask empty; N2/N3/N4 feature support clear of the grid border
- N4: 3-6 pits, diameter 150-350 m, adjacent spacing 1.1-1.7 D, rim between adjacent pits shallower than floors by >= 30 % of relief
- grid ranges: dx 10-20 m, 120-200 cells per side, sounding step 3-8 cells
- no two scenes (within or across sets) share parameters

## Result: PASS

All 40 scenes (24 closed, 16 final_blind) pass every check.

## Closed set scenes

- `p11_ch_c_dx15` — P1 (branch): grid 192x120, dx 15.0 g, snd_step 4, base0 8.319; axes: w=178.51 rel=8.709 hb=38.55 sl=0.1717 npts=2 | w=106.28 rel=5.535 hb=25.61 sl=0.2011 npts=25; end_basin amp=4.747 sigma=251.26 at (2270.93,616.73)
- `p12_ch_c_dx14` — P1 (straight): grid 134x171, dx 14.0 g, snd_step 8, base0 6.933; axes: w=137.54 rel=5.52 hb=38.54 sl=0.1826 npts=2; end_basin amp=3.22 sigma=244.2 at (1311.14,1090.24)
- `p13_ch_c_dx12.5` — P1 (straight): grid 139x196, dx 12.5 g, snd_step 5, base0 7.575; axes: w=116.69 rel=7.978 hb=35.15 sl=0.344 npts=2; end_basin amp=4.531 sigma=259.12 at (249.39,863.69)
- `p21_isob_c_dx18.5` — P2 (straight): grid 139x141, dx 18.5 g, snd_step 7, base0 6.633; axes: w=195.47 rel=8.037 hb=49.89 sl=0.168 npts=2; end_basin amp=4.064 sigma=496.8 at (2038.03,2123.78)
- `p22_isob_c_dx19` — P2 (branch): grid 151x151, dx 19.0 g, snd_step 8, base0 9.937; axes: w=163.37 rel=5.227 hb=38.65 sl=0.1214 npts=2 | w=119.86 rel=3.661 hb=36.74 sl=0.1579 npts=25; end_basin amp=2.225 sigma=482.0 at (1797.75,2507.39)
- `p23_isob_c_dx19.5` — P2 (straight): grid 171x197, dx 19.5 g, snd_step 8, base0 7.334; axes: w=183.45 rel=3.96 hb=44.63 sl=0.0841 npts=2; end_basin amp=1.944 sigma=549.26 at (1236.58,480.36)
- `p31_shal_c_dx18` — P3 (straight): grid 143x179, dx 18.0 g, snd_step 7, base0 0.035; axes: w=110.77 rel=1.577 hb=24.44 sl=0.051 npts=2; end_basin amp=0.765 sigma=353.35 at (876.2,1731.49)
- `p32_shal_c_dx20` — P3 (bent): grid 164x126, dx 20.0 g, snd_step 5, base0 0.306; axes: w=69.75 rel=1.611 hb=21.14 sl=0.1173 npts=33; end_basin amp=0.776 sigma=453.23 at (3070.28,1492.56)
- `p33_shal_c_dx10` — P3 (straight): grid 159x170, dx 10.0 g, snd_step 8, base0 0.284; axes: w=100.77 rel=1.302 hb=26.5 sl=0.0545 npts=2; end_basin amp=0.73 sigma=252.66 at (439.79,1298.87)
- `p41_gap_c_dx17` — P4 (straight): grid 168x160, dx 17.0 g, snd_step 7, base0 7.866; axes: w=226.08 rel=4.469 hb=74.83 sl=0.117 npts=2; end_basin amp=2.5 sigma=392.78 at (664.49,1438.14); NaN band w=90.78 crossing=84.15deg normal=9.1deg p0=(1228.5,1588.72)
- `p42_gap_c_dx12.5` — P4 (branch): grid 182x120, dx 12.5 g, snd_step 6, base0 8.735; axes: w=203.56 rel=8.588 hb=53.73 sl=0.1787 npts=2 | w=114.76 rel=6.323 hb=35.54 sl=0.2895 npts=25; end_basin amp=4.504 sigma=236.9 at (2018.12,281.39); NaN band w=65.28 crossing=80.65deg normal=322.13deg p0=(911.8,882.61)
- `p43_gap_c_dx14` — P4 (straight): grid 154x184, dx 14.0 g, snd_step 3, base0 8.083; axes: w=181.31 rel=9.533 hb=63.21 sl=0.3474 npts=2; end_basin amp=4.784 sigma=320.28 at (1074.73,1958.29); NaN band w=131.65 crossing=88.64deg normal=124.53deg p0=(1365.17,1556.8)
- `n11_plain_c_dx17` — N1 (tilted): grid 139x191, dx 17.0 g, snd_step 5, base0 8.085
- `n12_plain_c_dx15.5` — N1 (tilted): grid 129x162, dx 15.5 g, snd_step 7, base0 6.409
- `n13_plain_c_dx13.5` — N1 (tilted): grid 186x194, dx 13.5 g, snd_step 3, base0 7.581
- `n21_pit_c_dx11` — N2: grid 182x130, dx 11.0 g, snd_step 5, base0 6.383; pit a=263.5 ratio=6.8 theta=44.29 relief=4.355 f0=0.429 at (845.99,314.01)
- `n22_pit_c_dx19.5` — N2: grid 123x146, dx 19.5 g, snd_step 7, base0 8.479; pit a=667.82 ratio=6.285 theta=126.63 relief=6.569 f0=0.622 at (1248.92,752.57)
- `n23_pit_c_dx17.5` — N2: grid 186x171, dx 17.5 g, snd_step 3, base0 7.539; pit a=939.46 ratio=9.588 theta=152.68 relief=7.692 f0=0.372 at (1891.44,1342.16)
- `n31_depr_c_dx15.5` — N3: grid 140x200, dx 15.5 g, snd_step 5, base0 6.376; depression rx=336.17 ratio=7.423 theta=21.7 relief=4.098 at (1197.39,1447.51)
- `n32_depr_c_dx18` — N3: grid 140x122, dx 18.0 g, snd_step 4, base0 7.341; depression rx=412.91 ratio=3.508 theta=87.67 relief=4.355 at (1864.82,1252.16)
- `n33_depr_c_dx18.5` — N3: grid 169x199, dx 18.5 g, snd_step 3, base0 7.971; depression rx=656.7 ratio=8.538 theta=2.5 relief=4.204 at (1540.46,2915.93)
- `n41_chain_c_dx10.5` — N4: grid 158x138, dx 10.5 g, snd_step 8, base0 9.298; 5 pits D=198.13 spacing=1.641xD relief=4.397 arc=0.0104 centers=[[1322.96, 218.28], [1112.27, 466.22], [905.96, 717.67], [705.82, 974.05], [510.06, 1233.94]]
- `n42_chain_c_dx19` — N4: grid 136x139, dx 19.0 g, snd_step 7, base0 8.824; 4 pits D=294.69 spacing=1.32xD relief=3.735 arc=0.0503 centers=[[1151.33, 1096.75], [1375.29, 1418.97], [1636.88, 1707.03], [1936.11, 1960.9]]
- `n43_chain_c_dx19` — N4: grid 128x152, dx 19.0 g, snd_step 3, base0 9.784; 3 pits D=282.79 spacing=1.661xD relief=3.963 arc=0.0169 centers=[[1382.12, 622.63], [914.62, 671.53], [451.5, 751.91]]

## Final blind set (names and classes only)

- `p11_ch_b_dx14.5` — P1
- `p12_ch_b_dx14.5` — P1
- `p21_isob_b_dx17` — P2
- `p22_isob_b_dx17.5` — P2
- `p31_shal_b_dx19` — P3
- `p32_shal_b_dx20` — P3
- `p41_gap_b_dx18` — P4
- `p42_gap_b_dx16.5` — P4
- `n11_plain_b_dx16.5` — N1
- `n12_plain_b_dx15.5` — N1
- `n21_pit_b_dx13.5` — N2
- `n22_pit_b_dx12` — N2
- `n31_depr_b_dx18.5` — N3
- `n32_depr_b_dx18.5` — N3
- `n41_chain_b_dx18` — N4
- `n42_chain_b_dx19` — N4
