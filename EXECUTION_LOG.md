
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

## S-009…S-014 implementation + Linux JUCE verification (2026-12-22, branch `feat/plugin-s009-s014`)
JUCE 8.0.15 SHA recorded: `91ad83ae34a81e0833b1a2b0866f54846370ae53` (S-002 pin verified). Implemented
`vst/CMakeLists.txt` (VST3 + Standalone, exact plan flags, `JUCE_VST3_CAN_REPLACE_VST2=0` before `add_subdirectory`),
`PluginProcessor.{h,cpp}` (APVTS normative parameters, Note/Frequency switch, ppq note clock, restart/locate RNG reset,
start latch A-003, pending indicator), `GeneratorThread.{h,cpp}` (`juce::Thread`, `AbstractFifo` ring 8, lookahead 2,
sequence-indexed target slots, epoch-rebuild of scorer on restart/mode change, atomic underrun counter),
`SynthVoice.{h,cpp}` (JUCE-free additive voice, shared-timbre assertion at construction, 20 ms attack / 250 ms release,
4-note window), `MpeOutput.{h,cpp}` (RPN 6 = 15 members + RPN 0 = ±2, channels 2–16, `encodeMpe` bends, Standard 8192),
`PluginEditor.{h,cpp}` (APVTS Slider/ComboBox/Button attachments, greying of inactive start control, realised
consonance and underrun readouts).
- Red-verified plugin tests on S-009 skeleton (`vst/.checkpoints/plugin_tests_red.txt`): T-016/17/18/19 failed red,
  T-015 passed red. Full green run on Linux JUCE 8.0.15 (`plugin_tests_green.txt`): T-015, T-016, T-017, T-018, T-019
  all PASS (T-018 two 60 s automated bounces bit-identical; T-019 60 s real-time 0 underruns, 9.3% CPU).
- S-011 correlation: **1.00000000** vs oracle `render.py` on fixture stream (D-logged reference substitution).
- `verify_frozen.sh` OK; frozen core suite **15/15 pass** (`soc_core.h` and `test_core.cpp` untouched).
- Still pending on target Windows host (NOT claimed passed): MSVC Release x64 build, Live 12 lane list & MPE routing
  & save/reload, Windows pluginval, full 30-min real-time soak (S-016), S-017 release sign-off, S-RETRO/S-KNOW G-003.

- `pluginval --strictness-level 10` on the Linux VST3 (`xvfb-run -a -s "-ac"`): **exit 0, SUCCESS** — logged in
  `vst/.checkpoints/pluginval_linux_output.txt` (Linux venue only; Windows pluginval + Live checks still open for T-020).
