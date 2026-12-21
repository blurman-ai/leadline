# battery_v3 validation

Checks: chart has >= 2 contour levels and soundings (waived to >= 1 level for P5 and N2 no-isobath scenes per the spec); TSV loads with the manifest grid size; positives: non-empty truth mask, axis inside grid, analytic floor deeper than both banks along the axis, OPEN at >= 1 end (end within 2 dx of the grid border, or depth along the axis direction to 2 widths beyond never drops below floor-at-end - 0.25 x relief), length >= 6 x width, P2 no sounding within 2 widths of the axis, P4 NaN band in z_p1 crossing the truth axis, P5 no contour segment within 2 widths of the axis and >= 2 soundings near the axis; negatives: empty truth mask, N2/N3 closed (off the grid border), N2 no-isobath scene has no contour segment inside the pit support, N4 rims between pits >= 30 % of relief shallower than the floors.

## final_blind2 (legacy, untouched)

Built with the original weak openness rule (end basin deeper than ambient but shallower than the floor); its positive scenes are closed at both ends under the strengthened rule. Superseded by final_blind3.

| scene | class | result |
| --- | --- | --- |
| p11_ch_fb2_dx10.5 | P1 | legacy |
| p12_ch_fb2_dx11 | P1 | legacy |
| p13_ch_fb2_dx19.5 | P1 | legacy |
| p21_isob_fb2_dx20 | P2 | legacy |
| p22_isob_fb2_dx15 | P2 | legacy |
| p23_isob_fb2_dx20 | P2 | legacy |
| p31_shal_fb2_dx11.5 | P3 | legacy |
| p32_shal_fb2_dx19.5 | P3 | legacy |
| p33_shal_fb2_dx18.5 | P3 | legacy |
| p41_gap_fb2_dx16.5 | P4 | legacy |
| p42_gap_fb2_dx16.5 | P4 | legacy |
| p43_gap_fb2_dx13.5 | P4 | legacy |
| n11_plain_fb2_dx11.5 | N1 | legacy |
| n12_plain_fb2_dx17.5 | N1 | legacy |
| n13_plain_fb2_dx20 | N1 | legacy |
| n21_pit_fb2_dx10 | N2 | legacy |
| n22_pit_fb2_dx20 | N2 | legacy |
| n23_pit_fb2_dx18.5 | N2 | legacy |
| n31_depr_fb2_dx11.5 | N3 | legacy |
| n32_depr_fb2_dx17 | N3 | legacy |
| n33_depr_fb2_dx14 | N3 | legacy |
| n41_chain_fb2_dx13.5 | N4 | legacy |
| n42_chain_fb2_dx15 | N4 | legacy |
| n43_chain_fb2_dx14 | N4 | legacy |

24 scenes listed from the manifest (not revalidated).

## closed_v3

| scene | class | result |
| --- | --- | --- |
| p11_ch_cv3_dx14 | P1 | PASS |
| p12_ch_cv3_dx13 | P1 | PASS |
| p13_ch_cv3_dx19.5 | P1 | PASS |
| p21_isob_cv3_dx14.5 | P2 | PASS |
| p22_isob_cv3_dx18.5 | P2 | PASS |
| p23_isob_cv3_dx14.5 | P2 | PASS |
| p31_shal_cv3_dx18.5 | P3 | PASS |
| p32_shal_cv3_dx14 | P3 | PASS |
| p33_shal_cv3_dx12 | P3 | PASS |
| p41_gap_cv3_dx19 | P4 | PASS |
| p42_gap_cv3_dx17.5 | P4 | PASS |
| p43_gap_cv3_dx17 | P4 | PASS |
| n11_plain_cv3_dx10.5 | N1 | PASS |
| n12_plain_cv3_dx14.5 | N1 | PASS |
| n13_plain_cv3_dx15.5 | N1 | PASS |
| n21_pit_cv3_dx18 | N2 | PASS |
| n22_pit_cv3_dx18.5 | N2 | PASS |
| n23_pit_cv3_dx13.5 | N2 | PASS |
| n31_depr_cv3_dx15 | N3 | PASS |
| n32_depr_cv3_dx10.5 | N3 | PASS |
| n33_depr_cv3_dx10 | N3 | PASS |
| n41_chain_cv3_dx19.5 | N4 | PASS |
| n42_chain_cv3_dx19 | N4 | PASS |
| n43_chain_cv3_dx10 | N4 | PASS |

Result: 24/24 PASS.

## final_blind3

| scene | class | result |
| --- | --- | --- |
| p11_ch_fb3_dx19 | P1 | PASS |
| p12_ch_fb3_dx19 | P1 | PASS |
| p13_ch_fb3_dx18 | P1 | PASS |
| p21_isob_fb3_dx11 | P2 | PASS |
| p22_isob_fb3_dx16.5 | P2 | PASS |
| p23_isob_fb3_dx20 | P2 | PASS |
| p31_shal_fb3_dx12 | P3 | PASS |
| p32_shal_fb3_dx11 | P3 | PASS |
| p33_shal_fb3_dx14.5 | P3 | PASS |
| p41_gap_fb3_dx17 | P4 | PASS |
| p42_gap_fb3_dx17 | P4 | PASS |
| p43_gap_fb3_dx14 | P4 | PASS |
| n11_plain_fb3_dx17.5 | N1 | PASS |
| n12_plain_fb3_dx17.5 | N1 | PASS |
| n13_plain_fb3_dx10 | N1 | PASS |
| n21_pit_fb3_dx12.5 | N2 | PASS |
| n22_pit_fb3_dx10.5 | N2 | PASS |
| n23_pit_fb3_dx13 | N2 | PASS |
| n31_depr_fb3_dx19 | N3 | PASS |
| n32_depr_fb3_dx13.5 | N3 | PASS |
| n33_depr_fb3_dx15.5 | N3 | PASS |
| n41_chain_fb3_dx15.5 | N4 | PASS |
| n42_chain_fb3_dx11 | N4 | PASS |
| n43_chain_fb3_dx18 | N4 | PASS |

Result: 24/24 PASS.

## closed_v4

| scene | class | result |
| --- | --- | --- |
| p11_ch_cv4_dx10.5 | P1 | PASS |
| p12_ch_cv4_dx13.5 | P1 | PASS |
| p13_ch_cv4_dx19 | P1 | PASS |
| p21_isob_cv4_dx14.5 | P2 | PASS |
| p22_isob_cv4_dx16.5 | P2 | PASS |
| p23_isob_cv4_dx13 | P2 | PASS |
| p31_shal_cv4_dx14.5 | P3 | PASS |
| p32_shal_cv4_dx15 | P3 | PASS |
| p33_shal_cv4_dx13 | P3 | PASS |
| p41_gap_cv4_dx11 | P4 | PASS |
| p42_gap_cv4_dx13.5 | P4 | PASS |
| p43_gap_cv4_dx13 | P4 | PASS |
| p51_snd_cv4_dx19.5 | P5 | PASS |
| p52_snd_cv4_dx19.5 | P5 | PASS |
| p53_snd_cv4_dx11.5 | P5 | PASS |
| n11_plain_cv4_dx17.5 | N1 | PASS |
| n12_plain_cv4_dx12 | N1 | PASS |
| n13_plain_cv4_dx12 | N1 | PASS |
| n21_pit_cv4_dx17.5 | N2 | PASS |
| n22_pit_cv4_dx12.5 | N2 | PASS |
| n23_pit_cv4_dx17.5 | N2 | PASS |
| n31_depr_cv4_dx18 | N3 | PASS |
| n32_depr_cv4_dx18 | N3 | PASS |
| n33_depr_cv4_dx18.5 | N3 | PASS |
| n41_chain_cv4_dx19.5 | N4 | PASS |
| n42_chain_cv4_dx14.5 | N4 | PASS |
| n43_chain_cv4_dx14 | N4 | PASS |

Result: 27/27 PASS.

## final_blind4

| scene | class | result |
| --- | --- | --- |
| p11_ch_fb4_dx15.5 | P1 | PASS |
| p12_ch_fb4_dx16 | P1 | PASS |
| p13_ch_fb4_dx20 | P1 | PASS |
| p21_isob_fb4_dx11 | P2 | PASS |
| p22_isob_fb4_dx16.5 | P2 | PASS |
| p23_isob_fb4_dx11.5 | P2 | PASS |
| p31_shal_fb4_dx16.5 | P3 | PASS |
| p32_shal_fb4_dx18 | P3 | PASS |
| p33_shal_fb4_dx19 | P3 | PASS |
| p41_gap_fb4_dx11 | P4 | PASS |
| p42_gap_fb4_dx12.5 | P4 | PASS |
| p43_gap_fb4_dx16.5 | P4 | PASS |
| p51_snd_fb4_dx18.5 | P5 | PASS |
| p52_snd_fb4_dx18.5 | P5 | PASS |
| p53_snd_fb4_dx13 | P5 | PASS |
| n11_plain_fb4_dx15 | N1 | PASS |
| n12_plain_fb4_dx14.5 | N1 | PASS |
| n13_plain_fb4_dx10.5 | N1 | PASS |
| n21_pit_fb4_dx16 | N2 | PASS |
| n22_pit_fb4_dx11 | N2 | PASS |
| n23_pit_fb4_dx16.5 | N2 | PASS |
| n31_depr_fb4_dx14.5 | N3 | PASS |
| n32_depr_fb4_dx12.5 | N3 | PASS |
| n33_depr_fb4_dx16.5 | N3 | PASS |
| n41_chain_fb4_dx18 | N4 | PASS |
| n42_chain_fb4_dx18 | N4 | PASS |
| n43_chain_fb4_dx13.5 | N4 | PASS |

Result: 27/27 PASS.
