#!/usr/bin/env python3
"""#309: NOAA CO-OPS tide predictions as a curve for `leadline route --tide` (docs/ROUTE.md). Download only.

Needs a harmonic station: subordinate stations give high and low waters alone, and those are too sparse.

Usage: python3 tools/fetch_tide.py <station id> <first day YYYYMMDD> <last day YYYYMMDD, at most 31 days> <out.tide>
"""
import json
import sys
import urllib.request

API = "https://api.tidesandcurrents.noaa.gov"
DATUM = "MLLW"  # "Nautical Chart Datum for all U.S. coastal waters", CO-OPS API documentation


def get(url):
    with urllib.request.urlopen(url, timeout=60) as reply:
        return json.load(reply)


def main():
    if len(sys.argv) != 5:
        sys.exit(__doc__)
    station, first, last, out = sys.argv[1:]
    name = get(f"{API}/mdapi/prod/webapi/stations/{station}.json")["stations"][0]["name"]
    url = (f"{API}/api/prod/datagetter?product=predictions&station={station}&begin_date={first}&end_date={last}"
           f"&datum={DATUM}&time_zone=gmt&units=metric&interval=6&format=json")
    reply = get(url)
    if "predictions" not in reply:
        sys.exit(f"no predictions: {reply}")
    with open(out, "w", encoding="utf-8") as handle:
        handle.write(f"KIND prediction\nSTATION {station} {name}\nSOURCE NOAA CO-OPS {url}\nDATUM {DATUM}\n")
        for row in reply["predictions"]:
            handle.write(f"{row['t'].replace(' ', 'T')}Z {row['v']}\n")
    print(f"{out}: {station} {name}, {len(reply['predictions'])} heights above {DATUM}")


if __name__ == "__main__":
    main()
