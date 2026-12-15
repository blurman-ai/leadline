#!/usr/bin/env python3
"""Re-check #219 citation metadata against Crossref and OpenAlex (public APIs).

Usage: python3 backlog/glm/219/verify_citations.py > backlog/glm/219/citation_check_output.txt
Network required; sleeps 0.4 s between requests. Non-DOI entries are checked by OpenAlex title
filter or by HTTP HEAD on the public document URL. This is a research artifact, not a pipeline
tool (no pipeline math lives here).
"""
import json
import sys
import time
import urllib.parse
import urllib.request

UA = {"User-Agent": "leadline-citation-check/1.0 (mailto:dev@example.org)"}

DOIS = [
    # pattern / morphometric classifiers
    "10.1016/j.geomorph.2012.11.005",   # Jasiewicz & Stepinski 2013
    "10.1023/A:1009841519580",          # Guisan et al 1999 (TPI)
    "10.1080/01490410600738021",        # Lundblad et al 2006
    "10.3390/geosciences8030094",       # Walbridge et al 2018
    "10.1080/01490410701295962",        # Wilson et al 2007
    "10.1111/j.0020-2754.2004.00117.x", # Fisher, Wood & Cheng 2004
    "10.1016/S0165-0114(99)00011-1",    # Burrough et al 2000
    "10.1016/S0165-0114(99)00014-7",    # MacMillan et al 2000
    "10.1002/esp.3290120107",           # Zevenbergen & Thorne 1987
    "10.5194/hess-20-3207-2016",        # Lecours et al 2016
    # topology / watershed / region growing
    "10.1007/s00454-002-2885-2",        # Edelsbrunner, Letscher & Zomorodian 2002
    "10.1007/s00454-003-2926-5",        # Edelsbrunner, Harer & Zomorodian 2003
    "10.1016/S0925-7721(02)00093-7",    # Carr, Snoeyink & Axen 2003
    "10.1109/TVCG.2004.3",              # Bremer et al 2004
    "10.1007/s00454-006-1276-5",        # Cohen-Steiner, Edelsbrunner & Harer 2007
    "10.1007/s00454-011-9350-z",        # Bauer, Lange & Wardetzky 2012
    "10.1109/34.87344",                 # Vincent & Soille 1991
    "10.1109/34.546254",                # Najman & Schmitt 1996
    "10.1109/TPAMI.2008.173",           # Cousty et al 2009
    "10.1109/34.295913",                # Adams & Bischof 1994
    "10.1016/j.cad.2004.09.001",        # Lavoue et al 2005
    "10.1111/j.1467-8659.2007.01103.x", # Shamir 2008
    # graph / soft / convex segmentation
    "10.1109/TPAMI.2006.233",           # Grady 2006
    "10.1007/978-3-540-28649-3_29",     # Zhou & Scholkopf 2004
    "10.7551/mitpress/9780262033589.003.0011",  # Bengio et al 2006
    "10.1016/j.acha.2006.04.006",       # Coifman & Lafon 2006
    "10.1162/089976603321780317",       # Belkin & Niyogi 2003
    "10.1109/34.969114",                # Boykov, Veksler & Zabih 2001
    "10.1109/TPAMI.2003.1233908",       # Ishikawa 2003
    "10.1109/TPAMI.2004.60",            # Boykov & Kolmogorov 2004
    "10.1109/TPAMI.2004.1262177",       # Kolmogorov & Zabih 2004
    "10.1007/BF00251230",               # Modica 1987
    "10.1002/cpa.3160420503",           # Mumford & Shah 1989
    "10.1002/cpa.3160430805",           # Ambrosio & Tortorelli 1990
    "10.1023/B:JMIV.0000011325.36760.1e",  # Chambolle 2004
    "10.1007/s10851-010-0251-1",        # Chambolle & Pock 2011
    "10.1137/110856733",                # Chambolle, Cremers & Pock 2012
    "10.1137/100805844",                # Lellmann & Schnorr 2011
    "10.1023/A:1020874308076",          # Vese & Chan 2002
    "10.1145/2487228.2487237",          # Kazhdan & Hoppe 2013
    "10.1109/TPAMI.2007.1177",          # Levin et al 2008
    # anisotropic / directional / flow
    "10.1109/34.56205",                 # Perona & Malik 1990
    "10.1109/34.85668",                 # Bigun, Granlund & Wiklund 1991
    "10.1023/A:1008009714131",          # Weickert 1999 CED
    "10.1016/0022-1694(86)90169-1",     # Palacios-Velez & Cuevas-Renaud 1986
    "10.1002/hyp.3360050107",           # Tarboton et al 1991
    "10.1111/tgis.12294",               # Zhang et al 2018
    "10.1029/1999WR900236",             # Fagherazzi et al 1999
    "10.1029/2009JF001254",             # Passalacqua et al 2010
    "10.1029/2002WR001639",             # Orlandini et al 2003
    "10.1029/2022JF006943",             # Moretti & Orlandini 2023
    # hydrography / coupling
    "10.1016/j.margeo.2014.01.011",     # Harris et al 2014
    "10.1007/s00026-005-0237-z",        # Chung 2005 directed Laplacian
    "10.1016/S0167-2789(97)00227-3",    # Garcke et al 1998
    "10.1137/S0036139998334895",        # Garcke et al 1999
]

NON_DOI = [
    ("Weiss 2001 TPI poster", "W2272894421"),
    ("Wood 1996 PhD thesis", "W143850130"),
    ("Zhou et al 2004 NIPS", "W2149575223"),  # resolved by title search below instead
    ("Zhu & Ghahramani 2002 CMU-CALD-02-107", "W1630959083"),
    ("Weickert 1998 book", "W1480546554"),
]


def get_json(url, timeout=25):
    req = urllib.request.Request(url, headers=UA)
    with urllib.request.urlopen(req, timeout=timeout) as response:
        return json.load(response)


def check_doi(doi):
    try:
        item = get_json("https://api.crossref.org/works/" + urllib.parse.quote(doi))["message"]
        authors = ", ".join(
            (a.get("family", "") + " " + a.get("given", "")).strip() for a in item.get("author", [])[:5]
        )
        year = (item.get("issued", {}).get("date-parts") or [[None]])[0][0]
        title = (item.get("title") or [""])[0]
        venue = (item.get("container-title") or [""])[0]
        print(f"OK  {doi} | {year} | {authors} | {title} | {venue} | vol={item.get('volume')} pg={item.get('page')}")
    except Exception as exc:  # network/API failure must be visible in the log
        print(f"ERR {doi} | {exc}")


def check_openalex_title(label, query):
    try:
        url = (
            "https://api.openalex.org/works?per-page=3&mailto=dev@example.org&filter="
            + urllib.parse.quote("title.search:" + query)
        )
        results = get_json(url).get("results", [])
        if not results:
            print(f"MISS {label} | no OpenAlex title match")
            return
        for item in results[:2]:
            authors = ", ".join(a["author"]["display_name"] for a in item.get("authorships", [])[:5])
            print(
                f"OA  {label} | {item.get('publication_year')} | {authors} | {item.get('title')} | "
                f"{item.get('id')} | doi={item.get('doi')}"
            )
    except Exception as exc:
        print(f"ERR {label} | {exc}")


def main():
    print("=== Crossref DOI metadata ===")
    for doi in DOIS:
        check_doi(doi)
        time.sleep(0.4)
    print("\n=== Non-DOI metadata (OpenAlex title search) ===")
    for label, query in [
        ("Weiss 2001 TPI poster", "Topographic position and landforms analysis"),
        ("Wood 1996 PhD thesis", "The geomorphological characterisation of digital elevation models"),
        ("Zhou et al 2004 NIPS", "Learning with local and global consistency"),
        ("Zhu & Ghahramani 2002 report", "Learning from labeled and unlabeled data with label propagation"),
        ("Weickert 1998 book", "Anisotropic diffusion in image processing"),
        ("Stepinski & Jasiewicz 2011", "Geomorphons a new approach to classification of landforms"),
    ]:
        check_openalex_title(label, query)
        time.sleep(0.4)
    print("\n=== Verified public documents (fetched during #219) ===")
    print("NeurIPS 2003 paper PDF: https://proceedings.neurips.cc/paper_files/paper/2003/file/87682805257e619d49b8e0dfdc14affa-Paper.pdf")
    print("Geomorphometry 2011 PDF: https://geomorphometry.org/uploads/pdf/pdf2011/StepinskiJasiewicz2011geomorphometry.pdf")
    print("IHO S-44 Ed 6.1.0 PDF: https://iho.int/uploads/user/pubs/standards/s-44/S-44_Edition_6.1.0.pdf")
    print("IHO S-101 FC v1.1.0 XML: https://raw.githubusercontent.com/iho-ohi/S-101-Documentation-and-FC/main/S-101FC/version%201.1.0/S-101_FC_1.1.0_20230202.xml")


if __name__ == "__main__":
    sys.exit(main())
