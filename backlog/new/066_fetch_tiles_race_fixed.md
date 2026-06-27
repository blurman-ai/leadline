# 066 — FIXED: race condition in fetch_tiles.py index naming produced duplicate tiles

- Type: bug (lightweight) — **already fixed and committed**
- Status: night audit (2026-06-22, JOURNEY 31)
- File: `tools/fetch_tiles.py`

## Symptom

First download run produced 100 files, but only **66 unique** by content (md5): one location
was written to 4 different indices (`tile_000/003/069/081` identical, la=34.00 lo=-12.00).

## Root cause

Tile names were sequential (`tile_{idx:03d}`), index = counter. When running MULTIPLE instances
(needed due to urlretrieve hangs) each started with the same seed and took a free idx →
one location was written to different indices. Made worse by shared temp file `/tmp/_tile.tif` (corruption during race).

## Fix (applied)

1. Tile name by LOCATION: `tile_p36.60_m004.00.grid` — one location → one name → duplicate impossible even with
   many instances (skip-existing self-deduplicates).
2. Unique temp file per-process: `/tmp/_tile_{pid}.tif`.
3. `socket.setdefaulttimeout(45)` — urlretrieve otherwise hangs forever on slow tile.

Rerun produced **100 unique** (uniq_md5=100). Lesson: name downloaders by content/location, not
by counter; shared temp — source of races.
