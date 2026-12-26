# 284 — Should Go ask for the confidence layer?

- Stage: 5
- Module: ROUTING
- Filed: 2026-12-26 (from #257)
- Relates: #173 (cut at 0.55), #257 (evidence classes)

## Question

The advisory router reads `DistanceConfidence`, the field of #171 and #208, with the cut of #173. That field is 1 on every charted line, coast included, and calls some empty bays certain. The layer of #257 calls the same places assumed.
Should a face on assumed ground be Go?

## Known

- With "Go only on measured ground" 98.6 % of the Go faces of 85 charts became Caution, and no face went the other way (`backlog/claude/257/LEDGER.md`, first version of the layer). Too strict to be of use.
- Not measured: "Go not on assumed ground", that is bounded ground may be Go.

## Done when

- The share of Go faces that would change is known on the whole corpus for "not on assumed ground", with maps of the largest changes.
- Hidden soundings say how often Go is wrong (the water is shallower than draught and margin) under the old and the new rule.
- The author has decided. No face goes from Caution to Go without that.
