# 273 — Per-vertex flag for empty closed isobath zones (#257)

- Stage: 4
- Module: CONFIDENCE
- Complexity: small
- Filed: 2026-12-25 (from #270)
- Relates: #257, #270

`#270` reports aggregate counts (`closedRingHollows`, `closedRingNodes`, `closedRingShoals`, `closedRingShoalNodes`, `closedRingContradictions`, `closedRingNoNextLevel`) via `LimiterStats` and `LL_DIAG`. The confidence layer (`#257`) needs a per-vertex flag (e.g. `inClosedRingNoSounding`) exported from `capClosedRingHollows` alongside the mesh so faces touching any #270-ramped vertex are marked as low-confidence/uncertain.

**Done when** `#257` reads the per-vertex flag and shades empty closed-ring zones as uncertain.
