# 320 — Export computed isobaths as a standalone advisory S-57 cell

- Stage: product interop
- Module: EXPORT
- Complexity: hard — a second chart profile, spatial attributes and application checks
- Depends on: #319 (shared ISO 8211 records and quantized contour transfer)
- Filed: 2027-01-01 (split from #319)
- Started: 2026-12-31 (worktree clock)
- Touches: export, CLI, tests and interop gate

Add `leadline export <chart> <prefix> --format s57` so software with an existing
S-57 reader can import the same advisory contours as the S-101 export. Reuse
the clean-room ISO 8211 framing and GEOREF coordinates. Encode DEPCNT / VALDCO,
QUAPOS = 4 on its spatial records, and the obligatory meta objects. Preserve
model confidence with the means available in S-57. Use an unofficial producer
identity and a clear advisory marking. Leave the source cell in place.

- [ ] GDAL S57 reads all contours. Compare depths and vertices on both #319 charts.
- [ ] Open the result in OpenCPN if it can be run on the host.
- [ ] Verify the S-57 cell size and text limits with all contour segments and document any refusal.

Public sources: [S-57 3.1 Part 3](https://docs.iho.int/iho_pubs/standard/S-57Ed3.1/31Main.pdf),
[Appendix B.1](https://docs.iho.int/iho_pubs/standard/S-57Ed3.1/20ApB1.pdf)
and the [Use of the Object Catalogue](https://iho.int/uploads/user/pubs/standards/s-57/S-57%20Appendix%20B.1%20Annex%20A_Ed%204.4.0_FINAL.pdf).
