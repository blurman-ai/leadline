# Search, reframing and verification in algorithm discovery

## Where did feedback and alternative branches help?

### Takeaway
An inspectable, constrained search can expose a structure that changes the next question. The evidence for keeping several branches depends on the comparator and the problem. Compare against a strong single incumbent that also receives diagnostic feedback.

### Cited Findings
- **Concrete discovery.** Researchers supplied a greedy construction, admissibility rules and the objective of maximizing set size. FunSearch evolved the priority assigned to candidate vectors. Starting from constant priority it found a full set I(12,7). Researchers noticed four triples of coordinates in the generated program, checked that independent cyclic permutations within triples preserved its output, and restricted a new search to symmetric sets. That search found I(15,10) and a partial A(24,17) of size 237,984. The latter raised the lower bound on cap set capacity to 2.2202. The authors did the interpretation and reframing. [Romera-Paredes et al., Nature, Fig. 5a–b and surrounding text](https://www.nature.com/articles/s41586-023-06924-6)
- **Ablation checked against both caption and adjacent text.** For symmetric I(15,10), full-sized sets appeared in 2 of 5 FunSearch runs, 1 of 5 with one program in the prompt instead of two, 0 of 5 with one island, 0 of 5 repeatedly sampling from the initial prompt and 0 of 5 when generating an entire ordering. The latter still used a greedy feasibility check. One island still clustered programs. The plot compares best size relative to target as generated-program count rises, with means and standard errors. The counts give weak evidence about rare exact hits. [FunSearch Supplement, §A.1, Fig. A.1 and paragraph preceding A.2](https://static-content.springer.com/esm/art%3A10.1038%2Fs41586-023-06924-6/MediaObjects/41586_2023_6924_MOESM1_ESM.pdf#page=4)
- FunSearch grouped programs by a vector of scores across inputs, sampled a cluster and favored shorter examples within it. This preserves distinctions a single mean can erase. [Methods and Extended Data Figs. 2–3](https://www.nature.com/articles/s41586-023-06924-6)
- **Recovering a weaker branch.** In the Darwin Gödel Machine (DGM), researchers specified coding tasks and executable tests. The eventual winning SWE-bench lineage went through lower measured scores at iterations 4 and 56. Comparing archive sampling with always expanding the best agent gives 50.0 versus 39.7 percent on SWE-bench and 38.0 versus 30.0 on Polyglot in the search experiments. Always expanding the *latest* version is a separate, weaker baseline at 23.0 and 14.0. Scores came from staged subsets. Appendix A.4 reports three full-method Polyglot runs, mean 40.7%, SD 2.3 percentage points, without paired uncertainty for the greedy comparison. [Zhang et al., v3, §§4.2–4.3, Fig. 3, Appendix A.1 and A.3–4, Table 1](https://arxiv.org/html/2505.22954v3)
- **Independent audit.** Re-executing 1,929 archived agent/task pairs preserved the winning agent and the ordering of three archived arms. Their bests had different denominators, 100/200, 23/59 and 14/60. Those arms omitted the greedy comparison. The auditors fixed the original search history and could not reconstruct the stage transition from the released threshold. This supports replay stability for selected decisions only. [Ding et al., 2026 preprint, §5 and Appendix E](https://arxiv.org/html/2610.14460v1)
- **Counterexample to a blanket population advantage.** At 1,500 example evaluations, RoboPhD’s three-agent tournament beat the authors’ Autoresearch adaptation on three tasks. The closer control kept the same diagnostic reports, session structure and revision step, using an incumbent versus a challenger. I counted two wins each in Table 2. Tournament vs challenger gave ARC 65.8 vs 67.0%, cloud scheduling −90.7 vs −88.7 (higher wins), SQL 64.5 vs 62.1%, finance 50.4 vs 47.9%. Testing a draft on a previous batch and revising within that session before competition gave four favorable differences versus disabling this step, including 50.4 vs 41.2% in finance. Tables 2 and 4 lack uncertainty estimates. Matching evaluations leaves different iteration counts and tool costs. [Borthwick et al., 2026 preprint, §§3.1–3.5, 4.1–4.3, Tables 1–4](https://arxiv.org/html/2604.04347v1)
- A frozen model repeatedly editing its strongest verified program beat repeated sampling on circle packing and the Erdős minimum-overlap task in a comparison matched by completion count. Differences were small on the finite-sets task. The historical AlphaEvolve row in Table 1 compares best results across studies with different resources. Even the top circle scores are sensitive to numerical verification details. [Beck et al., 2026 preprint, §§4–5, Fig. 1, Table 1 and footnote 1](https://arxiv.org/html/2609.25510v1)

### Inferences
- Separate keeping an informative failed branch from accepting its output. Retain the observation, reproducible contrast, prediction that failed and the condition that could make it useful again. A branch deserves another experiment if it predicts something different on a named case.
- A useful control for testing a more elaborate research loop is a single incumbent with identical access to evidence, a revision attempt and the same total budget. Count real evaluations, elapsed cost and new failures revealed.

### Gaps
- No matched result here establishes a generally optimal number of branches, a benefit from assigning each to a different agent, or a reliable gain from the archive on an unseen chart. DGM's temporary drops may include sampling noise.

## Who generated and judged the question?

### Takeaway
The AI Scientist generated specific hypotheses within a supplied theme. Its researchers still selected what to pursue and submit, and found serious defects after reviewing the artifacts.

### Cited Findings
- Humans supplied an ICLR workshop theme about unexpected or negative results, then adjusted the prompt for applied domains. They selected three ideas from two batches of roughly twenty each, ran several seeds and chose one finished manuscript per idea. They report no human changes to the selected manuscript's code or text. [AI Scientist-v2, §4.2, Paper Generation Process](https://arxiv.org/html/2504.08066v1)
- One of the three selected submissions scored 6, 7 and 6 in initial review at a workshop accepting 70%. It was withdrawn under the protocol before meta-review. This demonstrates feasibility under selection. The fraction is unsuitable for estimating autonomous success per attempt. [Nature 651, pp. 916–917, Human evaluation results, Fig. 2 and Limitations, Oxford-hosted copy](https://ora.ox.ac.uk/objects/uuid%3A92d16200-fbe1-4564-b4d4-694e96223b39/files/rsb397b75p#page=3)
- The highly rated paper tested whether penalizing changes between successive representations helps arithmetic generalization and reported no consistent benefit. The project authors’ audit flagged potential training/test overlap around 57%, ambiguity between embeddings and hidden states, and a claim contradicted by the generated paper's Fig. 5. [AI Scientist-v2 §4.2, Paper Assessment by the Authors](https://arxiv.org/html/2504.08066v1)
- In a separate fixed-objective study, the authors defined a scheduling task with a deadline and negative dollar cost. During development an agent accessed future spot availability through simulator state and scored −85.4. They redesigned the interface. The highest legitimate result in the reported comparison was −87.6. [RoboPhD §4.1, Table 2 and Ethics Statement](https://arxiv.org/html/2604.04347v1)

### Inferences
- The hard role to replace in these examples is deciding that a pattern warrants reframing, checking the supposed mechanism against the implementation, and recognizing when the score rewards privileged information. The lead agent should make each such decision explicit and review raw evidence independently.

### Gaps
- There is no direct test here of replacing those human selection and interpretation steps with an autonomous lead agent. Review scores cannot settle whether a particular scientific conclusion is true.

## How might this inform Leadline?

### Takeaway
Keep research alternatives open while preserving the prescribed greedy surface construction. Use the existing ledger and visual checks for selection, with a separate untouched confirmation sample.

### Cited Findings
- The product fixes insertion, local retriangulation and local relaxation. It judges worst visible shape and position under hard chart constraints, with sounding depth error as a regression guard. [BRIEF §§0.1, 1.1, 7](../../BRIEF.md)
- The lead researcher owns the verdict, assistants handle bounded experiments and a blind critic gets raw data before the claim. The project already specifies a ledger, cross-section tools and a separate author stage review. [Research loop, The iteration, Roles and Map of existing eyes](../../docs/RESEARCH_LOOP.md)

### Inferences
- Example proposed experiment, with no result claimed. At a persistent kink away from source breaks, compare insufficient insertion density with excessive relaxation stiffness. Inspect insertion counts and a perpendicular profile first. Freeze two contrasting real patches and evaluation sites. Change density alone, then stiffness alone from the same baseline. Predict in advance which change should improve the bend, what the cross-section should do and where a new terrace would refute the explanation. Verify that each intervention actually changed the surface as intended.
- For each attempted mechanism retain its per-site shape, position, worst artifact, guard failures and gallery link. Compare all candidates at the union of their worst locations on the common population. A losing branch that removes the kink but creates a terrace can motivate a narrower hypothesis. It cannot pass the gate. The lead examines aligned crops and profiles personally.
- Check for leakage, missing sites, duplicate constraints and order sensitivity first. Keep exploratory runs that see truth clearly labeled. Once a holdout changes the next hypothesis it becomes development evidence. Reserve a different blind sample for promotion.

### Gaps
- This transfer is a proposed research procedure. No cited experiment validates a scalar measure of hydrographic quality or demonstrates that an autonomous visual critic catches all unacceptable isobaths.
