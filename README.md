# Leadline

**Leadline is an advisory reconstruction layer for simulation and appraisal — never an authoritative
navigation depth.** It preserves charted soundings, contours, coastlines, and walls as exact constraints,
reconstructs plausible seabed morphology between them, and is validated against held-out public bathymetry.

The project is a clean-room C++ reimplementation built only from public data and cited public methods.
The surface is a constrained TIN, not a raster; geometric predicates are exact integer predicates.

![Held-out isobath validation crop](backlog/glm/channel_study/crops/q1_improve_trench_80_rc0_0_4703.png)

*Research validation crop, not navigation output and not the current product default: blue charted
contours bracket a hidden green truth isobath; orange and purple lines are experimental tension-surface
reconstructions; black dots are charted soundings.*

## Scope

Use cases are route appraisal where survey-grade S-102 is unavailable, maritime simulation and V&V,
port digital twins, dredging pre-analysis, and reproducible research on chart-preserving bathymetry.
It is **not** an ECDIS-certified navigation layer, a hydrographic survey replacement, or a safe-passage
claim. Outputs do not yet carry the complete per-cell confidence product contract (#171).

## Build and run in five commands

Prerequisites: CMake, Ninja, and a C++20 compiler.

```sh
git clone https://github.com/blurman-ai/leadline.git
cd leadline
cmake -B build/debug -S . -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build/debug -- -j4
./build/debug/leadline densify tests/fixtures/real/enc_us5ny1cm_sub.chart build/debug/example.iso 1.0 50
```

The last command writes dense isobaths to `build/debug/example.iso` using the product default
(`tension`, promoted on the #170 hold-out gate; DECISIONS 2026-12-14). Other registry surfaces are
`naive`, `canonical`, and `strip`, reachable with `--surface <name>`.
`leadline route` appraises a passage at a water level (`--water-level`) and finds its tidal windows (`--tide`,
`--chart-datum`): see [docs/ROUTE.md](docs/ROUTE.md).
Run the test suites with `( cd build/debug && ctest --output-on-failure )`.

## Read next

- [BRIEF.md](BRIEF.md) — authoritative product, clean-room, geometry, and advisory-framing spec.
- [STATUS.md](STATUS.md) — current measured state, frozen default, and active execution waves.
- [gates/MANIFEST.md](gates/MANIFEST.md) — visual gate gallery trail and regeneration commands; image
  bytes are in the linked GitHub release asset.
- [docs/ROADMAP.md](docs/ROADMAP.md) and [docs/PRODUCT_ROADMAP.md](docs/PRODUCT_ROADMAP.md) — scope,
  current focus, and web-product path.
- [docs/DATA_SOURCES.md](docs/DATA_SOURCES.md) — public datasets and attribution.
- [THIRD_PARTY.md](THIRD_PARTY.md) — external dependencies and licenses.

MIT licensed; see [LICENSE](LICENSE). Public input data keep their own attribution requirements.
