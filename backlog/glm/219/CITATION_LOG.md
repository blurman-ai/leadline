# #219 citation verification log

Pass date: 2026-12-15. Reproducible check script:
`python3 backlog/glm/219/verify_citations.py > backlog/glm/219/citation_check_output.txt`.
Raw output (`citation_check_output.txt`): **55 DOI records OK, 0 DOI ERR**, plus 5 non-DOI
OpenAlex records and 4 public-document URLs recorded as fetched. Only public metadata/proceedings/
standards were used; no paywalled full text was relied on for a shortlisted formula.

## Verified DOIs (Crossref metadata; title/authors/year/venue checked in output)

Pattern/morphometry: Jasiewicz & Stepinski 2013 `10.1016/j.geomorph.2012.11.005`; Guisan, Weiss &
Weiss 1999 `10.1023/A:1009841519580`; Lundblad et al. 2006 `10.1080/01490410600738021`; Walbridge
et al. 2018 `10.3390/geosciences8030094`; Wilson et al. 2007 `10.1080/01490410701295962`; Fisher,
Wood & Cheng 2004 `10.1111/j.0020-2754.2004.00117.x`; Burrough et al. 2000
`10.1016/S0165-0114(99)00011-1`; MacMillan et al. 2000 `10.1016/S0165-0114(99)00014-7`; Zevenbergen
& Thorne 1987 `10.1002/esp.3290120107`; Lecours et al. 2016 `10.5194/hess-20-3207-2016`.

Topology/segmentation: Edelsbrunner, Letscher & Zomorodian 2002 `10.1007/s00454-002-2885-2`;
Edelsbrunner, Harer & Zomorodian 2003 `10.1007/s00454-003-2926-5`; Carr, Snoeyink & Axen 2003
`10.1016/S0925-7721(02)00093-7`; Bremer et al. 2004 `10.1109/TVCG.2004.3`; Cohen-Steiner,
Edelsbrunner & Harer 2007 `10.1007/s00454-006-1276-5`; Bauer, Lange & Wardetzky 2012
`10.1007/s00454-011-9350-z`; Vincent & Soille 1991 `10.1109/34.87344`; Najman & Schmitt 1996
`10.1109/34.546254`; Cousty et al. 2009 `10.1109/TPAMI.2008.173`; Adams & Bischof 1994
`10.1109/34.295913`; Lavoue et al. 2005 `10.1016/j.cad.2004.09.001`; Shamir 2008
`10.1111/j.1467-8659.2007.01103.x`.

Graph/soft/phase-field: Grady 2006 `10.1109/TPAMI.2006.233`; Zhou & Scholkopf 2004
`10.1007/978-3-540-28649-3_29`; Bengio et al. 2006 `10.7551/mitpress/9780262033589.003.0011`;
Coifman & Lafon 2006 `10.1016/j.acha.2006.04.006`; Belkin & Niyogi 2003
`10.1162/089976603321780317`; Boykov, Veksler & Zabih 2001 `10.1109/34.969114`; Ishikawa 2003
`10.1109/TPAMI.2003.1233908`; Boykov & Kolmogorov 2004 `10.1109/TPAMI.2004.60`; Kolmogorov & Zabih
2004 `10.1109/TPAMI.2004.1262177`; Modica 1987 `10.1007/BF00251230`; Mumford & Shah 1989
`10.1002/cpa.3160420503`; Ambrosio & Tortorelli 1990 `10.1002/cpa.3160430805`; Chambolle 2004
`10.1023/B:JMIV.0000011325.36760.1e`; Chambolle & Pock 2011 `10.1007/s10851-010-0251-1`;
Chambolle, Cremers & Pock 2012 `10.1137/110856733`; Lellmann & Schnorr 2011 `10.1137/100805844`;
Vese & Chan 2002 `10.1023/A:1020874308076`; Kazhdan & Hoppe 2013 `10.1145/2487228.2487237`;
Levin et al. 2008 `10.1109/TPAMI.2007.1177`.

Anisotropic/directional/flow: Perona & Malik 1990 `10.1109/34.56205`; Bigun, Granlund & Wiklund
1991 `10.1109/34.85668`; Weickert 1999 `10.1023/A:1008009714131`; Palacios-Velez & Cuevas-Renaud
1986 `10.1016/0022-1694(86)90169-1`; Tarboton et al. 1991 `10.1002/hyp.3360050107`; Zhang et al.
2018 `10.1111/tgis.12294`; Fagherazzi et al. 1999 `10.1029/1999WR900236`; Passalacqua et al.
2010 `10.1029/2009JF001254`; Orlandini et al. 2003 `10.1029/2002WR001639`; Moretti & Orlandini
2023 `10.1029/2022JF006943`.

Hydrography/coupling: Harris et al. 2014 `10.1016/j.margeo.2014.01.011`; Chung 2005
`10.1007/s00026-005-0237-z`; Garcke et al. 1998 `10.1016/S0167-2789(97)00227-3`; Garcke et al.
1999 `10.1137/S0036139998334895`.

## Non-DOI / standards / full-text-verified sources

| Item | Verification route | Status |
|---|---|---|
| Weiss 2001, "Topographic position and landforms analysis" poster | OpenAlex W2272894421 (author Andrew D. Weiss, 2001) | `[metadata verified]`; poster PDF not fetched |
| Guisan, Weiss & Weiss 1999 TPI formula | Crossref DOI above | `[metadata verified]` |
| Wood 1996 PhD thesis, "The geomorphological characterisation of Digital Elevation Models" | OpenAlex W143850130 + Leicester handle 2381/34503 | `[metadata verified]`; full text not downloaded |
| Stepinski & Jasiewicz 2011, "Geomorphons — a new approach to classification of landforms", Proc. Geomorphometry 2011, 109–112 | Public PDF at `geomorphometry.org/uploads/pdf/pdf2011/StepinskiJasiewicz2011geomorphometry.pdf` downloaded and text read | `[full text verified]` (line-of-sight, ternary pattern, 498 patterns, 10 common classes) |
| Zhou, Bousquet, Lal, Weston & Scholkopf 2004, "Learning with Local and Global Consistency" | NeurIPS 2003 proceedings page + PDF downloaded/read (`proceedings.neurips.cc/.../87682805257e619d49b8e0dfdc14affa-Paper.pdf`), OpenAlex W2154455818 | `[full text verified]` |
| Zhu & Ghahramani 2002, CMU-CALD-02-107 | OpenAlex W1630959083, UCL Discovery record 185718 | `[metadata verified]` |
| Weickert 1998, *Anisotropic Diffusion in Image Processing* (Teubner) | OpenAlex W1480546554 | `[metadata verified]`; 1999 CED paper DOI verified separately |
| IHO S-44 Ed. 6.1.0 (2022) | PDF downloaded (52 pages), text searched for Feature / Significant Feature / least depth | `[full text verified]` |
| IHO S-101 Feature Catalogue v1.1.0 (2023-02-02) | Public XML from `github.com/iho-ohi/S-101-Documentation-and-FC` downloaded; feature names/definitions extracted | `[full text verified]` |
| IHO S-4 Ed. 4.9.0 (2021) | Direct PDF fetch timed out at 4.1 MB of 12.5 MB; claims carried from already-verified `HYDROGRAPHIC_BANKS_DEPRESSIONS_DIGEST.md` | `[from prior verified digest]` |
| Harris et al. 2014 "Geomorphology of the oceans" | Crossref DOI above | `[metadata verified]`; full text paywalled/not read; not quoted verbatim |

## Corrections / cautions found in this pass

- `docs/refs` older `LOCAL_RELAXATION_BIHARMONIC_DIGEST.md` / `HYDROGRAPHIC` mention of
  Cohen-Steiner et al. 2007 used DOI `10.1007/s00454-006-1271-x` in one place; Crossref resolves
  that suffix to an unrelated k-median paper. The correct DOI is **`10.1007/s00454-006-1276-5`**
  (Discrete Comput. Geom. 37:103–120, 2007). Recorded here; older digest not edited in #219.
- `HYDROGRAPHIC_BANKS_DEPRESSIONS_DIGEST.md` gave Najman & Schmitt 1996 DOI as `10.1109/34.544037`
  (not found); correct is **`10.1109/34.546254`** (TPAMI 18(12):1163–1173). Recorded here.
- Edelsbrunner, Letscher & Zomorodian 2002 DOI is **`10.1007/s00454-002-2885-2`** (not the
  truncated suffix sometimes cited). Carr et al. 2003 DOI is `10.1016/S0925-7721(02)00093-7`.
- Cousty et al. watershed cuts: Crossref metadata reports TPAMI 31:1362–1374, 2009 (online first
  2008 DOI). Cite year 2009 per Crossref; issue details not re-verified.
- Chambolle & Pock 2011: Crossref date-parts 2010, volume 40:120–145 (issue year 2011). Cite 2011
  as in common literature; metadata checked.
- S-4 direct PDF link was partially downloaded (HTTP 200, timeout); if future work needs verbatim
  S-4 quotes, re-fetch with resume (`curl -C -`) on a faster link.
