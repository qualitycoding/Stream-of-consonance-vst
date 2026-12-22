# Stream-of-Consonance VST3 instrument (and MPE output)

A JUCE 8.0.15 VST3 instrument (plus Standalone build for testing) that continuously plays a stream of
tones whose sounding sonority tracks an automatable **target consonance**, and simultaneously emits
the same stream as **MPE MIDI**.

> **Model caveat.** `Consonance` is *model* consonance from the Harrison & Pearce (2020) composite model
> fitted to Western listeners' ratings of **12-TET chords with harmonic timbres**. It is not a guarantee of
> perceived consonance in other tunings or timbres. The model's own listening study (`docs/LISTENING_PROTOCOL.md`
> in `Stream-of-consonance`, D-917) was run with 5 listeners and closed with exceptions: 7 of 9 conditions
> passed (all harmonic and stretched timbre conditions across 12-TET, 31-EDO and just intonation), and
> `inharmonic/31-EDO` and `inharmonic/just` remained outside the validated domain. Non-12-TET chords also
> emit the model's `ValidityWarning` in Python; inside the plugin, non-12-TET chords use the neutral
> familiarity fallback (`familiarity_mode = drop`, D-003).

## Current build status (read before installing)

The **C++ core model port** passes all **15/15 frozen core tests** against the Python oracle submodule
(`vendor/stream-of-consonance`, pinned at `da2852d`). Plugin code for S-009…S-014 (parameters, background
generator thread + lookahead queue, additive synth, MPE output, transport/ppq sync, editor) is implemented.
It was built and verified on **Linux JUCE 8.0.15** — including `pluginval --strictness-level 10` on the Linux VST3,
which exited **0 (SUCCESS)** (`vst/.checkpoints/pluginval_linux_output.txt`). **Windows MSVC x64 release verification, Ableton Live 12 parameter-lane and
MPE-routing checks, and the full 30-minute real-time soak on the target Windows host are still required**
(see `vst/.checkpoints/state.json` and root `EXECUTION_LOG.md`).

## Build on Windows (target platform)

Prerequisites: Visual Studio 2022 (MSVC x64), CMake ≥ 3.22, Ninja, JUCE **8.0.15** checked out at `D:/JUCE`
(or pass `-DJUCE_PATH=...`), and Python + numpy + pytest only if regenerating fixtures (do not regenerate
fixtures — they are frozen).

```bat
:: From the x64 Native Tools Command Prompt for VS 2022, at the repo root
git submodule update --init --recursive
sh vst/tests/verify_frozen.sh
cd vst
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DJUCE_PATH=D:/JUCE
cmake --build build --target StreamOfConsonance_VST3 StreamOfConsonance_Standalone
```

Notes:
- `-DCMAKE_BUILD_TYPE=Release` must be set **explicitly**.
- `JUCE_VST3_CAN_REPLACE_VST2=0` is set at directory scope in `CMakeLists.txt` before `add_subdirectory`.
- If VST3 copy fails on permissions, pass `-DVST3_COPY_DIR=%LOCALAPPDATA%/Programs/Common/VST3` or copy
  `vst/build/StreamOfConsonance_artefacts/Release/VST3/StreamOfConsonance.vst3` manually to your VST3 folder.
- Always initialise the submodule (`git submodule update --init`): the Python model is a pinned submodule
  under `vendor/stream-of-consonance`, not a vendored copy. (The plugin binary itself is self-contained C++ and
  does not run Python at runtime.)

## Controls and parameters

| Parameter | Range / values | Default | Automatable | Meaning |
|---|---|---|---|---|
| Pitch Mode (`pitchMode`) | `Note`, `Frequency` | `Note` | yes | Selects start units **and** candidate set (A-002): `Note` ⇒ MIDI note start and 12-TET candidates; `Frequency` ⇒ Hz start and free 1-cent candidates. |
| Start Note (`startNote`) | MIDI 0–127 (A4=440) | 57 (A3, 220 Hz) | yes | Read **at stream start only**. Greyed (but present and automatable) in Frequency mode. |
| Start Frequency (`startFreq`) | 20–5000 Hz (exponential skew) | 220 Hz | yes | Read **at stream start only**. Greyed (but present and automatable) in Note mode. |
| Consonance (`consonance`) | −0.7 … 2.2 | 1.6 | yes | Target model consonance, latched per note when generation begins (A-005). |
| Sigma (`sigma`) | 0.02 … 1.0 | 0.1 | yes | Tightness of the consonance level set (`-0.5*((c - target)/sigma)^2` weighting). |
| Rate (`rate`) | 1/1, 1/2, 1/4, 1/8, 1/16 | 1/4 | yes | Tempo-synced note division from host playhead. |
| Seed (`seed`) | 0–9999 | 7 | **no** | Saved in presets; generator uses numpy-compatible PCG64 (`Pcg64::fromNumpySeed`). |
| Restart (`restart`) | Button | — | **no** | Immediately applies pending start value and re-seeds from `seed`. |

- **Start changes mid-stream (A-003):** changing `Start Note`/`Start Frequency` does not re-anchor the sounding
  stream; the change shows as "pending" in the editor and takes effect on Restart or transport start.
- **Automation latency (A-005):** lookahead depth is **2 notes**, so target changes take effect after a lag of
  up to ~2 note intervals. `sigma` updates per generated note.
- **Restart / determinism:** the note clock is derived from host `ppq`, and RNG is reset from `seed` on transport
  start, locate jumps or Restart. Two offline bounces of the same arrangement produce bit-identical audio.
- **Underruns:** audio synthesis never calls `score()` on the audio thread. If a real-time queue underrun occurs,
  the last note repeats at reduced gain and the underrun counter increments (shown in the editor).

## MPE routing recipe for Ableton Live 12

The plugin sends an MPE lower-zone configuration on startup: **RPN 6 = 15 member channels** on channel 1 and
**RPN 0 (pitch bend range) = ±2 semitones** (`RPN 0,0`, MSB=2, LSB=0). Member notes are allocated round-robin on
**MIDI channels 2–16**, one note per channel while sounding, encoded as nearest 12-TET note + 14-bit pitch bend
(at most ±50 cents, ~0.024-cent bend resolution). In `Note` mode bend is always exactly centre (`8192`).

1. Add the Stream-of-Consonance plugin on a MIDI track (its own synth already sounds).
2. Create a second instrument track with an MPE-capable instrument; enable **MPE** on that track/receiving
   device and set its pitch-bend range to **±2 semitones** (or expect it to receive and honour RPN 0 — Live
   RPN handling from plugin MIDI output is assumption C-015 / risk R-006 and must be verified in your Live set).
3. Route MIDI input of that second track to the Stream-of-Consonance track's output, and monitor as desired.

## Verification artefacts

- `vst/tests/cpp/test_core.cpp` — frozen core suite (15 tests, `tests/FROZEN_MANIFEST.sha256`).
- `vst/tests/plugin/test_plugin.cpp` — **non-frozen** plugin tests T-015…T-019 (separate from the frozen manifest
  on purpose). Red-verification log and green log in `vst/.checkpoints/`.
- `vst/tools/offline_render.cpp` — offline renderer using `SynthVoice` (matches Python `render.py` envelope and
  peak normalisation; S-011 reference correlation measured at 1.00000000 against `render.py` on the fixture stream).

## Licences

Project code is under this repository's `LICENSE`/`NOTICE`. The plugin links **JUCE 8.0.15** (AGPLv3 for open-source
/ personal use as chosen in A-010, or commercial under a JUCE licence for closed-source distribution) and uses
`nlohmann/json` v3.11.3 headers in tests/build tooling (`vst/third_party/json.hpp`, MIT).
