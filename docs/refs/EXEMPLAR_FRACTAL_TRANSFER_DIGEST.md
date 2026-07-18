# Exemplar / fractal / self-similarity transfer, and derivative priors — digest

Added 2026-07-17 (#127/#127b). Topic: **does transferring shape/detail/roughness from exemplars —
or supplying better derivatives — buy CLOSENESS TO TRUTH, or only plausibility?** This is the
literature behind the author's "фрактальная упаковка / перенос формы по самоподобию" idea and its
successor ("нормали и веса из крупномасштабных известных сплайнов").

**Answer up front: no published result supports shape/roughness transfer as an accuracy play. It is
not merely unproven — it is measured negative and, for the roughness case, proven negative.**

**REFERENCE ONLY.** Flags: `[verified from document]` = quote/table read out of the local PDF by the
author of this digest; `[agent-verified from PDF]` = a research agent extracted it verbatim via
pdftotext but it was **not** independently spot-checked; `[agent-reported]` = weaker still.

---

## A. The theorem — why synthesized roughness must raise RMSE

**Marcotte, D., Allard, D. (2018).** *Stochastic Environmental Research and Risk Assessment* 32(1),
279–294 (arXiv:1607.08372), citing **Chilès, J.-P., Delfiner, P. (2012). *Geostatistics: Modeling
Spatial Uncertainty*, 2nd ed., Wiley, Ch. 7.** `[agent-verified from PDF]`

Conditional simulation decomposes exactly as `Z_cs = Z* + (Z_s − Z_s*)` — the min-MSE estimate **plus**
a synthesized fluctuation — so its error combines two independent kriging errors. The classical result:

> **MSE_s(x, C₀) = 2 · σ²_k,C₀(x)**

**Adding correctly-covarianced roughness to the best estimate exactly DOUBLES the error variance
(RMSE ×√2, +41%) — for any covariance model, fBm included.** Corroborated by *Conditioning by
Kriging* (Hadavand & Deutsch): "The kriged estimate is too smooth because its variance is too
small… the missing variance is the SK estimation variance."

→ **Smoothness is the PRICE of minimum error, not a defect to be fixed.** Our BRIEF §0.5 /
#127 §1 scope note said this from first principles; this is the published, citable form.

**Correction to our own phrasing** `[agent-verified from PDF]`: our note "on an fBm truth the min-RMSE
estimate between two constraints is the straight line" is exactly true only at **H = 0.5**. For H ≠ 0.5
the conditional mean is a smooth *nonlinear* curve. The direction (smooth beats synthesis) holds; the
straight line is a special case. Fix this wording wherever it appears.

## B. Fractal / IFS coding — the literal "фрактальная упаковка". REFUTED, measured

- **Jacquin, A. (1992).** "Image coding based on a fractal theory of iterated contractive image
  transformations." *IEEE Trans. Image Processing* 1(1), 18–30. Range blocks matched to larger domain
  blocks in the same image. **The asymmetry that kills it for us: the encoder minimises error against
  the KNOWN ORIGINAL — it fits with truth in hand, it does not predict.** In a bare strip there is no
  matching criterion to search on; the mechanism has nothing to optimise. `[agent-reported]`
- **★ Wohlberg, B., de Jager, G. (1999).** "A review of the fractal image coding literature."
  *IEEE Trans. Image Processing* 8(12), 1716–1729, **§IV-F "Resolution independence"** — verbatim:
  > "there is little evidence for the efficacy of this technique… while fractal techniques result in
  > more visually acceptable straight edges than linear interpolators, **they are inferior in terms of
  > the MSE measure**. An alternative study found slightly better results for the fractal technique in
  > isolated cases, but **a general superiority for the classical techniques**."
  
  (Citing Polidori & Dugelay, *Fractals* 5:111–123, 1997.) Abstract: "Most purely fractal-based schemes
  are not competitive with the current state of the art." **Our #127 finding, published in 1999, for
  fractal zoom specifically.** `[agent-verified from PDF]`
- **Barnsley, M. (1986).** "Fractal functions and interpolation." *Constructive Approximation* 2,
  303–329. FIFs interpolate the data points **exactly** (compatible with originals-exact), but the
  **vertical scaling factors are free parameters the data between points does not determine**.
  Choosing them to match a fractal dimension buys realism, not accuracy. No grid. `[agent-reported]`
- **Arakawa, K., Krotkov, E. (1992).** CMU-CS-92-194 — the closest to our problem (dense-from-sparse
  terrain *preserving roughness*, with uncertainty). **Their objective and validation is
  fractal-dimension match, NOT error-to-truth:** they show the method "preserves the roughness" and
  never demonstrate that roughness beats the smooth (T=0) reconstruction on elevation error.
  `[agent-verified from PDF]`

## C. Self-similarity without external data — the recurrence claim points the WRONG way

- **Glasner, D., Bagon, S., Irani, M. (2009).** "Super-Resolution from a Single Image." *ICCV 2009*.
  Patch recurrence across scales is **empirically real** and the mechanism is honest (recurring patches
  add linear constraints, making an under-determined system determined — not hallucination). **But the
  paper contains ZERO PSNR/dB**; its ground-truth comparison is purely visual, and it concedes small
  digits "could not be recovered, since their patch recurrence occurs only within the same (input)
  scale." Grid required. *Caveat flagged by the agent:* the headline recurrence figures use a
  **per-patch adaptive threshold** loosened for textured patches. `[agent-verified from PDF]`
- **★ Zontak, M., Irani, M. (2011).** "Internal Statistics of a Single Natural Image." *CVPR 2011* —
  **the adversarial crux**, verbatim:
  > "**Smooth patches recur very frequently, whereas highly structured patches recur much less
  > frequently.**"
  
  **Recurrence is ANTI-correlated with gradient content: exactly the information you need for gradients
  is exactly what does not recur.** Also a methodological gift that backs [[worst-case-not-average]]:
  "any averaging process that does not take into account the uneven distribution of gradient
  magnitudes, is governed by the errors in the smooth/undetailed regions… **damages in the most
  important fine details are not reflected in a global RMSE measure**" (>80% of patches have
  |grad| ≤ 20). `[agent-verified from PDF]`
- **★ Huang, J.-B., Singh, A., Ahuja, N. (2015).** "Single Image Super-Resolution from Transformed
  Self-Exemplars." *CVPR 2015* (SelfExSR) — **the decisive discriminator for seabed.** Self-exemplar SR
  wins **+0.2–0.3 dB on Urban100** (man-made repetition) but on natural images: "**it is difficult to
  find geometric regularity in such natural images, which our algorithm seeks to exploit**" — scoring
  ≈0.1 dB *below* A+. **Self-similarity transfer's measured advantage comes from man-made geometric
  regularity and evaporates on natural scenes. Seabed is a natural scene.** `[agent-verified from PDF]`

## D. Example-based SR / analogies — the authors say it themselves

- **Freeman, W., Pasztor, E., Carmichael, O. (2000).** "Learning Low-Level Vision." *IJCV* 40(1),
  25–47. **Zero PSNR/RMSE.** Verbatim: the algorithm "**makes-up** detail which, while **almost
  certainly not correct**, is plausible and visually pleasing." `[agent-verified from PDF]`
- **★ Freeman, W., Jones, T., Pasztor, E. (2002).** "Example-Based Super-Resolution." *IEEE Computer
  Graphics & Applications* 22(2), 56–65 — the cleanest sentence in this whole file:
  > "**Without very specific training data, it is not reasonable to expect to generate the correct
  > high-resolution information. We aim for the more attainable goal of generating visually plausible
  > image details.**" `[agent-verified from PDF]`
- **Hertzmann, A., et al. (2001).** "Image Analogies." *SIGGRAPH 2001*. Grid required. **Zero
  RMSE/PSNR/"ground truth" in the entire paper** — figures only. `[agent-verified from PDF]`
- **Yang, J., Wright, J., Huang, T., Ma, Y. (2010).** "Image Super-Resolution via Sparse
  Representation." *IEEE TIP* 19(11), 2861–2873. The one RMSE win (~7–17% over bicubic) — **but much
  of it comes from the global back-projection data constraint, not the invented detail**, and it needs
  a dense LR raster of the whole scene. Their own admission about a purer example-based method:
  "although NE generates visually more appealing images than Bicubic, **its RMSE is actually higher
  than Bicubic**." `[agent-verified from PDF]`
- **Blau, Y., Michaeli, T. (2018).** "The Perception-Distortion Tradeoff." *CVPR 2018*. **Proved:**
  "distortion and perceptual quality are at odds with each other… **this result holds true for any
  distortion measure**." `[agent-verified from PDF]`
- **Ledig, C., et al. (2017).** SRGAN, *CVPR 2017*. BSD100 4×: bicubic **25.94 dB**, SRResNet 27.58,
  **SRGAN 25.16** (human realism 3.56 vs 1.47). **The hallucinating method scores BELOW plain
  bicubic.** PIRM 2018 adds our own argument, published: "perfect perceptual quality can be achieved by
  randomly drawing natural images that have nothing to do with the input images."
  `[agent-verified from PDF]`
- **★ Baker, S., Kanade, T. (2002).** "Limits on Super-Resolution and How to Break Them." *IEEE TPAMI*
  24(9), 1167–1183 — **the ONE demonstrated transfer→RMSE win** (~20% RMS over 100 test images).
  **Why it worked, verbatim: "it uses a prior which is specific to the class of object."** The win
  comes from a strong, correct, CLASS-SPECIFIC prior — not from generic self-similarity. Echoed by
  Zontak: "our analysis does not hold for class-specific external database — which are extremely
  useful, even if small." `[agent-verified from PDF]`

## E. Terrain synthesis — plausibility, explicitly; and 2–3× worse when measured

- **Fournier, A., Fussell, D., Carpenter, L. (1982).** "Computer rendering of stochastic models."
  *CACM* 25(6), 371–384. Goal verbatim: "a **realistic, visually satisfactory** approximation to
  fractional Brownian motion." Their validation criterion for stochastic interpolation of *real
  digitized coastline points* — the direct ancestor of the idea — is that the result "**looks so real
  that those of us ignorant in geography** would have difficulty arguing that this is not in fact the
  coastline of Australia." **The criterion is fooling an ignorant observer.** They concede the
  approximation "is neither stationary, isotropic, nor self-similar, **as pointed out by
  B. Mandelbrot**" → **Mandelbrot, *CACM* 25(8), 581–583, 1982.** `[agent-verified from PDF]`
- **Zhou, H., Sun, J., Turk, G., Rehg, J. (2007).** "Terrain Synthesis from Digital Elevation Models."
  *IEEE TVCG* 13(4), 834–848 — verbatim: "Our goal in this work is the generation of
  **visually-compelling** terrain. **We do not address the separate issue of whether a synthesized
  terrain is geologically accurate.**" Grid required (4097² DEMs). **Zero RMSE.**
  `[agent-verified from PDF]`
- **Guérin, É., et al. (2017).** "Interactive Example-Based Terrain Authoring with Conditional
  Generative Adversarial Networks." *SIGGRAPH Asia 2017*. **No RMSE/MAE anywhere** — renders + a
  5-user Likert. "sufficient for many applications that **only need plausible terrains**."
  `[agent-verified from PDF]`
- **Gain, J., et al. (2015).** *Eurographics 2015* — the metric is INVERTED for our purpose: pleased
  that "in 54.6% of cases subjects chose the synthetic terrain over the real." `[agent-reported]`
- **★★ Argudo, O., Chica, A., Andújar, C. (2018).** "Terrain Super-resolution through **Aerial Imagery
  and** Fully Convolutional Networks." *Computer Graphics Forum* 37(2), 101–110.
  DOI 10.1111/cgf.13345. **Table 3 — RMSE (m) of 15 m DEMs upscaled, measured against REAL 2 m DEM
  ground truth** `[verified from document — read via pdftotext this session (pre-reboot); PDF now LOST
  and NOT re-fetchable — paywalled Wiley, Eurographics/UPCommons bitstreams 401/403. The numbers below
  are as I read them; re-verification needs a library login]`:

| Region | **Bicubic** | [YYDN07] | [GDGP16] | [AAC*17] | Net (Both) |
|---|---|---|---|---|---|
| Bassiero | **1.406** | 2.681 | 2.571 | 3.184 | 1.005 |
| Forcanada | **1.632** | 3.017 | 2.890 | 3.571 | 1.097 |
| Dürrenstein | **1.445** | 3.650 | 3.508 | 4.637 | 0.901 |
| Monte Magro | **0.917** | 2.293 | 2.205 | 2.993 | 0.587 |

  **Every example-based / dictionary terrain-amplification method is 2–3× WORSE than plain bicubic.**
  Grafting plausible exemplar detail moved the surface *away* from truth.
  **And the one method that DOES beat bicubic wins by consuming NEW REAL INFORMATION, not by
  transfer** `[verified from document]`: the FCN takes "a low-resolution DEM (15 m/pixel) **and its
  corresponding high-resolution orthophoto (1 m/pixel)**" and outputs the 2 m DEM. **There is no
  orthophoto of the seabed — that is precisely our problem.** The lesson generalises: *new measurement
  beats clever transfer; transfer without new measurement lost to bicubic every single time.*
- **Rees, W. (2000).** *Int. J. Remote Sensing* 21(1), 7–20: for DEM upscaling "simple bilinear or
  bicubic convolution is an adequate approach," accuracy governed by the surface's fractal dimension.
  `[agent-reported]`
- **★ Goff, J., Smith, W., Marks, K. (2004).** "The Contributions of Abyssal Hill Morphology and
  Noise to Altimetric Gravity Fabric." *Oceanography* 17(1), 24–37. Open access. **Seafloor
  self-affinity is weaker than the idea needs**, verbatim: the von Kármán model is a "**band-limited
  fractal**"; and "**In practice, this parameter is difficult to estimate because swath bathymetry does
  not provide a large-enough range of scales**… **Typically, this value is assumed to be ~2.2–2.3**."
  **The seafloor fractal dimension is ASSUMED, not measured**, over barely one decade of scales.
  **There is no single transferable H.** `[agent-verified from PDF]`

### E.1 "Is there ONE seafloor Hurst exponent to transfer?" — NO (added 2026-07-17, #127b)

A focused pass (research agent, primary PDFs; the three checkable numbers below — Gagnon bathymetry H, Goff
"assumed 2.2-2.3", and the multi-group scale-break rebuttals — were **re-fetched to data/refs and
confirmed verbatim 2026-07-17**; the per-swath Goff-Jordan 1988 D table remains `[agent-reported]`). Settles the premise behind
"transfer the statistic": there is no single seafloor H to harvest.

- **Goff, J., Jordan, T. (1988)** primary values (Table 2.2, five Sea Beam swaths), surface Hausdorff
  D = 3 − ν: **D = 2.47, 2.5 (fixed by hand), 2.55, 2.13, 2.22** ⇒ ν ≈ 0.4–0.9. The model is
  **explicitly anisotropic** (5 params: amplitude, orientation, two wavenumbers, D). Goff's own
  caveat: "the retrieval of the Hausdorff dimension D is often **not** [robust]." **D is often *fixed*
  by assumption, not measured.**
- **Goff & Tucholke (1997)**, *JGR* 102(B7): documents a **scale break** — profile D "changes at
  ∼10 m wavelength, from ∼1.27 at larger scales to ∼1.0 at smaller," and "an anisotropic, band-limited
  fractal model … **is not sufficient** to describe the full range of scales." D also differs between
  sites (∼1.15 vs ∼1.27).
- **Direct rebuttals — the seafloor is not even self-affine:**
  - **Herzfeld, Kim, Orcutt (1995)**, *Mathematical Geology* 27(3): "Although the seafloor may be a
    fractal … **it is not self-similar, nor self-affine**."
  - **Mark, Aronson (1984)**, *Mathematical Geology* 16(7): of 17 topographic samples, **only 1 shows
    fractal (self-affine) behaviour**; 15 need "ranges of scales having constant fractal dimension,
    separated by distinct **scale breaks**."
  - **Gagnon, Lovejoy, Schertzer (2006)**, *Nonlinear Processes in Geophysics* 13(5), open access:
    global DEM Hurst is **province-dependent** — bathymetry **H = 0.46 ± 0.03**, continents 0.66,
    margins 0.77 — and monofractal fBm is "at best an approximation of topography near the mean";
    topography needs a **multifractal** description (infinitely many exponents), not one H.
- **Turcotte (1987 / *Fractals and Chaos*, 1997)** presents topography's β≈2, profile D≈1.5 (ν≈0.5)
  as a **model fit to global spectra**, not a tight per-region measurement; Mandelbrot (1982) framed
  fBm terrain as a *generative model chosen to look like mountains*, saying "the goal of achieving a
  full description is hopeless."

**Net for #127b:** the one number the "transfer the statistic" story would harvest — a Hurst/fractal
dimension — is province-dependent (bathymetry H≈0.46 but ν anywhere 0.4–0.9), scale-broken,
anisotropic, and routinely *assumed* rather than measured. Combined with §F's oracle ceiling, the
statistic-transfer door is narrow and its published constants are abyssal-hill, not harbour
([[cited-is-not-fitting]]).

## F. Transferring / improving DERIVATIVES — the oracle caps the whole idea

**This is the section that bears on #127b (harvest normals & weights from detailed charts).**

- **★★ Renka, R., Cline, A. (1984).** "A triangle-based C¹ interpolation method." *Rocky Mountain
  Journal of Mathematics* 14(1), 223–237. Clough-Tocher element scored against truth **including a
  "True Derivatives" ORACLE row** — i.e. the exact experiment #127b proposes to approximate. Verbatim
  `[verified from document — pdftotext, this session]`:
  > "The maximum errors associated with the first four methods demonstrate that **errors in the
  > interpolant are sometimes offset by derivative errors, and thus improved derivative estimates do
  > not necessarily lead to a more accurate interpolant.** With regard to mean interpolation errors for
  > our local method, **in no case was more than half a digit of precision lost** due to errors in the
  > derivative estimates."
  
  → **A PERFECT normal oracle buys at most ~half a digit (≈3×) on the MEAN, and can make the MAX error
  WORSE** (on F1 the oracle's max error is ~2× worse than estimated gradients). Reported further
  `[agent-reported]`: in the sparse regime (33 vs 100 nodes) the oracle's advantage *shrinks* — i.e.
  the payoff is smallest exactly where our charts live. Given [[worst-case-not-average]], the max-error
  point is the sharp one. **This is a ceiling on the entire "get better normals" direction, published
  in 1984, measured, with the oracle we cannot beat.**
- **Nielson, G. (1983).** "A method for interpolating scattered data based upon a minimum norm
  network." *Math. Comp.* 40(161), 253–271. Global variational gradients, **no grid**. Renka & Cline
  measured it: accuracy "**comparable to** that of the local method" — the gain is speed, not accuracy.
  Their full thin-plate solve was **abandoned** (condition number 10¹⁰): "Method I cannot be
  recommended." `[agent-verified from PDF]`
- **★ Stead, S. (1984).** "Estimation of gradients from scattered data." *Rocky Mountain Journal of
  Mathematics* 14(1), 265–280 — **the one classical result favouring a NON-LOCAL estimator on OUR data
  geometry.** Multiquadric M₁ "consistently produced reasonable gradients… Particularly important is
  its ability to provide good gradient estimates for **structured data**" — and their Examples 2/5
  place data **in lines**: "This type of structured data often occurs in **geological applications**"
  (= contours, exactly our input). M₁ wins 65–72% there; Little's method blows up (max err 98.11 vs
  3.28). *Caveat:* Stead scores the **gradients**, not the resulting interpolant (compared "by visual
  inspection"). `[agent-verified from PDF]`
- **Mardia, K., Kent, J., Goodall, C., Little, J. (1996).** "Kriging and splines with derivative
  information." *Biometrika* 83(1), 207–221. "Spline fitting is well known to be a special case of
  kriging" — the formal bridge from CT gradients to a kriging posterior. Theory only, no
  error-to-truth. `[agent-reported]`
- **Goff, J., Jordan, T. (1988).** "Stochastic modeling of seafloor morphology: Inversion of Sea Beam
  data for second-order statistics." *JGR* 93(B11), 13589–13608. Seafloor as a Gaussian field with an
  **anisotropic 5-parameter von Kármán covariance** (amplitude, orientation, two characteristic
  wavenumbers, Hausdorff dimension), inverted from real Sea Beam data. **Paywalled — parameter ranges
  second-hand.** Calibrated on **abyssal hills** (spreading + faulting) — NOT dredged channels or tidal
  banks, so per [[cited-is-not-fitting]] only the *model family* could transfer, never the published
  values. `[agent-reported]`
- **Sun, J., Xu, Z., Shum, H.-Y.** Gradient Profile Prior (*CVPR 2008* / *IEEE TIP* 20(6), 1529–1542):
  beats bicubic on RMS 5/5, but **+1.11 dB total of which ~0.85 dB is back-projection — the learned
  prior itself is worth ~0.25 dB**; needs a grid and a σ_l we cannot measure. The authors concede that
  under a different degradation assumption, plain methods get "higher PSNRs than our method."
  `[agent-verified from PDF]`
- **Domain evidence is negative or unmeasured** `[agent-reported]`: **Nock, K., et al. (2019)**,
  *Heliyon* 5(10), e02570 — real bathymetry, 5-fold CV: "**interpolation offers as good or better
  upscaling in areas where only a few soundings… are available, or in smoothed regions**."
  **Hormann-Spinello-Schröder (VMV 2003)** — the closest analogue to leadline's own construction —
  reports **no error metric at all**. **Dakowicz & Gold:** "our evaluation was deliberately subjective."

## G. Verdict

1. **Anything that TRANSFERS SHAPE or ADDS ROUGHNESS: REFUTED for accuracy — do not pursue.** Not
   "unproven": *measured* negative (Argudo 2–3× worse; SRGAN below bicubic; Wohlberg §IV-F; Yang's NE
   worse than bicubic) and *proven* negative (MSE_s = 2σ²_k). Every terrain paper that declined to
   claim accuracy said so in its own words.
2. **The mechanism #127 named, now explained.** Natural terrain is only **statistically** self-affine
   (Mandelbrot's own distinction: exact/quasi self-similarity vs statistical). **What is scale-
   invariant in seabed is the STATISTIC, not the SHAPE.** Fractal coding and Glasner need
   deterministic/quasi recurrence of actual structures — which is why SelfExSR wins on urban façades
   and loses on natural scenes, and why Zontak's structured patches recur least. **The premise
   (self-affinity) never licensed the mechanism (transfer a deterministic shape).**
3. **The only principled accuracy story — transfer the STATISTIC, not the shape — is rated OPEN, WEAK.**
   Harvest covariance/anisotropy where dense, use the GP/kriging posterior to set gradients where
   sparse (Mardia bridges CT gradients ↔ kriging; Goff & Jordan give the seafloor-calibrated
   anisotropic family; kriging is scattered-native, **no grid** — compatible with our TIN rule). It is
   untouched by the 2σ²_k theorem (it improves the conditional mean rather than adding synthesis to
   it). **Arguments against it, which currently dominate:** Renka & Cline's oracle caps it at ≈half a
   digit on the mean while *worsening* max error and *shrinking* as data thins; #127 measured that the
   conditional mean between contours is already unbiased with no headroom; Goff's D is assumed, not
   measurable; and the published parameters are abyssal-hill, not harbour.
4. **The one condition under which transfer demonstrably buys RMSE: a strong, correct, CLASS-SPECIFIC
   prior** (Baker & Kanade ~20% RMS). Note this is a *parametric morphological* prior (our Dean
   profile, our dredged cross-section), **not patch/shape transfer**. That is the only door left open
   by this literature, and it is a different idea from the one that was asked.
5. **Metric warning, keep it** (backs [[worst-case-not-average]]): Zontak & Irani show a global RMSE is
   dominated by smooth regions and **hides damage to exactly the features we care about**. A промер
   scoring only mean error will not see a ruined escarpment.

**Honest gaps:** Fox & Hayes (1985) and Turcotte were not extracted (paywalled) — uncovered. Goff &
Jordan 1988 parameter ranges are second-hand. Glasner's recurrence figure rests on an adaptive
threshold. **Nothing here was run on leadline data** — every claim above is literature; #127's промер
(`tools/profile_shape.cpp`) is the only measurement on our own charts.

## Where this feeds the project

`backlog/wip/127_*` — the shape-transfer negative this corroborates *independently and from a
different direction* (we measured a censoring artifact on our charts; the literature says the premise
never licensed the mechanism anyway). `docs/ALGO_WIKI.md` carries the one-line verdicts. Scale-band
transferability (a *different* premise) lives in `SCALE_BANDS_CROSS_SCALE_TRANSFER_DIGEST.md`.

**#127b measured on our charts (`tools/normal_gap.cpp`, US5CA13M + US5NY1CM, corrected 2026-07-18):**
§F is the oracle ceiling; the data says there is even less to recover than that. On
**production-realistic** input — all charted contours KEPT (they are immutable originals; production
never drops them), only soundings thinned (`keepLevel=1`) — the thinned surface's normals are already
**directionally near-perfect: median angle ≈0°, magnitude ratio 1.00.** The only residual is
collapse-to-flat far from soundings (~9→24 % of vertices as distance grows), i.e. the #123 escarpment
restated: an unsampled interior far from any anchor flattens.
**Correction to an earlier reading:** a first pass used `keepLevel=2` (drop every 2nd isobath too) and
saw median angle 8–17° and collapse 20→61 %. That mostly measured the DECIMATION — dropping the
contours that *carry* the slope — not an estimator weakness; production keeps every contour, so those
numbers overstate the gap. Skeptic check ([[suspect-own-implementation-first]], [[verify-on-real-data]]):
keep-all-contours halves the collapse and drops the angle error to ~0°.
**Net:** the "harvest better normals" direction is doubly closed — the oracle caps the payoff (§F) AND
on realistic input there is almost no error in the normals to begin with. The residual worth anything
is the far-from-sounding flattening, which is a *sounding-density* problem (#123), not a *normals*
problem — and no transfer addresses it.
