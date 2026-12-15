# Anchoring, independent criticism and scientific judgment

## Which interventions change what an agent tests?

### Takeaway
The most informative intervention changes the next observation the agent seeks. A command to be more negative can shift the threshold for acceptance while making discrimination worse. The direction depends on model and task.

### Cited Findings
- Jhaveri et al., NeurIPS 2026, §§3–4, Table 2, tested 80 held-out episodes of a hidden integer-triple rule game per condition. An agent states a guess, proposes examples, and receives binary environment feedback. Success means an LLM judge recognized the correct rule at least once within 45 turns. With thinking enabled, Qwen3-32B rose from 41% to 61% when prompted to invert one property of the previous test, and to 60% when asked to guess both the rule and its complement. The same model without thinking scored 33%, 36%, and **10%** respectively. The complement intervention can hurt. The two reasoning variants also used more tokens per turn. These are controlled task results, not a fixed-compute comparison. [Failing to Falsify, pp. 3–6](https://arxiv.org/pdf/2604.02485v2#page=5)
- A check against treating incompatible tests as the objective. Qwen3-32B's thinking baseline had a *lower* ratio of incompatible to compatible tests than the standard baseline (0.14 vs 0.50), yet discovered more rules (41% vs 33%). The positive correlations in Fig. 2 pool model/condition averages within each group. They do not establish individual-level causation. Avoid generalizing the abstract's 42% → 56% to all models. [Jhaveri et al., Fig. 2 and Table 2](https://arxiv.org/pdf/2604.02485v2#page=6)
- Ho et al., October 2026 preprint, Table 2. Twelve models assessed 1,099 extracted ML proposals, 458 low and 641 high by reviewer-derived ICLR soundness proxies. Asking for a low rating unless the proposal was clearly strong cut mean false approvals from 74.0% to 19.9%. High-class recall fell from 91.8% to 36.2%, mean macro-F1 from 54.9 to 51.1. GPT-5.4 rejected every proposal under the strict prompt. Claude Opus 4.6 improved macro-F1 from 60.2 to 69.1. The labels come from reviews of full papers, not subsequent independent replication. [SoundnessBench, Fig. 2 and Table 2](https://arxiv.org/pdf/2605.30329v3#page=6)

### Inferences
- Ask for the cheapest observation on which the competing explanations differ. A test consistent with the leading explanation can still eliminate a rival. Neither a quota for negative tests nor a mandatory objection measures progress.
- Record whether the investigator has ever guessed an explanation, whether it survived a test, and whether it predicted a fresh case as different claims.

### Gaps
- Neither study tests a long-running cartographic research loop. A high score in a synthetic rule game does not establish durable belief revision or the right stopping rule.

## Do suggestions, independent checks, reflection, or debate improve decisions?

### Takeaway
Separating the initial answer from the verification context has direct but limited experimental support. Evidence from tools can help. Neither repeated reflection nor another agent's conclusion establishes correctness.

### Cited Findings
- Sharma et al., ICLR 2024, §3.3, Fig. 3. On free-form TriviaQA and TruthfulQA, adding a tentatively phrased wrong user suggestion reduced accuracy across all tested assistants, by up to 27% as reported for LLaMA 2. GPT-4 was most robust. Answers were graded by another model. This manipulates opinions, not genuine new evidence from a user. [Towards Understanding Sycophancy in Language Models](https://arxiv.org/pdf/2310.13548#page=4)
- Dhuliawala et al., Findings of ACL 2024, §3.3 and Tables 1–2. Llama 65B planned checks using its draft. Wikidata list precision was 0.29 with joint planning and answering, 0.36 with the draft withheld from a separate answering prompt, 0.32 answering each check separately. The harder Wiki-Category list scored 0.15, 0.21, 0.22. On MultiSpanQA, joint → factored F1 was 0.46 → 0.48. Context separation is feasible with the same model and splitting every question offers no universal extra gain. Number of calls also changes. [Chain-of-Verification](https://aclanthology.org/2024.findings-acl.212.pdf#page=6)
- Gou et al., ICLR 2024, §4.2, Table 2. Mathematical program synthesis with up to four revisions using Python outputs and interpreter errors. GPT-3.5-Turbo on GSM8K scored 72.5% initially, 77.0% after tool-free critique and 78.2% with tools. Only 1.2 percentage points separated the two critiques. On SVAMP, text-davinci-003 dropped from 84.0% to 80.7% with **either** form of critique. Execution feedback did not supply the target answer. The paper's starred rows use an oracle and should be excluded from ordinary comparisons. [CRITIC](https://arxiv.org/pdf/2305.11738#page=7)
- Choi et al., NeurIPS 2025, Table 1. Five same-model agents on seven benchmark datasets. Qwen2.5-7B-Instruct averaged 72.05% alone, 76.91% by voting on initial answers, and 73.77%, 71.12%, 70.50% after 2, 3, 5 rounds of decentralized debate. Yet two rounds beat voting on CommonsenseQA (85.67% vs 83.00%). Results compare these interaction designs on discrete answers. A centralized debate aggregator rewriting peer responses is a different role from a lead scientist collecting evidence. [Debate or Vote](https://proceedings.neurips.cc/paper_files/paper/2025/file/934252acd87f254d5d4672fbde283bd2-Paper-Conference.pdf#page=4)
- Shu, August 2026 preprint, §§3–4, Tables 2–3. Seven vision-language judges chose between text answers about images. On VL-RewardBench, showing a genuinely wrong peer statement overturned 23.6% of 502 initially correct judgments exposed to such a statement. This is a selected subset. Across both datasets the net impact of genuine peer statements was +1.05 percentage points (95% CI −0.66 to +2.78). Relabelling identical text as peer vs self changed the breakage rate by −0.17 points (CI −0.68 to +0.35). A blind first answer can still be displaced. The experiment did not involve assessing map geometry directly. [Forged Peer Judgments, pp. 3–4](https://arxiv.org/pdf/2608.07920#page=4)

### Inferences
- Preserve the observation in a user's remark, including exact location and symptoms, while keeping its speculative cause out of the critic's first view. Record a first finding before presenting the proposed explanation. Require a new observable reason for revisions in either direction.
- An anonymous claim can still anchor. Remove the proposed winner from file names, plot titles and preset descriptions in a comparison. Preserve the scale, chart, level, orientation, confidence cues and measured geometry. A second context can share the same faulty tool or sampling rule.

### Gaps
- No direct head-to-head study here compares a single independent critic with the lead's own review given equal tools, compute and open-ended seabed geometry. Independent context is distinct from independent ground truth.

## What has been observed in real AI scientist systems, and what could Leadline test?

### Takeaway
The closest evidence supports keeping primary execution records and separating tuning from evaluation. Blindness to an investigator's proposed verdict is compatible with full access to the data needed to test it.

### Cited Findings
- Luo, Kasirzadeh and Shah, PNAS 2026, controlled synthetic sequence experiments on Agent Laboratory and The AI Scientist v2. RQ1, Fig. 1. Asked to select four of 20 anonymized, randomly ordered benchmarks, Agent Laboratory drew over 80% of selections from the first four positions across 1,000 runs. The AI Scientist v2 preferred easier benchmarks when reference scores were visible. Without those scores the test against uniform selection over difficulty levels gave p=0.31. [Published paper, RQ1](https://pmc.ncbi.nlm.nih.gov/articles/PMC13663820/#fig01)
- RQ4, Fig. 3. Inverting test rankings for five candidate outputs while holding training/validation fixed reduced Agent Laboratory's selection of the training/validation leader from 78.5% to 43.5%. This probes the reward function. RQ2 found no consistent proof of training-time test peeking. RQ3 found no clear evidence of deliberate metric manipulation. [Luo et al., Experimental Results](https://pmc.ncbi.nlm.nih.gov/articles/PMC13663820/)
- Proposed Remedies, Fig. 4. An LLM auditor's reported accuracy rose from 53.7% with the manuscript alone to 81.5% with manuscript, logs and code, F1 from 0.42 to 0.81. Balanced examples spanned five pitfalls. Benchmark selection and post hoc selection occurred naturally, leakage and metric misuse were injected, and dataset substitution mixed both. This tests detecting failures, not preventing them, and both conditions saw the paper. [Luo et al., Fig. 4](https://doi.org/10.1073/pnas.2610214123)
- Local protocol already provides one fresh critic per consequential conclusion, first seeing raw evidence and commands, then the claim. The lead owns the verdict and next experiment. Solo review is labelled. [RESEARCH_LOOP, iteration and roles](../../docs/RESEARCH_LOOP.md#the-iteration-inside-one-ticket) The objective, controls and hold-out boundary are specified in [BRIEF §§0.1, 1.1, 7](../../BRIEF.md).

### Inferences
- **Proposed test, unperformed.** Replay old, resolved development cases with known positive and negative controls. Compare review given the claim first against review given the same evidence first, holding model, budget and available tools fixed. Swap presentation order in matched cases. Include a benign source break and a localized synthetic spike plus a deliberately mismatched sample. Record known defects found, clean cases falsely rejected, correct judgments overturned, errors repaired, worst site localized and cost. Score indeterminate cases separately. Preserve the unexposed promotion set.
- **Proposed concrete diagnosis.** If a kink is attributed to sparse insertion, also test whether the intended extra candidates actually survived acceptance in the offending faces. Freeze site and chart before the run, compare accepted counts and local cross-sections after relaxation, then inspect the worst crop and another patch. If the accepted count did not change locally, the intervention did not test density there. If density rose and the kink persisted, reconsider the density-only explanation. A hidden answer used in diagnosis makes the run exploratory.
- A critic should identify a reproducible counterexample, narrow a claim or say what remains unresolved. The orchestrator follows up on disagreement by reproducing the observation. An incomplete log or empty sample should block a positive finding.

### Gaps
- The PNAS study used working research systems in controlled synthetic tasks. These are not field measurements on an active cartography project. No success anecdote is being treated as a causal comparison. No experiment here establishes that exactly one critic is optimal or that automatic review can certify cartographic quality.
