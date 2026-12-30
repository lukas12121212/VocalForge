# VocalForge

**Real-time vocal pitch correction (autotune) plugin — VST3 for Windows.**

VocalForge listens to a monophonic vocal and pulls it onto the notes of the
scale you choose, in real time, with a vintage valve-amp style interface.

![VocalForge](assets/VocalForge1.png)

## Features

- **Real-time pitch correction** — YIN pitch detection with a latched-note
  correction engine: no up/down jumping, clean lock on held notes.
- **6 vocal range presets** — Deep (E1) up to Soprano (A5), plus Wide. Pick the
  range that matches the voice so the detector locks on immediately.
- **Correction / Humanize / Threshold** — from surgical hard tune to a gentle
  nudge that keeps the singer's vibrato alive.
- **Retune Speed** — 1 ms instant snap up to 400 ms lazy glide.
- **Tune Modes** — Natural and Hard Tune.
- **FX Characters** — Modern, Vintage (lazy glide), Robot (instant snap).
- **Harmony voice** — any interval from −24 to +24 semitones with its own mix.
- **Doubler** — +12-cent opposite-panned double for thickness.
- **Live feedback** — input note, target note, tuning meter (−100…+100 cents),
  correction-strength bar, spectrum display, in/out level meters.
- **6 built-in presets** — T-Pain Hard, Modern Pop, Natural Vox, Deep Voice
  Lock, Choir Stack, Cher 1998.
- **Resizable UI** — scales from half to double size, fits any monitor.

## Download

Grab the latest `VocalForge.vst3` from the
[**Releases**](../../releases) page, unzip it into:

```
C:\Program Files\Common Files\VST3\
```

and restart your DAW (Cubase, Reaper, FL Studio, Ableton, …).

## Building from source

Requirements: CMake ≥ 3.22, a C++17 compiler (MSVC / Visual Studio 2022
recommended). JUCE 8.0.4 and Signalsmith Stretch are fetched automatically.

```bash
cmake -B build
cmake --build build --config Release --target VocalForge_VST3
```

The plugin ends up in
`build/VocalForge_artefacts/Release/VST3/VocalForge.vst3`.

## License

MIT — see [LICENSE](LICENSE). Built with the
[JUCE](https://juce.com) framework and
[Signalsmith Stretch](https://github.com/Signalsmith-Audio/signalsmith-stretch).
