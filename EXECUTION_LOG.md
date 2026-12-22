
# v3.9 addendum execution (2026-11-02)

| Step | Attempt | Result | Commit / evidence |
|---|---|---|---|
| S-ADD-000 | 1 | pass | see commits on `impl-v39-addendum-20261102` |
| S-ADD-001 | 1 | pass | see commits on `impl-v39-addendum-20261102` |
| S-ADD-010 | 1 | pass | see commits on `impl-v39-addendum-20261102` |
| S-ADD-020 | 1 | pass | see commits on `impl-v39-addendum-20261102` |
| S-ADD-030 | 1 | pass | see commits on `impl-v39-addendum-20261102` |
| S-ADD-040 | 1 | pass | see commits on `impl-v39-addendum-20261102` |
| S-ADD-050 | 1 | pass | see commits on `impl-v39-addendum-20261102` |
| S-ADD-060 | 1 | pass | see commits on `impl-v39-addendum-20261102` |
| S-ADD-070 | 1 | pass | see commits on `impl-v39-addendum-20261102` |
| S-ADD-080 | 1 | pass | see commits on `impl-v39-addendum-20261102` |
| S-ADD-090 | 1 | pass | see commits on `impl-v39-addendum-20261102` |
| S-ADD-100 | 1 | pass | see commits on `impl-v39-addendum-20261102` |
| S-ADD-090 | 1 | pass | verifier exit 0 (plan and vst/plan) |
| S-ADD-100 | 1 | pass | remote SHA verified |

## Pinned-oracle submodule (2026-12-22, branch `feat/pinned-oracle-submodule`)
Vendored Python `consonance/` deleted; `vendor/stream-of-consonance` submodule pinned at `12ab82f` (D-982).
`tests/test_pitch_grid.py` dropped (pitchgrid removed upstream; not frozen). Golden fixtures regenerated from the
new oracle (reference `9c8e5e1` → `12ab82f`); `vst/tests/FROZEN_MANIFEST.sha256` re-issued; provenance note updated in
`vst/tests/FROZEN.md`. Python suite green against the new oracle. C++ suite vs new fixtures: 11/15 (T-002, T-006,
T-009, T-011 fail — the port still implements the old model; refresh is the follow-up tranche).

## Port refresh to the 12ab82f spec (2026-12-22, branch `feat/port-refresh-12ab82f`)
`soc_core.cpp` only (frozen `soc_core.h`, `test_core.cpp`, fixtures and manifests untouched; `verify_frozen.sh` OK).
Roughness now merges coincident partials over the whole chord (`interference.py::_merge_coincident` equivalent); harmonicity
de-duplicates pitch classes with 1e-6-cent circular tolerance (`harmonicity.py::unique_pitch_classes` equivalent), including
skipping candidates whose pitch class already sounds. `CandidateScorer` caches frequency-only pair shape factors for the
unchanged held set (merging never moves frequencies), keeping T-013 well under budget.
Result: 14/15 core tests pass (T-013 28.3 ms). Only T-011 fails — solely on exact-20.0-cent familiarity tolerance boundaries
(numpy vectorised log2 vs scalar log2 last-bit differences). Cross-implementation margin fix proposed to owner.

## T-011 resolved via oracle tolerance margin (2026-12-22, Option B, D-983)
Oracle PR #6 (D-918 in Stream-of-consonance) added `TOLERANCE_MARGIN_CENTS = 1e-9` to the familiarity cutoff; merged to
oracle `main` at `da2852d`. Submodule pin bumped `12ab82f` → `da2852d`; matching `+ 1e-9` margin applied in C++
`chordTypeFromCents` (`soc_core.cpp`); fixtures regenerated and `FROZEN_MANIFEST.sha256` re-issued. C++ core suite:
15/15 pass (1036/1036 checks, exit 0), T-013 28.16 ms, frozen verify script OK.
