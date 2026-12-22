
## v3.9 addendum (2026-11-02)

1. **D-901** — Source tip `40f3d3a1bfe8917fad3b56bee1190fe7ea1854a2` is the rollout addendum commit, child of audited `d4075852db02391ed0be2a25fd30132728279b99`; implementation descends from it.
2. Root-level planning now also lives under `plan/` so the controller's verifier can run with `--plan-root plan`; root originals are preserved unchanged.
3. **D-905** — git transport blocked; reads via codeload, writes via Git database API; remote SHA verified after every push. No local build/test/mutation runs; CI is the authoritative venue; estimates labelled.
4. **D-906** — no fresh-context reviewer; review substitution recorded with High risk.
5. G-003 lesson/knowledge pushes pending sign-off (do-not-push until then).

5. **D-982 — vendored oracle replaced by a pinned submodule; fixtures regenerated (owner-ordered spec change, 2026-12-22).**
   The vendored copy of the Python `consonance` package at the repository root was deleted and replaced by a git
   submodule at `vendor/stream-of-consonance`, pinned to commit `12ab82f` (then-current `main` of
   `qualitycoding/Stream-of-consonance`). Reasons: the copy was already stale (it predated D-913 and tranches R2–R7)
   and silently drifted; a pinned submodule makes the reference implementation explicit and bumpable. Consequences,
   all owner-accepted: (a) `tests/test_pitch_grid.py` was deleted — it imported `consonance.pitchgrid`, removed
   upstream in PR #1 (merged into `pitchset`); it was never part of the frozen suite. The remaining Python tests
   pass against the new oracle. (b) The golden fixtures were regenerated from the new oracle — the reference moved
   from `9c8e5e1` to `12ab82f` — so `vst/tests/FROZEN_MANIFEST.sha256` was re-issued (this is the documented spec-change
   path of `vst/tests/FROZEN.md`, executed by owner decision rather than the TEST_CHALLENGE procedure). The new oracle
   is listening-validated (D-917). (c) `src/soc_core.cpp` still implements the pre-D-913 model, so T-002, T-006,
   T-009 and T-011 now fail against the regenerated fixtures; refreshing the port to the new spec is a follow-up tranche.
   pytest finds the oracle via `pytest.ini` (`pythonpath = vendor/stream-of-consonance`).
