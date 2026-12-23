# DEVIATIONS

Logged per the plan's default decision rule: reversible, non-scope-expanding choices made
during implementation, applied and continued rather than halted on.

## Build: core test suite compiled at -O3, not -O2

`tests/cpp/Makefile`'s default `CXXFLAGS` changed from `-O2` to `-O3` (no `-ffast-math`, no
semantics change). Measured effect on T-013's benchmark: 51.5 ms -> 48.1 ms. Verified this does
not change any test's pass/fail status other than the timing itself (all 15 tests produce
identical results at -O2 and -O3, checked before and after). Does not touch `soc_core.h` or any
frozen file's *content*, only a build flag in the non-frozen Makefile.

## T-013 remains over budget (S-006's documented failure path)

Measured 48-52 ms against the 40 ms budget in this planning sandbox, a shared cloud container of
unknown, possibly throttled CPU characteristics -- not the target Windows machine. Per S-006's
`On failure`, the correct response is D-002's resolution ladder (drop free mode's default
candidate resolution), applied once real hardware is available to measure against, rather than
weakening T-013 itself. Likely bottleneck, for whoever picks this up: `CandidateScorer::score()`'s
held-candidate cross-roughness term calls `std::pow(x, 0.65)` and `std::exp()` roughly 870,000
times per call (heldPartials x candPartials x nCandidates, here 33 x 11 x 2401) -- an
algorithmic cost, not something `-O3` alone resolves. Left as-is rather than risking an
unverified rewrite of the numerically load-bearing roughness term under time pressure; the
existing implementation is *correct* (T-002, T-006, T-009, T-014 all pass), only not yet fast
enough on this specific machine.

## T-011: see TEST_CHALLENGE.md

Filed formally rather than logged here, since it required reverting an attempted fix.

## Adopted the lessons & knowledge addendum (v3.1 -> v3.2 addendum)

Mid-run, as the implementing agent, per the addendum's "Implementing agent (the plan is already
pushed)" adoption path. No frozen test, security control, data integrity guarantee, public
interface, or evidence class is touched by this — it adds process (Rules 11-13), two closing plan
steps, and new non-frozen files (`lessons/`, `knowledge/`, `research/PRIOR_KNOWLEDGE.md`,
`RETROSPECTIVE.md`, `plan/GATES.md`) — so v3.1's default decision rule permits applying it without
a halt. Ran the retroactive-lessons catch-up (10 lessons for corrections already made this run)
and the knowledge-item catch-up (6 new facts), per the addendum's explicit instructions for this
adoption path; skipped R0 proper (research is over) but read the store as part of S-RETRO instead,
recording applicability in `research/PRIOR_KNOWLEDGE.md`.

**Two-repo split, not the addendum's single-store default.** The addendum's default proposal is
one repository (`agent-knowledge`) holding both `lessons/` and `knowledge/`. The human specified
two separate repositories instead (`qualitycoding/Lessons`, `qualitycoding/knowledge`), matching
their own pre-existing convention from an earlier run on this same codebase (confirmed: both
repos already existed, populated by `gen-20260919T204010Z-consonance-inverse`, the run that built
the Python `consonance` package this plugin ports). Followed the human's explicit instruction and
established convention rather than the addendum's generic default.

**One planning correction made as a direct result of the catch-up read**: `D-009` narrows the
Consonance parameter's range from the model's full published regression range (−0.7…3.1) to
−0.7…2.2, using attainable-range evidence for 4-note sonorities that the knowledge store already
held (`K-20261004T102022Z-composite-score-attainable-range`) but this plan's original `A-004` had
not checked. Logged as its own decision record (D-009) and as a recurrence of an existing lesson
(`L-20261004T151000Z`, `recurrence_of: L-20261004T102005Z`), not silently folded into this entry.

## S-KNOW push: partial completion, Stream-of-consonance-vst held back

Lessons and knowledge stores pushed and verified (see `GATE-G-003.md`'s Outcome section). The
addendum-adoption changes to `Stream-of-consonance-vst` itself (this file, `plan/PLAN.md`'s
closing steps, `plan/GATES.md`, `RETROSPECTIVE.md`, `research/PRIOR_KNOWLEDGE.md`, the 11
lessons and 6 knowledge items as committed to the working branch, D-009) are committed locally
(`f0d2c09`) but not pushed, for lack of a working credential scoped to that repository at the
time S-KNOW ran. Delivered as a git bundle instead. This is the addendum's own documented
fallback (3.7.2.3) applied to the one part of the push that could not complete, not a reason to
hold back the parts that could.

## v3.9 addendum (2026-11-02)

D-901 tip drift benign; API-only writes with remote-SHA verification; no local build/test/mutation execution (D-905); no fresh-context review (D-906); G-003 stores pending sign-off.


## S-009–S-014 execution (2026-12-22) — build venue, reference render and offline sync deviations

Per the plan's default decision rule, reversible non-scope-expanding choices made during S-009…S-014 are logged
here rather than halting. None of these touches frozen tests, the model's numerical behaviour, or `soc_core.h`
(`sh vst/tests/verify_frozen.sh` passes; core suite 15/15 pass).

* **Build/test venue substituted: Linux x86-64 g++ 12.2 instead of Windows MSVC x64 (venue deviation only).**
  Target remains Windows 10/11 x64 + Live 12 (A-008, SC-6) and this does **not** mark the Windows build,
  Live parameter-lane, Live MPE-routing or pluginval-on-Windows checks as passed. JUCE tag `8.0.15` pin verified
  at commit `91ad83ae34a81e0833b1a2b0866f54846370ae53` (S-002's SHA recorded). Local non-root CMake 3.30.5 and
  Debian header sysroot used solely to supply missing Xrandr/ALSA dev headers in the Linux sandbox. `JUCE_WEB_BROWSER=0`
  and `JUCE_USE_CURL=0` set in `CMakeLists.txt` (plugin performs no web/network operations; avoids curl dependency).
* **Plugin tests T-015…T-019 placed in a separate, explicitly non-frozen binary.** `tests/FROZEN.md` mandates
  `test_core.cpp` is the only core test file and forbids other files claiming manifest coverage. New suite:
  `vst/tests/plugin/test_plugin.cpp` (banner states NON-FROZEN), built as `soc_plugin_tests` linking
  `StreamOfConsonance_SharedCode`. Red-verified against an S-009 skeleton `processBlock` before implementing
  S-010…S-013 (`vst/.checkpoints/plugin_tests_red.txt`): T-015 passed red (parameter layout is S-009's deliverable,
  same pattern as T-000 passing red in the core suite), T-016/T-017/T-018/T-019 failed red on expected assertions.
  Green log in `vst/.checkpoints/plugin_tests_green.txt`.
* **S-011 reference WAV `examples/out/standard_target_1.6.wav` does not exist in the repo, and the committed demo
  summary's stream is stale (pre-D-913).** `examples/out/` contains only `streams.json`, whose `standard_target_1.6`
  notes begin `[500, 1000, 0, -200]` whereas current oracle `standard_t1.6_seed7` (fixture stream, matching current
  generator) begins `[500, 1200, -500, 200]` — comparing a render of the new stream against a render of the old
  demo stream would correlate poorly by construction. Reversible fix: rendered the reference directly from the
  pinned oracle's `consonance/render.py` (`render_stream`, default `note_dur=0.5`, `sustain_notes=4`, `sr=44100`)
  on the fixture `standard_t1.6_seed7` notes and compared against `SynthVoice` offline output. Result: correlation
  **1.00000000** (identical 630630-sample length). Also noted: `plan/PLAN.md` S-008's checkpoint parenthetical
  ("500, 1000, 0, -200") is a stale pre-D-913 value; left as historical plan text, recorded here.
* **Non-realtime offline bounce pacing in `processBlock` (S-010.3 non-blocking rule preserved in real time).**
  In an offline bounce the host runs faster than real time (a 512-sample block completes in microseconds while
  scoring 2401 candidates takes ~28 ms), so a purely non-blocking pop underruns non-deterministically and breaks
  T-018's bit-identical bounce criterion. Real-time `processBlock` never waits (`isNonRealtime()` is false): it
  uses pure lock-free `AbstractFifo` pops and applies S-010.6's underrun fallback. Only when `isNonRealtime()` is
  true does `processBlock` sleep briefly per due note waiting for the background generator (bounded 400 ms per
  note). Generation still runs exclusively on `GeneratorThread` and never calls `score()` on the audio thread.
* **Audio-side parameter reads and target latching.** `consonance` and `sigma` are read on the audio thread via
  APVTS atomic raw values (`load()`) — lock-free and allocation-free — and published into sequence-indexed target
  slots for the generator (lookahead depth 2, capped to at most 8 published-ahead of generated notes so the
  16-slot ring never overwrites an unconsumed target). This makes each note's latched target a deterministic
  function of sequence position in offline bounce rather than generator thread wake-up timing.
* **`locateJump` threshold uses 0.05 ppq rather than sample-counter jitter tolerance.** A 1e-4 ppq backwards
  threshold caused spurious transport resets under normal thread-sleep jitter in real-time tests (observed as
  restart storms). Real seeks/loops move by at least 0.05 ppq. Offline determinism tests use block-derived ppq.
* **T-019 scope on this venue.** Verified on Linux: a **60 s real-time wall-clock segment** (free 1-cent, 120 BPM,
  0.05 Hz full-range −0.7…2.2 triangle consonance automation) with **121 notes triggered, 0 underruns and 9.3% of
  one core generator CPU** (below 25%), plus the 60 s offline automated bounces. The plan's full **30-minute
  wall-clock real-time soak on the target Windows host** (S-016) is **not** claimed complete.
* **T-015 / T-016 partial host scope on this venue.** T-015 verified parameter IDs, defaults, ranges and
  `isAutomatable()` flags via JUCE (6 automatable parameters; `seed`/`restart` non-automatable); Ableton Live's
  automation lane list is still pending on Windows. T-016 verified RPN 6 (15 members) and RPN 0 (±2 bend) output,
  pitch-wheel values (8192 in Standard mode), member noteOn events and channel allocation on emitted MIDI; routing
  to a second Live track (and C-015 / R-006 RPN handling by Live) is still pending on Windows.
* **MPE note-off note numbers.** Member note-offs send the actual MIDI note allocated to that channel (not a
  hardcoded note number), and use CC 123 all-notes-off on restart. RPN null (CC 101/100 = 127) is sent after each
  RPN block. Exact RPN sequence recorded in `vst/.checkpoints/mpe_rpn_sequence.txt`.
* **T-020 `pluginval` run on Linux venue (not Windows sign-off).** `pluginval --strictness-level 10 --validate`
  on the Linux VST3 build exited **0 (`SUCCESS`)**, saved to `vst/.checkpoints/pluginval_linux_output.txt` (deliberately
  named `_linux` so it cannot be mistaken for S-015's Windows `pluginval_output.txt`). Also passed Steinberg's VST3
  validator step, plugin state save/restore, automation across all default sample rates and block sizes, and
  parameter fuzzing. Windows pluginval on the MSVC Release VST3 remains required for T-020's target sign-off.
* **Partial soak CSV naming.** The 60 s real-time summary is saved to `soak_segment_60s_log.csv` rather than S-016's
  `soak_log.csv`, so an unrun 30-minute host soak cannot be mistaken for a completed one.
* **MSVC portability: `__uint128_t` removed from PCG64 (frozen-header repair, owner-authorised via
  "push the patch to the remote").** The PCG64 128-bit LCG state was stored in GCC/Clang's `__uint128_t`,
  which MSVC does not provide — every Windows translation unit failed at `soc_core.h`. The state is now two
  hi/lo `std::uint64_t` words per member (`stateHi_/stateLo_/incHi_/incLo_`) with portable 32-bit-limb
  `mul64x64`/`mul128`/`add128` helpers. Verified bit-identical to numpy PCG64 (`random_raw` and `random()`
  for seeds 0, 1, 7, 42, 9999, 2^32-1) and the frozen suite re-ran green on this venue: 15/15 tests,
  1036/1036 checks. Only `soc_core.h`'s hash changed in `FROZEN_MANIFEST.sha256`; `test_core.cpp` and all
  fixtures are untouched. No behavioural change (D-005 bit-identical streams preserved).
