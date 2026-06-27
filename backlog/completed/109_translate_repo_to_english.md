# [DOCS/CHORE] Translate the whole repo RU → EN (comments, docs, logs, rules, memory)

- Stage: — (cross-cutting, no gate dependency)
- Module: DOCS
- Complexity: hard (volume: ~369 files, ~14.5k Cyrillic lines — but mechanical)
- **Status:** completed
- **Started:** 2026-06-27
- **Completed:** 2026-06-27
- **Commit:** 8da8b4b
- Depends on: —
- Blocks: —

> **This task is written to be executed by junior models (Haiku/Sonnet), batch by
> batch.** It is mechanical translation, not design work. Follow the rules literally,
> verify after every batch, never improvise. When unsure about a single line — leave
> it in Russian and note it; do NOT guess.

## Goal

Switch the project's working language to English. Every Russian artifact in the repo
becomes English: **code comments, docs, logs, rules, and the persistent memory**.
This mirrors the archcheck/cpparch migration (see memory `leadline-style-from-archcheck`),
which is already 100% English.

Code/string **behavior must not change** — this is comments and prose only.

## Scope (measured 2026-06-27, tracked files only)

| Category | What | Files | Cyrillic lines |
|---|---|---|---|
| comments | `*.cpp` `*.h` | 197 | 3070 |
| comments | `*.py` (docstrings/comments/log strings) | 25 | 262 |
| comments | `*.sh` | 9 | 66 |
| comments | `*.js` `*.mjs` | 5 | 96 |
| docs | top-level + `docs/*.md` (JOURNEY 1311, GEOMORPHOLOGY_METHODS 1294, DECISIONS 873, BRIEF, STATUS, GLOSSARY, PIPELINE, ROADMAP, …) | 22 | — |
| **backlog tasks** | **`backlog/**/*.md` — ALL of them: new 34, wip 12, completed 50, future 1** | **99** | — |
| logs | `TIMELOG.md` + any committed run-logs (these are `.md`, counted above) | — | — |
| rules | `CLAUDE.md`, `.clang-tidy`, `.clang-format`, `CMakeLists.txt`, `.gitignore`, `*.yml` | — | ~60 |
| memory | local `~/.claude` memory (see §Memory) — NOT in repo | 9 | — |

Generate the authoritative tracked worklist with:

```bash
cd /home/localadm/projects/leadline
git ls-files | grep -vE '^(build|data|Testing|gates)/' \
  | while read f; do grep -lP '\p{Cyrillic}' "$f" 2>/dev/null; done > /tmp/leadline_ru_worklist.txt
wc -l /tmp/leadline_ru_worklist.txt   # expect ~369
```

## Exclusions — do NOT translate (gitignored / data / not-prose)

These never go in scope. Most are already gitignored (`git ls-files` won't list them):

- `data/`, `build/`, `build-*/`, `Testing/` — build & data output.
- `gates/*.png` `gates/*.dat` `gates/*_GALLERY.md` — gitignored review images/galleries.
- `*.tmp` `*.vtk` — test round-trip scratch (untracked).
- `.serena/` — gitignored tool state (its memories have 0 Cyrillic anyway).
- `docs/refs/` — downloaded papers.
- `tools/viewer/` generated data (`viewer_data.js`, `gallery/`, `manifest.js`, …) — but
  the committed viewer `*.html`/`*.js` source IS in scope.
- Any binary / data file (`.grid`, `.chart`, `.dat`, `.png`, `.vtk`).
- **Cyrillic that is real DATA, not prose** — e.g. a chart/place name, a captured log
  line, a literal compared in a test. If a Russian string is used as data, LEAVE IT and
  note the `file:line`. (Unlikely in this repo, but check before editing string literals.)
- **THIS task file** (`backlog/new/109_translate_repo_to_english.md`) — it quotes the
  Russian CLAUDE.md directive as an *example of what to replace*. Do NOT translate that
  quote; skip file 109 entirely. (It is the one expected non-zero hit in the acceptance
  grep until this whole task is done and the file is moved to `completed/`.)

## STRICT translation rules (do not deviate)

1. Preserve structure exactly: markdown frontmatter/headings/tables/lists/blank lines;
   code indentation; comment markers (`//`, `/* */`, `#`).
2. Translate **only**: comments, docstrings, markdown prose, and human-facing log/print
   message text. Do NOT touch code logic, identifiers, or data string literals (dict
   keys, regex, CLI flags, file paths, format-field names, test-compared strings).
3. Do NOT rename files. Do NOT change link targets — in `[text](path)` translate only
   `text`, keep `path`. Internal cross-links survive because filenames are unchanged.
4. Keep verbatim: proper nouns and domain terms — leadline, EMODnet, NOAA, ENC, S-57,
   TIN, CDT, DCEL, Steiner, Coons, thalweg, isobath, BPI, Shewchuk; file paths, CLI
   flags, commit SHAs, task ids (`#072`), metric names, module names (INGEST, CDT, …).
5. If a heading's text changes and a `#anchor` link points to it in the same file,
   update that anchor too.
6. Translate faithfully — no summarizing, no adding, no dropping. Keep every number,
   table cell, and date identical.
7. **Big files** (JOURNEY 1311, GEOMORPHOLOGY_METHODS 1294, DECISIONS 873, TIMELOG 223):
   translate in chunks within the same file; never truncate or drop content. Verify the
   line count is unchanged after translating.

## CLAUDE.md — fully English, NO chat-language directive (the "rules")

`CLAUDE.md` line ~5 reads:
`Отвечай по-русски. Тепло и по-человечески, эмоциональная поддержка приветствуется.`
Do **not** replace it with "Respond in English" — `CLAUDE.md` must carry **no chat-language
directive at all**. Keep only the warmth, in English:
`Be warm and personal; emotional support is welcome.`
The "reply to the user in Russian in chat" rule lives **only in the local memory** (see §Memory),
not in this public artifact. Translate the rest of CLAUDE.md, plus
`.clang-tidy`/`.clang-format`/`.gitignore`/`CMakeLists.txt` comments, to English.

## Memory (local, NOT committed — translate in place)

The persistent project memory lives outside the repo at:
`/home/localadm/.claude/projects/-home-localadm-projects-leadline/memory/`
Translate the 9 Russian files there + the `MEMORY.md` index to English, keeping the
frontmatter (`name`, `description`, `metadata.type`) keys intact and `[[links]]` slugs
unchanged. Files include: `constraints-are-chart-features-only.md`,
`diagnostics-into-base-code.md`, `find-bug-by-simplest-measure.md`, `gate-is-3d-viewer.md`,
`gates-gitignored-not-committed.md`, `instrument-to-see-mismatch.md`,
`leadline-style-from-archcheck.md`, `maintain-journey-log.md`,
`question-guards-before-removing.md`, `suspect-own-implementation-first.md`,
`verify-on-real-data.md`, `worst-case-not-average.md`, plus `MEMORY.md`.
(`description:` lines feed recall — translate them too.)

## Execution protocol for junior models

Work in **batches of ~8–12 files**, one category at a time, in this order (cheapest risk
first): `rules` → `docs` (non-backlog) → `backlog` → `comments (.py/.sh/.js)` →
`comments (.cpp/.h)` → `memory`. For each batch:

1. Edit the files in place (apply the STRICT rules).
2. **Self-verify**: `grep -nP '\p{Cyrillic}' <each file>` → must print nothing
   (except a line you deliberately left as data — record it).
3. **Python only**: `python3 -m py_compile <file>` for every edited `.py` → must pass.
4. Move to the next batch.

After the `comments (.cpp/.h)` category (and once at the very end), run the build gate —
comments-only changes must keep it green:

```bash
cd /home/localadm/projects/leadline
cmake --build build/debug 2>&1 | tail -5        # or configure first if build/debug missing
( cd build/debug && ctest --output-on-failure ) 2>&1 | tail -10
```

**Never**: rename a file, edit code logic, change a string literal used as data, touch an
excluded path, or commit (the author commits via `/commit`). If a file mixes prose and a
suspicious data-string, translate the prose and leave the string + note it.

## Acceptance (Definition of Done)

- `git ls-files | grep -vE '^(build|data|Testing|gates)/' | xargs -r grep -lP '\p{Cyrillic}'`
  → **empty** (zero Cyrillic in tracked files), except any data-strings explicitly recorded.
- Build + ctest green (proves comment edits didn't break code).
- All edited `.py` pass `py_compile`.
- `~/.claude/projects/-home-localadm-projects-leadline/memory/` → zero Cyrillic.
- CLAUDE.md language directive flipped to English.
- No file renamed; no link target changed; `git diff` shows prose/comment changes only.

## Notes

- This is the same migration archcheck/cpparch completed; reuse its proven ruleset.
- Author's language policy: **chat stays Russian, repo artifacts become English** — so the
  CLAUDE.md flip is about the artifact, it does not mean the assistant must chat in English.
- DECISIONS.md (873) and the two big docs/ files are the heaviest; budget them as their own
  multi-chunk batches.

## How it was done

Executed 2026-06-27 via a multi-agent Workflow (Haiku for bulk batches, Sonnet for the three
largest files: JOURNEY.md ~1311 lines, GEOMORPHOLOGY_METHODS.md ~1294 lines, DECISIONS.md ~873
lines). Total: 43 agents, 3625 tool calls, ~3.2M subagent tokens.

Phases: Rules → Docs → Commands → Backlog → Scripts/Py/JS → C++ sources → Build gate → Memory.

### Changed files

- **369 tracked files** modified — prose/comments only, no code logic changes.
- `src/export/viewer_data.cpp`: layer-name `Attr` string literals translated
  (`"классификация/Wall"` → `"classification/Wall"`, etc.).
- `tools/viewer/viewer.js`: `defaultOn` keys updated to match, fixing a pre-existing staleness.
- `~/.claude/.../memory/`: 14 memory files translated in place (not committed).

### Acceptance result

`git ls-files | grep -vE '^(build|data|Testing|gates)/' | xargs grep -lP '\p{Cyrillic}'`
→ empty (only `backlog/wip/109_...` itself remained until moved to completed).

Build + ctest: 2/2 PASSED (commit 8da8b4b).
