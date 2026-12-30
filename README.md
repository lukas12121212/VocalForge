# VocalForge VST

**Real-time vocal pitch correction (autotune) plugin — VST3 for Windows.**

VocalForge listens to a monophonic vocal and pulls it onto the notes of the
scale you choose, in real time, with a vintage valve-amp style interface.

![VocalForge](VocalForge1.jpg)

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


## Demo

[![Watch the VocalForge Demo Video](https://img.youtube.com/vi/_t96_hBZgG4/hqdefault.jpg)](https://youtu.be/_t96_hBZgG4)

▶️ **[CLICK HERE TO WATCH THE DEMO VIDEO](https://youtu.be/_t96_hBZgG4)**

## Download

Get the latest beta from **Gumroad**:
**https://kaligulaking.gumroad.com/l/vocalforge**

The Gumroad ZIP contains the prebuilt `VocalForge.vst3`, a `README.txt` with
install instructions, and third-party licence notices. No build tools needed.

### Manual install (from the Gumroad ZIP)

1. Close your DAW (Cubase, Reaper, FL Studio, Ableton, etc.)
2. Extract `VocalForge.vst3` from the ZIP
3. Copy the `VocalForge.vst3` folder into:
   ```
   C:\Program Files\Common Files\VST3\
   ```
4. Start your DAW, rescan plugins, and load VocalForge on a vocal track

## Building from source

If you prefer to build it yourself, the source is right here on GitHub.

Requirements: CMake ≥ 3.22, a C++17 compiler (MSVC / Visual Studio 2022
recommended). JUCE 8.0.4 and Signalsmith Stretch are fetched automatically.

```bash
cmake -B build
cmake --build build --config Release --target VocalForge_VST3
```

The plugin ends up in:
```
build/VocalForge_artefacts/Release/VST3/VocalForge.vst3
```

Or on Windows, run `.\deploy.ps1` from the repo root — it configures (first
run), builds, and copies the VST3 into `C:\Program Files\Common Files\VST3\`.

## License

VocalForge source code is **MIT** — see [LICENSE](LICENSE).

The distributed binary is built with [JUCE](https://juce.com) (dual-licensed
AGPLv3 / commercial) and distributed under **AGPLv3** — full notice in
`LICENSES/JUCE.txt` inside the release ZIP. Built with
[Signalsmith Stretch](https://github.com/Signalsmith-Audio/signalsmith-stretch)
(MIT).



![VocalForge Screenshot](VocalForge-Screenshot.png)


## Support

VocalForge is free to download (pay-what-you-want on [Gumroad](https://kaligulaking.gumroad.com/l/vocalforge)).

If you find it useful and want to support development:
- **Name a fair price** at Gumroad checkout (€0 is fine — download free!)
- ☕ [Buy me a coffee](https://buymeacoffee.com/lukassimunf)
