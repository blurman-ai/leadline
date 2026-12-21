# AXIS_RULE_237 addendum for session 237-3 executors (orchestrator, before any rD candidate)

`AXIS_RULE_237.md` and `AXIS_RULE_237_rC.md` stay in force.

## Closed verdict on rC (`axis_prototype.py`, sha `9d6d99fe...`), per class only

| class | verdict |
|---|---|
| channel (bend / branch / rotation / other dx / isobath-only) | PASS |
| no-channel basin / flat | PASS |
| closed round flat-bottom pit | PASS |
| **elongated closed depression** | **FAIL** |
| pit chain | PASS |
| shallow narrow channel (incl. drying banks) | PASS |
| data gap across a channel | PASS |

An independent critic reproduced the failing class on open probes; the orchestrator turned it into
open controls `limit_controls3/` (manifest describes each scene): closed smooth depressions of aspect
about 4, 6 and 11, an elongated flat-floored pit with floor soundings (no channel), and two positive
guards — an open channel with an over-deepened closed pocket and a channel that enters a closed
basin (channel).

## Targets for this round

5–6 of `AXIS_RULE_237_rC.md` stay. Add:
7. `limit_controls3`: every `o3_closed_*` and `o3_flat_long_snd_dx12` scene 0 axes; both positive
   guards retained (coverage >= 0.80, IoU >= 0.40).
8. No hard target of earlier rounds may regress; no-label DRGARE <= 1,681.
Stretch (unchanged): AU439145 DRGARE 2281 recall >= 0.30; pooled precision >= 0.17.
