# 177 — Ingest as a service: S-57 upload → chart, in C++ via GDAL

> **Parked 2026-12-18: web track; its dependencies #175/#182 are in future/.**

- Stage: web
- Module: INGEST
- Complexity: medium — tools/enc_to_chart.py (247 lines, pyogrio), chart.cpp readChart/META, injectivity check
- Depends on: #175, #182
- Blocks: #180
- Wave: 5 (start when every "Depends on" ticket is merged)
- Touches: src/ingest/ (new), THIRD_PARTY.md
- Executor: agent
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)

## Goal
A user can bring a public ENC cell (S-57 .000) and get a validated chart with the one-to-one integer transfer and the `collapsed=0` refusal, without a Python toolchain.

## Why (evidence)
Ingest lives in a Python script with pyogrio/numpy; the web backend should not depend on a scientific Python stack for its only input path, and the injectivity check (#133) must run server-side on every upload.

## Scope
- Port to C++ against GDAL/OGR (MIT/X licence; record in THIRD_PARTY.md) behind `leadline ingest <.000> <.chart>`.
- Byte-identical `.chart` vs the Python converter on the 24-cell corpus.
- Upload policy text: public sources only, advisory use only.

## Definition of Done
- [ ] Corpus parity test; upload of a broken cell returns a readable error, not a 500.

## Rules
Work in branch `t/177-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — AGENTS.md §1–§6 apply unchanged.
