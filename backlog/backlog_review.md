# Backlog review — 2026-12-08

Reader: the author approving the ticket-#168 backlog moves. Counts before triage: **49 new · 16 wip · 108 completed · 2 future**.

This snapshot supersedes the 2026-07-18 review. That review's active front is no longer active: the December program is the surface registry / confidence / Stage-5 restart sequence (#161–#174) plus the web track (#175–#180). No moves have been performed yet because #168 is explicitly author-gated.

## WIP triage — decisions requested

Approve the table as a whole or edit individual rows. If approved as written, `wip/` becomes empty. That is intentional: none of these sixteen tickets is being actively executed now, and an empty `wip/` is a truthful state under the new WIP≤3 rule.

| Ticket | Proposed move | Verdict / re-entry note |
|---|---|---|
| `083_thalweg_contour_skeleton_sounding_anchored` | **completed/** — close with verdict | Delivered the medial-axis/contour-skeleton thalweg scaffold. The sounding/depth part was explicitly re-scoped into #118, and the sounding-puncture blocker was fixed by #120. Later channel and tension-surface work superseded the rest. |
| `092_contour_correspondence_and_slope_lines` | **future/** — park | Already carries a 2026-07-18 PARKED/split verdict. Committed correspondence/slope-line pieces remain useful inputs to #156; the bandwidth/gradient-source revival is conditional on a measured need, not current work. |
| `096_reset_quality_budgets_for_cartographic_sparse_input` | **completed/** — close as superseded | Its sparse-input budget premise belongs to the July estimator line. The current binding quality gate is the #154 two-axis corpus gate, with split/CIs owned by #167. Keeping the old retune open would create a competing metric. |
| `103_agent_section_probe` | **completed/** — close | The file already records “Closed 2026-07-02”; the probe and upscale-audit instrumentation were delivered. It simply never left `wip/`. |
| `107_coastline_land_at_zero_datum` | **future/** — park | Step 1 (coastline at the zero datum) is done; the remaining quay/wall height semantics depend on the future correct wall representation already represented by #054. Revive together with that wall-model work. |
| `108_morse_smale_channels` | **completed/** — close as delivered/superseded | The separatrix network was built and wired. Its direct-veto integration was superseded by the #143 sum-rule fusion architecture, where the same network remains a weighted witness. Production L2 rewiring is new work, not continued progress on this ticket. |
| `111_investigate_agent_task_softening` | **completed/** — close with verdict | The investigation reached its structural conclusion on 2026-06-28 and produced the machine-checkable backlog conventions. The optional essay/writeup is not a reason to keep the investigation active. |
| `113_flooding_persistence_classifier` | **completed/** — close with measured-negative verdict | The merge-tree/persistence substrate was built and areal features improved, but linear channel features proved to be the wrong primitive for this classifier. Later #108/#142/#143 work superseded it. |
| `117_steiner_by_geomorph_wrinkle_gate` | **completed/** — close as superseded | The time-boxed research session completed on 2026-07-06 and fed the subsequent insertion investigations. Its open production decision was overtaken by the strip-densify arc (#145–#150) and then by the canonical insertion scheduler (#153). |
| `120_thalweg_from_pocket_boundary` | **completed/** — close with verdict | Implemented and measured the same day it was filed; the scaffold thalweg improved coverage and the structural conclusion was recorded. Open channel cases live in #118/#119, and the scaffold CDT walk defect is separately queued as #141. |
| `122_point_insertion_microscope` | **completed/** — close with verdict | The microscope was delivered and validated (L1 accepted, L2 rejected). The never-built `--spot`/`--group` conveniences are residual tooling ideas, not active work. |
| `123_geo_worse_than_p1_on_slopes` | **completed/** — close with verdict | The investigation answered its core question, re-baselined on the #133 grid, and closed the transfer arc on 2026-07-18. Its own file states that nothing blocking remains. |
| `126_methods_registry_inventory_purge_lint_hook` | **new/** — requeue with re-measured estimate | Not done: even the inventory artifact named in the checklist is absent, and the registry/lint hook remain unbuilt. Still useful process work, but not active. Re-estimate: **medium — inventory + METHODS.yaml + registry/lint hook across docs and src**; needs a fresh owner/session. |
| `132_scoreboard_parameter_sweep` | **completed/** — close with measured-negative verdict | The sweep tool and its tests were delivered; the real `hScale` sweep showed no pure win (the best mean-improving values worsened pit), and the estimator-knob lane was later superseded by the #154 two-axis corpus gate. |
| `139_bridge_triangles_channel_entrance_densify` | **new/** — requeue with re-measured estimate | L0/L1 were measured and the blocker it names (#140) is now answered; #143 also validated the fusion direction. What remains is chart-only dredged-channel footprint/width recognition and re-measurement against the oracle rows. Re-estimate: **hard — recognition + width recovery + oracle-gap measurement**; not active without a fresh owner/session. |
| `140_channel_axis_face_set_gate` | **completed/** — close with verdict | The gate was built and the author accepted the tool; the Fable промер was a measured negative. The successor recognizer work (#142) is already completed. |

## Stage 5/6 re-estimates

The headers of `new/034`–`new/039` have been re-estimated in place against the #161 surface-method registry/frozen `Canonical` default and the December execution vehicles:

- #034, #035 and #037 are input specifications for **#173** rather than parallel implementations.
- #036 remains an optional AIS overlay after #173.
- #038 and #039 are input specifications for **#174**.

## Original approval procedure

This section records what approval meant when the table was written: perform the directory moves, append the
corresponding verdict/re-entry note to each moved ticket, and then check `ls backlog/wip | wc -l` (target 0
under this proposal; requirement is ≤3). The actual application is recorded below.

## Application record — 2026-12-09

The author delegated the move decision to the executing agent in DECISIONS 2026-12-09. The table above was
applied as written: twelve tickets moved to `completed/` with their verdicts, #092/#107 parked in `future/`,
and #126/#139 requeued in `new/`. None of those sixteen tickets remains in `backlog/wip/`; the only WIP
entries are the later corrective human-gated tickets named below, so the final count of 2 satisfies WIP ≤ 3.

#163 moved to `completed/` after its 1.50× build-speed result was accepted as the revised terminal engineering
target; the original 3× miss remains recorded in the ticket. The corrective tickets with merged evidence and an
immediately actionable author gate, #191 and #194, moved to `wip/` without closing them or changing their gates.
#170/#172 remain requeued in `new/`: their prior evidence is downstream of #191/#194 and the post-wall corpus
refresh, so they are not the current execution front. Final WIP count is 2.
