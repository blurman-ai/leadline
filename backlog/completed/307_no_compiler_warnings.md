# 307 — The tree builds without g++ warnings

Module: `src/`, `tests/`. Complexity: quick_win. Dependencies: #306, which found them.

The CI lane `Release` builds with `-Werror`; 19 warnings made it fail.

## Outcome

- Fields left out of aggregate initializers have an explicit empty default (`Primitive`, `SndAxis`, `EvidenceSource`,
  `ChannelBed`). Dropped: an unused parameter in `local_relax_qp.cpp` and an unused helper in `channel_bed_test.cpp`.
- The dangling-pointer warning in `expected_thalweg_test.cpp` was a false alarm; the argument now has a name.
- Reproduce: `cmake -B build/release -S . -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_FLAGS=-Werror
  -DLEADLINE_BUILD_LABS=ON && cmake --build build/release`.

## Findings left open

clang 18 reports five more kinds of warning: an unused lambda capture (`expected_thalweg.cpp`), an unused field
(`correction_loop.cpp`), missing `override` (`insert_sink.h`), `struct`/`class` mismatch (`local_relax_qp.h`) and an
unused constant (`kink_audit_test.cpp`). No lane fails on them.
