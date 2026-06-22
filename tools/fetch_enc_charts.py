#!/usr/bin/env python3
"""Качает публичные NOAA ENC (S-57 .zip→.000) масштабных бэндов 3/4/5/6 (coastal/approach/harbour/berthing)
— реальные векторные карты гидрографа для прогона продукта. Резюмируемо (пропускает готовые). Только
загрузка/распаковка. Usage: python3 tools/fetch_enc_charts.py <target_count>"""
import os
import re
import socket
import sys
import time
import urllib.request
import zipfile

socket.setdefaulttimeout(60)
OUT = "data/enc"
INDEX = "https://www.charts.noaa.gov/ENCs/ENCsIndv.shtml"


def cell_list():
    html = urllib.request.urlopen(INDEX).read().decode("latin1")
    # бэнды 3-6 (US3*/US4*/US5*/US6*) — детальные карты с реальной батиметрией
    return sorted(set(re.findall(r"(US[3456][A-Z0-9]+)\.zip", html)))


def main():
    target = int(sys.argv[1]) if len(sys.argv) > 1 else 100
    os.makedirs(OUT, exist_ok=True)
    cells = cell_list()
    print(f"кандидатов band 3-6: {len(cells)}", flush=True)
    got = 0
    for cell in cells:
        if got >= target:
            break
        dst = f"{OUT}/ENC_ROOT/{cell}/{cell}.000"
        if os.path.exists(dst):
            got += 1
            continue
        zp = f"{OUT}/_{cell}.zip"
        try:
            urllib.request.urlretrieve(f"https://www.charts.noaa.gov/ENCs/{cell}.zip", zp)
            zipfile.ZipFile(zp).extractall(OUT)
            os.remove(zp)
            if os.path.exists(dst):
                got += 1
                print(f"WROTE {cell}  band={cell[2]}  ({got}/{target})", flush=True)
        except Exception as e:
            print(f"FAIL {cell}: {e}", flush=True)
        time.sleep(0.2)
    print(f"done: {got} charts (+ US5CA13M уже был)", flush=True)


if __name__ == "__main__":
    main()
