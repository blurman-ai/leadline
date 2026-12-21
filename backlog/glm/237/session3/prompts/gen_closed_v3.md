Follow-up task (same rules as before; still do NOT open battery_v2/closed, battery_v2/final_blind,
or your own final_blind2 outputs beyond what your validator needs).

The orchestrator found that the positive scenes of the old battery v2 are closed at both ends,
against the specification. Your v3 generator checks openness. Using `make_battery_v3.py` (a new
function or flag is fine), build a CLOSED iteration set into
`/home/localadm/projects/leadline/tmp/landform-experiment/S237/battery_v3/closed_v3/`: 3 scenes per
class (24), a new fixed seed different from 23701, 23702 and 23731, parameters different from
final_blind2, the same harder corners, the same manifest format. Run the same validator on it
(24/24 must pass, including "open at least at one end", "length >= 6 x width" and the P2 sounding
rule), and append a `closed_v3` section to `S237/battery_v3/VALIDATION.md` (names and classes only).
Do not ask questions; finish with the validation summary.
