VOCALFORGE V5 SOURCE

Files:
  PluginProcessor.h
  PluginProcessor.cpp
  PluginEditor.h
  PluginEditor.cpp

V5 changes:
- Pitch correction engages on confident voiced frames instead of waiting for a long stability lock.
- Correction amount remains active in both Natural and Hard Tune modes.
- Humanize now has an audible influence in both modes.
- Hard Tune remains fast but the Retune Speed control still has an effect.
- Added a live 512-point spectrum display in the editor.
- Added parameter values to the debug report so control-to-DSP changes can be verified.
- Kept the existing parameter IDs to preserve saved sessions and automation.

IMPORTANT:
These source files have not been compiled against your local JUCE version/project. The pitch shifter is still the existing dual-delay time-domain shifter, not a phase-vocoder/PSOLA-quality engine. The spectrum display is a visual analyser, not a claim of FabFilter-level DSP quality.

Install:
1. Back up your project.
2. Replace all four source files together.
3. Rebuild the VST3 in your existing JUCE/Visual Studio project.
4. In Cubase, rescan plugins/restart Cubase and create a fresh VocalForge instance.
5. Test with an isolated vocal track. Set Key and Scale correctly, Enabled on, Debug Mode 0.
6. Try Correction 100%, Retune 5-15 ms, Humanize 0%, Mix 100% to confirm strong correction.

If the build fails, send the complete first compiler error and your JUCE version.
