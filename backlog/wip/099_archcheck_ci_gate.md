# 099 — Archcheck gate in CI

- Stage: 0 foundation
- Module: GATES
- Complexity: quick_win
- Depends on: —
- Blocks: —
- Start date: 2026-06-24

## Goal
Integrate `archcheck` from `/home/localadm/projects/cpparch/docs/ci_usage.md` into
`leadline` CI so GitHub Actions checks architectural include regressions.

## What to do
- Add separate CI job for `archcheck`, not mixing with current build/test,
  static-analysis and coverage jobs.
- On `push` to `master` run full scan of project source tree.
- On `pull_request` to `master` run `archcheck --diff` against
  `origin/${{ github.base_ref }}..HEAD`.
- For PR save report to Step Summary and fail job only on gated regression.
- Do not touch current uncommitted changes unrelated to CI.

## Acceptance (DoD)
- `.github/workflows/ci.yml` contains archcheck job; PR diff resolves base via
  shallow depth=1 fetch (see "Optimization" below), without `fetch-depth: 0`.
- `archcheck` installed in CI from release `blurman-ai/cpparch` (pinned + checksum).
- Full scan does not capture checkout/build of `cpparch` itself.
- YAML syntactically valid.

## Result
- Added separate `archcheck` job in `.github/workflows/ci.yml`.
- On `push` runs full scan: `/tmp/cpparch/build/src/archcheck .`.
- On `pull_request` runs diff gate:
  `/tmp/cpparch/build/src/archcheck --diff "origin/${{ github.base_ref }}..HEAD" .`.
- PR report written to `$GITHUB_STEP_SUMMARY` and sticky comment, then job fails
  only if `archcheck` returned gated regression.
- Tested locally: YAML parses, full scan clean, diff scan against
  `origin/master..HEAD` worked correctly.

## Optimization: removed `fetch-depth: 0` (2026-06-25)

First real run showed: job `Archcheck` ~13 s, with lion's share being
`actions/checkout` with `fetch-depth: 0` (entire git history) + provisioning, NOT scan
(<1 s). On large repos full history = tens of seconds/hundreds MB wasted → poor
first impression.

Finding (discussed in cpparch #143): `archcheck --diff` needs **only base
tree snapshot**, not history — it does `git diff` (tree-vs-tree) and `git worktree add`
(checkout one tree), without `rev-list`/`merge-base`.

Done in `ci.yml`:
- `checkout` without `fetch-depth: 0` (shallow depth=1);
- new step (only on `pull_request`): `git fetch --no-tags --depth=1 origin
  "+refs/heads/$base:refs/remotes/origin/$base"` — single base snapshot;
- diff remains `origin/${{ github.base_ref }}..HEAD`;
- full scan (push) requires no history at all.

Tested locally on shallow clone of leadline itself: 2 commits in graph (no history),
`origin/_base` resolves, `archcheck --diff origin/_base..HEAD .` → `baseline_nodes:
150`, `gate: ok`, exit 0, advisory findings in place. YAML valid.

⚠️ Important: base must be fetched — else archcheck doesn't fail but compares to empty
tree (false gate). Tightening on tool side — cpparch #144.

## Source
- `/home/localadm/projects/cpparch/docs/ci_usage.md`, `docs/ci_integration.md`
- cpparch #143 (shallow base-fetch), #144 (unresolved-baseline → exit 2)
