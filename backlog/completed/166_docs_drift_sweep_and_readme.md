# 166 — Docs drift sweep, README for the public repo, and a staleness check

- Stage: 0
- Module: DOCS
- Complexity: quick_win — CLAUDE.md, STATUS.md, docs/ROADMAP.md, backlog/EXECUTION_QUEUE.md, backlog/new/156_*.md
- Depends on: —
- Blocks: #172
- Wave: 1 (start when every "Depends on" ticket is merged)
- Touches: CLAUDE.md, STATUS.md, docs/ROADMAP.md, README.md (new), backlog/new/156_* → completed/, scripts/doc_staleness.sh (new)
- Executor: agent
- Start date: 2026-12-08
- Completed: 2026-12-08
- Filed: 2026-12-08 (audit of the week 2026-11-30 … 2026-12-07)

## Goal
The documents an agent reads first agree with the code as of today, and a check flags when they drift.

## Why (evidence)
Found on 2026-12-08: CLAUDE.md still says *Current state: greenfield. Only BRIEF.md exists*; STATUS (2026-12-04) does not mention #158–#160/tension_surface and says the GitHub repo is private while it is public; ROADMAP is dated 2026-12-03; EXECUTION_QUEUE names #156 as active P0 although `f7a228c` merged it as an honest negative and its file sits in `new/`; there is no README.md at the root of a public portfolio repo.

## Scope
- Fix the items above; move #156 to `completed/` with its verdict; add to CLAUDE.md §5 the rule from #161 (*the product default changes only with a hold-out gate report + DECISIONS entry*) and the WIP ≤ 3 rule.
- Add README.md: what it is (advisory framing first), one figure, build/run in 5 commands, links to BRIEF/STATUS/gallery.
- `scripts/doc_staleness.sh` in CI (warning): STATUS/ROADMAP older than the newest `src/` commit by >7 days.

## Definition of Done
- [x] Agent session started cold reads CLAUDE.md → STATUS and gets the current default and the active ticket right.
- [x] README renders on GitHub with a figure.

## Rules
Work in branch `t/166-*` (own worktree). Stay inside **Touches**; if you must edit another file, say so in the PR. Rebase on `master` before the PR; ctest + lint green. Close per backlog/README.md (move to completed/ with How it works / Diagnostics).
Clean-room, TIN-only, exact predicates, advisory framing — CLAUDE.md §1–§6 apply unchanged.

---

## Result

The cold-start documents now agree on the December state: Stage 4 is open, the `densify` default is the
frozen `canonical` surface, `tension` is only a measured candidate pending #167/#170, and execution is the
#161–#187 dependency wave rather than a single old P0 queue. #156 is closed in `completed/` with its
honest-negative verdict and the measured reason the follow-up is support-gated/component-aware
construction. The repository has a public README whose first framing is advisory/non-navigation, with a
tracked figure and a five-command build/run path. `scripts/doc_staleness.sh` warns when `STATUS.md` or
`docs/ROADMAP.md` lag the newest `src/` commit by more than seven days, and CI runs it in the existing
format-check job.

## How it works

- `CLAUDE.md` is the agent entrypoint: it names the current stage, frozen default, wave execution rule,
  default-promotion rule from #161, and WIP ≤ 3 discipline.
- `STATUS.md` is the measured state snapshot: it records #158–#160/tension, #156's negative verdict,
  the #161 surface registry, current test count, public repository visibility, blockers, and next path.
- `docs/ROADMAP.md` is scope/current focus: it now distinguishes the frozen product default from the
  unpromoted tension candidate and points execution to the wave plan.
- `backlog/EXECUTION_QUEUE.md` is explicitly historical for older one-by-one tickets; it no longer hands
  out #156 or claims naive P1 is still the current default.
- `README.md` uses only tracked relative links, including the tracked validation figure
  `backlog/glm/channel_study/crops/q1_improve_trench_80_rc0_0_4703.png`.
- `scripts/doc_staleness.sh` compares commit timestamps (`git log -1 --format=%ct`) for `src/`,
  `STATUS.md`, and `docs/ROADMAP.md`. It prints a GitHub `::warning` in CI and exits 0; `--strict` is
  available for local enforcement. The format-check job uses `fetch-depth: 0` so those path-specific
  commits exist in the CI clone.

## What controls it

- Staleness threshold: seven days, in `scripts/doc_staleness.sh`.
- README quickstart surface: `--surface canonical`, matching the frozen default rather than a lab method.
- The default-promotion and WIP rules are policy text in `CLAUDE.md`; enforcement remains process-level,
  not code-level.

## What it connects to

- #161 supplies the frozen-default rule repeated in `CLAUDE.md`.
- #164's integration dependency is satisfied: README links to `gates/MANIFEST.md` as the gallery trail.
- #167/#170 consume the corrected current-state story for the tension promotion decision.
- #168 owns actual WIP triage; this ticket only records the WIP ≤ 3 rule.
- #172 can rely on README/STATUS/ROADMAP no longer contradicting the Stage-4 state.

## Diagnostics

Validation performed on this branch:

```sh
cmake -B build/debug -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/debug -- -j4
# configured and built 303/303 targets successfully

( cd build/debug && ctest --output-on-failure )
# 2/2 passed: leadline_tests (85.49 s), gallery_profile_parity; 0 failed

./build/debug/leadline --version
# leadline 0.0.0 (scaffold)

./build/debug/leadline densify tests/fixtures/real/enc_us5ny1cm_sub.chart build/debug/example.iso 1.0 50 --surface canonical
# rc=0; 14 levels / 62 segments, nodes 127->211, dangling_interior_ends=0, isobath_on_land=0

scripts/lint.sh README.md STATUS.md docs/ROADMAP.md backlog/EXECUTION_QUEUE.md scripts/doc_staleness.sh .github/workflows/ci.yml
# rc=0; no C++ files in this docs-only changeset, so format/cppcheck/lizard had no input

bash -n scripts/doc_staleness.sh
shellcheck scripts/doc_staleness.sh
python3 -c 'import yaml; yaml.safe_load(open(".github/workflows/ci.yml"))'
# all green

scripts/doc_staleness.sh
# both STATUS.md and docs/ROADMAP.md reported within 7 days of newest src/ commit
```

The staleness script was also exercised in a temporary git repository with controlled commit dates: both
documents 19 days behind `src/` produced warnings, exit 0 in warning mode, and exit 1 with `--strict`.
README validation checked that every relative link target exists and that the figure file is tracked by
git. Cold-read evidence: `CLAUDE.md` and `STATUS.md` both state default `canonical`, `tension` unpromoted,
and wave-based execution; `EXECUTION_QUEUE` now says "Completed P0 #156" rather than "Active P0".

Skeptic notes:

- The README figure is a real tracked research-validation crop, but it is not a polished product render;
  its caption says explicitly that it is experimental and not the product default.
- The GitHub page itself was not manually opened in a browser during validation. The rendering evidence
  is structural: valid Markdown, relative links resolve in the repository, and the referenced image is
  tracked. This is strong but not a substitute for a visual GitHub inspection after integration.
- The staleness check is intentionally warning-only in CI. It can be bypassed by ignoring warnings; that
  is the ticket's requested behavior, not an enforcement gate.

## Deviations from Touches

`.github/workflows/ci.yml` is outside the declared Touches but minimally necessary for the explicit scope
item "`scripts/doc_staleness.sh` in CI". The change is limited to `fetch-depth: 0` in the existing
format-check checkout plus one step invoking the script; no CI job behavior otherwise changed.
