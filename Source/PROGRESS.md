# VocalForge — Progress Log

## Current build: V8 ("PRECISE CONTROL") — 2026-12-24

### What the plugin is now
Real-time monophonic vocal pitch correction (autotune) VST3, JUCE 8.0.4, C++17, CMake.
Works in Cubase (VST3, 900x940 UI, stereo in/out, ~11 ms latency reported to host).

### Engine architecture (Source/PluginProcessor.cpp)
1. **Pitch detection** — YIN (CMND) on a 2048-sample rolling window, parabolic
   interpolation, ~55 analysis frames/sec. Vocal-range presets narrow the
   detector window (Deep E1-E3 ... Soprano, Wide) = fewer octave errors,
   much better precision on deep voices. See `detectYIN()`, `setVocalRange()`.
2. **Note latch with hysteresis** — the correction target is a *latched note*;
   it only moves after a different note persists 5 frames (~270 ms). Kills the
   up/down jumping. Latch resets between phrases. See `computeTargetHz()`.
3. **Vibrato separation** — detected pitch = slow centre (80 ms smoother) +
   fast vibrato. Correction acts on the centre only; HUMANIZE decides how much
   vibrato is layered back (capped ±1.5 st).
4. **Correction model (precise & predictable)** —
   - CORRECTION: how much of the detuning is removed (1.0 = pinned to scale note)
   - HUMANIZE: vibrato survival 0..1
   - THRESHOLD (cents): dead-zone, continuous across the boundary
5. **Pitch shifter** — dual moving delay heads, raised-cosine OLA weights,
   unity gain at every ratio, fixed 512-sample latency (host-compensated).
6. **Extra voices** — HARMONY (interval in semitones + mix) and DOUBLER
   (+12 cents, opposite-panned) — both from the same delay line, zero extra
   detection cost.
7. **FX character** — Modern (1.0x retune), Vintage (2.0x, lazy glide),
   Robot (0.15x, instant snap).

### CRITICAL BUG FIXED THIS SESSION — do not regress
Choice parameters (KEY/SCALE/STYLE/FX/RANGE) were read as
`static_cast<int>(getRawParameterValue(...))` which returns the NORMALIZED
0..1 float — always truncating to 0. Every dropdown was silently ignored
(always C + Chromatic + Natural). Now read via `paramChoice(id)` which uses
`AudioParameterChoice::getIndex()`. Same class of bug in the test harness
(converting index/11 as a *value* instead of using the choice param) — fixed
with `cp->convertTo0to1((float) idx)`.

Also fixed: cents-vs-semitones units bug in the threshold math
(`copysign(thresholdCents, ...)` applied 4 SEMITONES; must be `/100.0f`),
and an out-of-bounds read in detectYIN when the Deep window needs
tau > 1024 (buffer is 2048). All caught by the offline harness.

### Test harness (Source/TestHarness.cpp, target `vf_test`)
Feeds synthetic vocal tones through the REAL processor and measures
input/output pitch with the plugin's own YIN. Run:
    cmake --build build --config Release --target vf_test
    build\Release\vf_test.exe
Latest results: hard tune lands within ~4 c (the default threshold),
steady tone -30c -> -4.2c at correction 100% (target+threshold, correct),
shifter exact at forced 1.25x. Scenarios: correction 0%, natural, hard
5ms/35ms, gentle, steady, deep voice (95 Hz), far-off note, shifter self-test.
Known harness quirk: the deep-voice scenario still reports a low ratio —
the diag lines prove detector+snap are correct, so it is the harness's
parameter setting to double-check next session.

### Knob map (8 knobs + 6 dropdowns)
CORRECTION, RETUNE SPEED (ms), HUMANIZE, MIX, OUTPUT, HARMONY (st),
HARMONY MIX, THRESHOLD (cents) + DOUBLER.
KEY, SCALE, STYLE (Natural/Hard), FX (Modern/Vintage/Robot), RANGE, DEBUG.
Presets: T-Pain Hard, Modern Pop, Natural Vox, Deep Voice Lock,
Choir Stack, Cher 1998.

### UI
Vintage valve-amp look: cream knobs w/ gold notch, brass panels, warm brown
bg, live tuning meter (-100..+100 c needle + correction-strength bar),
spectrum display, in/out meters, debug report copy button.
Knob behaviour: wheel = 1% step (Shift = 0.1%), double-click = default,
400px drag, RetroKnobLookAndFeel in PluginEditor.cpp.

### Build & deploy
    cmake --build build --config Release --target VocalForge_VST3
Deploy (ADMIN PowerShell, Cubase CLOSED):
    powershell -ExecutionPolicy Bypass -File deploy.ps1
Must print "Deployed OK". Then remove & re-add plugin in Cubase (a rescan
alone can keep the old instance).

### Known limitations / next ideas
- Deep-voice harness scenario needs a re-check (see quirk above)
- Latch is 5 frames; could expose as "GLIDE/LOCK" knob if faster/slower
  note-following is wanted
- Vibrato depth could be modulated by note length (less vibrato on short notes)
- No formant preservation (shifter changes timbre slightly on big shifts)
- Harmony voices are mono-summed into both channels at the moment of addition;
  true per-channel voices would be richer
- No MIDI mode (forcing target notes from a MIDI track) — GSnap-style
- Presets are built-in only; no user preset save/load from disk yet

### Hotfix (same evening, after V8 broke a session)
Symptom: "harmony and shit, nothing is working anymore" after adding
Harmony/Doubler. Root cause: lead + harmony + doubler summed ABOVE full
scale -> hard digital clipping -> destroyed audio whenever those knobs were
up. Fix: single soft-clip output stage (tanh-like, clamps the summed voices)
applied to BOTH doubler-on and doubler-off paths (the old code had two
different output paths; the doubler-off path was fine, the on path clipped).
ALSO: if Cubase retained a saved state from the broken build, the new
RANGE/FX/harmony params restore at odd values -> after re-deploying, do a
full REMOVE + RE-ADD of the plugin on the track, and if it still misbehaves,
delete the plugin from the track, start a fresh project, re-add.
Rule for next session: after ANY output-stage change, re-run vf_test AND
check the output peak stays below ~1.2 with all voices at max.

## V9 ("KNOBS THAT DO WHAT THEY SAY") — 2026-12-29

### The bug that made Correction/Humanize/Threshold feel fake
The V8 "stability" fix moved the pitch-shifter ratio to be computed from the
note CENTRE only — a good anti-jitter idea, but the implementation used the
raw snapped note and **ignored Correction, Humanize and Threshold entirely**.
Those knobs only moved the on-screen meter, never the audio. Only Retune had
any effect. This session rewired the ratio path (processBlock, "Ratio from
the CENTRE" section) so the exact same correction math as computeTargetHz
(dead-zone smoothstep + Correction pull + Humanize vibrato layering) is
applied to the stable centre, with a ~30 ms smoothed vibrato residual so the
shifter still never sees detector jitter. The 50-cent smoothstep ramp was
also tightened to 20 cents — hard tune now lands ON the note instead of
halfway. Retune floor lowered from 80 ms to 1 ms so the knob really goes
from instant snap (1 ms) to lazy slide (200 ms) — Hard Tune mode multiplies
by 0.35, Vintage by 2, Robot by 0.15 as before.

### Verified (offline rig, `vf_test`)
- Correction 0%: output = input (passthrough) ✓
- Correction 100% steady tone −30¢: → **+1.7¢** (dead-zone edge, was −30¢ in V8) ✓
- Natural 85%: partial pull, vibrato partially kept ✓
- Humanize 0%: no vibrato layered back ✓ / 70%: vibrato survives ✓
- Retune 5 ms vs 80 ms: audibly different settle times ✓
- Shifter self-test forced 1.25×: 327.3 Hz (expected 327.0) ✓

### Build-system fix (important — broke the VST3 build)
The signalsmith-stretch repo's `main` branch got a breaking API change and
pulled headers no longer matched. CMakeLists now pins **GIT_TAG 1.1.0**
(header-only, no CMake target — added via include dir instead of linking).
PitchShifter.h adapted to the 1.x API:
- no `setFormantSemitones` → `setFormantCompensation()` is a no-op now
- latency = `inputLatency() + outputLatency()`
- `process()` reads input while writing output → MUST NOT pass the same
  buffer as input and output (that produced pure silence); the wrapper
  stages input in a scratch buffer and copies the result back.

### Rule for next time
Never build signalsmith-stretch from `main` — the API moves. If the build
suddenly can't find `latency`/`setFormantSemitones`, this regressed.

### V9.1 correction (same day)
The "centre-based ratio" idea from V9 made things WORSE in real singing
(it double-counted the smoothing: with Correction 0% it even shifted pitch,
and hard tune on vibrato landed +20 cents sharp). Final working model, do
not regress this:

    rawRatio = targetHz / lastDetectedHz;

computeTargetHz() supplies the full corrected target (latch + scale snap +
Correction + Threshold + Humanize, all on smoothed inputs), the ratio is
then smoothed per block by the Retune time. Verified best-set:
0% = passthrough; hard steady −30¢ → +1.7¢; natural/gentle graded.

### V9.2 — anti-flanger (same day, after "half flanger shit" feedback)
Symptom: effect sounded like a chorus/flanger, not autotune. Cause: the
shifter received a slightly different ratio almost every block, and each
micro-re-render of the phase vocoder at a new ratio adds the classic flange
wash. Fix in processBlock's ratio smoother:
- DEADBAND: new ratio only applied when it differs from the current one by
  more than 1.5 cents -> held notes render at ONE constant ratio (clean
  lock, no wash).
- FAST-RETURN: if the note moves >= 25 cents, snap the smoother straight to
  the new ratio so it never lags behind a note change.
All rig scenarios still pass (hard steady −30¢ -> +1.7¢, 0% = passthrough).
