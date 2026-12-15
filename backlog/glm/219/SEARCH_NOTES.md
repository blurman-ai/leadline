# #219 search notes

Date: 2026-12-15. Tools: Crossref REST (`api.crossref.org`), OpenAlex (`api.openalex.org`),
NeurIPS proceedings PDF, Geomorphometry 2011 proceedings PDF, IHO public PDFs, OpenAlex/DOI landing
records. No web search engine was usable (DuckDuckGo HTML returned empty); bibliographic verification
was done by DOI/OpenAlex/proceedings lookup directly.

## Clusters queried

1. Pattern/morphometric point classifiers: geomorphons (Jasiewicz & Stepinski 2013 journal DOI;
   Stepinski & Jasiewicz 2011 proceedings PDF read for the line-of-sight/ternary/498-pattern/10-class
   description), multi-scale TPI/BPI (Weiss 2001, Lundblad 2006, Wilson 2007, Walbridge 2018),
   quadric curvature/fuzzy landform elements (Zevenbergen & Thorne 1987, Wood 1996, Burrough 2000,
   MacMillan 2000, Fisher-Wood-Cheng 2004).
2. Topological segmentation: Morse–Smale/persistence (Edelsbrunner et al. 2002/2003, Carr et al. 2003,
   Bremer et al. 2004, Cohen-Steiner et al. 2007, Bauer et al. 2012), watershed/hierarchy
   (Vincent-Soille 1991, Najman-Schmitt 1996, Cousty et al. 2009), region growing on meshes
   (Adams-Bischof 1994, Lavoue et al. 2005, Shamir 2008).
3. Graph/soft segmentation: random walker (Grady 2006), label propagation (Zhu-Ghahramani 2002,
   Zhou et al. 2004, Bengio et al. 2006, Coifman-Lafon 2006, Belkin-Niyogi 2003), graph cuts/Potts
   (Boykov et al. 2001, Ishikawa 2003, Boykov-Kolmogorov 2004, Kolmogorov-Zabih 2004), convex
   multilabel/phase-field (Modica 1987, Mumford-Shah 1989, Ambrosio-Tortorelli 1990, Chambolle 2004,
   Chambolle-Pock 2011, Chambolle-Cremers-Pock 2012, Lellmann-Schnorr 2011, Vese-Chan 2002),
   screened Poisson (Kazhdan-Hoppe 2013, Levin et al. 2008).
4. Anisotropic/directional: structure tensor/orientation (Bigun et al. 1991), Perona-Malik 1990,
   Weickert 1998 book (OpenAlex record) and 1999 CED paper DOI, flow routing/accumulation on TIN
   (Palacios-Velez & Cuevas-Renaud 1986, Tarboton et al. 1991, Zhang et al. 2018), thalweg/channel
   networks (Fagherazzi et al. 1999, Passalacqua et al. 2010, Orlandini et al. 2003, Moretti &
   Orlandini 2023).
5. Hydrographic vocabulary: IHO S-44 Ed. 6.1.0 PDF (definitions of feature/significant feature,
   shoal least-depth practice), IHO S-4 Ed. 4.9.0 (already verified in
   `HYDROGRAPHIC_BANKS_DEPRESSIONS_DIGEST.md`; local PDF fetch timed out at 4 MB of 12.5 MB on this
   link), IHO S-101 Feature Catalogue v1.1.0 XML from `iho-ohi/S-101-Documentation-and-FC` (verified
   names/definitions Depth Area, Depth Contour, Sounding, Dredged Area, Seabed Area, Category of
   Slope/Slope Topline, Sea Area/Named Water Area), Harris et al. 2014 DOI metadata.
6. Nested/asymmetric coupling: directed graph Laplacian (Chung 2005), asymmetric pairwise terms
   (Kolmogorov-Zabih 2004), multi-phase surface tensions (Garcke et al. 1998/1999), multiphase level
   sets (Vese-Chan 2002).

## Access flags / not obtainable

- Weiss 2001 poster: metadata only via OpenAlex W2272894421; poster PDF not fetched (no stable host
  URL found). Method formula quoted from the widely reused TPI definition in Guisan et al. 1999 DOI
  (verified) and Wilson 2007; cited as poster + metadata.
- Wood 1996 PhD thesis: OpenAlex W143850130 + Leicester handle `2381/34503`; full text not downloaded.
- IHO S-4 Ed. 4.9.0: previous digest verified verbatim; direct download timed out this pass (partial
  PDF), so S-4 claims are marked [from prior verified digest] and S-44/S-101 were re-verified now.
- Some publisher pages are paywalled; all shortlisted method citations were verified from Crossref /
  OpenAlex metadata and/or public proceedings PDF; no proprietary/unpublished method entered the
  shortlist.
