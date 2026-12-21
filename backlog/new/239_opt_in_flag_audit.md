# 239 — Opt-in flag audit: promote, delete or justify every experimental flag

- Stage: hygiene (product surface)
- Module: `src/params/param_schema.cpp`, `src/cli/densify.cpp`, `src/cli/commands.cpp`, surface and
  scheduler code behind the flags
- Depends on: `DECISIONS.md` default rule (#161), BRIEF §1.1 controls
- Filed: 2026-12-21 by the author's request
- Complexity: medium (inventory) + one ticket per removal batch

## Why

The CLI has 81 distinct flags; `param_schema.cpp` alone holds 69 parameters.
- About 30 are scheduler experiments: `--sched-local-relax-*`, `--sched-placement-*`,
  `--sched-profile-*`, `--sched-slope-*` and others.
- About 30 are tension variants: `--tension-thalweg`, `--tension-bank`, `--tension-amle`,
  `--tension-corridor-cap`, `--tension-empty-pocket-flat` and others.
- Some are `c1` variants and `--curved-source-isobaths`.

Most of these exist because a research ticket ended with "opt-in, no default change". None of
these flags changes the product, yet together they keep code paths, tests and parameter space
alive. A new idea is compared against a pile of switched-off alternatives, and nobody knows which
of them still work.

## Change needed

1. **Inventory.** List every flag with:
   - its default;
   - the ticket and `DECISIONS.md` entry that introduced it;
   - the last measurement and its verdict;
   - whether any test or gate exercises it;
   - whether the code path still builds and runs.
2. **Verdict per flag**, one of:
   - **default-on:** promote through the #161 rule (blind hold-out report, DECISIONS entry);
   - **delete:** remove the flag and its code; record the measurement that killed it;
   - **keep as a product parameter:** a real user-facing knob, such as interval or max depth,
     with a one-line reason.

   "Keep as experiment" is not a verdict.
3. **Rule going forward**, added to `AGENTS.md` / `backlog/README.md`: a research ticket ends with
   a default change or deletion. An experimental opt-in may exist only while its ticket is in
   `wip/`, and needs an owner ticket and an end date.

Removal batches go to separate commits with `scripts/check.sh` green and an unchanged default
output: the hold-out report is byte- or metric-identical for deletions of default-off paths.
