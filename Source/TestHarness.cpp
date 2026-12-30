// Offline test harness: runs the real VocalForgeProcessor on a detuned
// harmonic-rich tone and measures input/output pitch with the same YIN
// detector the plugin uses, so tuning behaviour can be verified without a DAW.

#include "PluginProcessor.h"
#include <cmath>
#include <cstdio>
#include <string>

namespace
{
    constexpr double sr = 48000.0;

    // Harmonic-rich "vocal" tone (saw + formant-ish harmonics).
    float vocalSample(double phase, double freq)
    {
        float v = 0.0f;
        for (int h = 1; h <= 8; ++h)
            v += static_cast<float>(
                std::sin(juce::MathConstants<double>::twoPi * phase * h) / h);
        juce::ignoreUnused(freq);
        return v * 0.25f;
    }

    // Zero-crossing-free measure: use the plugin's own YIN detector.
    float measureHz(const juce::AudioBuffer<float> &buf, int start, int len)
    {
        static VocalForgeProcessor probe;
        probe.prepareToPlay(sr, 512);
        float conf = 0.0f;
        juce::ignoreUnused(len);
        return probe.testDetectYIN(buf, start, conf);
    }

    void runScenario(const char *name, float correction, float retuneMs,
                     float humanize, double inputHz, int keyIndex, int scaleIndex,
                     bool steadyTone = false)
    {
        VocalForgeProcessor p;
        p.prepareToPlay(sr, 512);

        auto set = [&](const char *id, float v)
        {
            auto *f = p.apvts.getParameter(id);
            f->setValueNotifyingHost(f->convertTo0to1(v));
        };
        set("snap", correction);
        set("retune", retuneMs);
        set("humanize", humanize);
        set("mix", 1.0f);
        set("output", 0.0f);
        p.traceOn = steadyTone;
        auto setChoice = [&](const char* id, int idx)
        { if (auto* cp = dynamic_cast<juce::AudioParameterChoice*>(p.apvts.getParameter(id)))
            cp->setValueNotifyingHost(cp->convertTo0to1((float) idx)); };
        setChoice("key", keyIndex);
        setChoice("scale", scaleIndex);
        setChoice("range", 3); // Alto window covers the test tones

        // 4 seconds of audio: 1 s steady input tone, then glide input so the
        // tracker must follow a moving voice.
        const int total = static_cast<int>(4.0 * sr);
        juce::AudioBuffer<float> in(2, total), out(2, total);
        in.clear();

        double phase = 0.0;
        for (int i = 0; i < total; ++i)
        {
            const double t = i / sr;
            // Steady 0.3 semitone-flat C4 (255.5 Hz), then a slow wobble of
            // +-0.4 semitone around it (like real singing).
            double hz = inputHz;
            if (!steadyTone && t > 2.0)
                hz *= std::pow(2.0, 0.4 * std::sin((t - 2.0) * 5.0) / 12.0);
            phase += hz / sr;
            if (phase >= 1.0)
                phase -= 1.0;
            const float s = vocalSample(phase, hz);
            in.setSample(0, i, s);
            in.setSample(1, i, s);
        }

        // Process in 512-sample blocks (skip 1 s for latency/retune settling).
        for (int pos = 0; pos < total; pos += 512)
        {
            juce::HeapBlock<float *> chans;
            float *raw[2] = { out.getWritePointer(0, pos), out.getWritePointer(1, pos) };
            juce::AudioBuffer<float> block(raw, 2, 512);
            block.copyFrom(0, 0, in, 0, pos, 512);
            block.copyFrom(1, 0, in, 1, pos, 512);
            juce::MidiBuffer midi;
            p.processBlock(block, midi);
        }

        const int skip = static_cast<int>(2.2 * sr);
        const float inHz = measureHz(in, skip, total - skip);
        const float outHz = measureHz(out, skip, total - skip);

        const double targetHz = 261.63; // C4, key = C
        auto cents = [targetHz](double hz)
        {
            return 1200.0 * std::log2(hz / targetHz);
        };

        std::printf("%-34s in %7.1f Hz (%+6.1f cents)  ->  out %7.1f Hz (%+6.1f cents)  ratio %.4f target %.1f Hz\n",
                    name, inHz, cents(inHz), outHz, cents(outHz), p.displayRatio.load(), p.displayTargetHz.load());
    }
}

int main()
{
    std::printf("Target: C4 = 261.63 Hz. Input is 0.3 semitone flat (257.1 Hz) + vibrato.\n\n");

    runScenario("Correction 0% (should stay flat)", 0.0f, 35.0f, 0.25f, 257.1, 0, 1);
    runScenario("Natural 85%/35ms (default)", 0.85f, 35.0f, 0.25f, 257.1, 0, 1);
    runScenario("Hard 100%/5ms/0% hum", 1.0f, 5.0f, 0.0f, 257.1, 0, 1);
    runScenario("Hard 100%/35ms", 1.0f, 35.0f, 0.0f, 257.1, 0, 1);
    runScenario("Gentle 50%/80ms/70% hum", 0.5f, 80.0f, 0.7f, 257.1, 0, 1);
    runScenario("Hard 100%/5ms steady tone", 1.0f, 5.0f, 0.0f, 257.1, 0, 1, true);
    // Deep voice test: 98 Hz (G2), -35 cents flat, Deep range preset.
    {
        VocalForgeProcessor p;
        p.prepareToPlay(sr, 512);
        p.setVocalRange(0); // Deep (E1-E3)
        // Detector sanity: measure the raw input with the same range.
        const int diagN = static_cast<int>(1.0 * sr);
        juce::AudioBuffer<float> diag(2, diagN);
        double dp = 0.0;
        for (int i = 0; i < diagN; ++i)
        {
            dp += 95.0 / sr; if (dp >= 1.0) dp -= 1.0;
            diag.setSample(0, i, vocalSample(dp, 95.0));
        }
        float dc = 0.0f;
        const float dHz = p.testDetectYIN(diag, diagN - 2048, dc);
        std::printf("[diag] detector on raw 95.0 Hz input: %.1f Hz conf %.2f\n", dHz, dc);
        const float snapped = p.testSnap(95.0f, 10, 1); // key G(10), Major(1)
        std::printf("[diag] snapToScale(95.0, G major) = %.1f Hz (expect 98.0)\n", snapped);
        auto set = [&](const char *id, float v)
        { auto *f = p.apvts.getParameter(id); f->setValueNotifyingHost(f->convertTo0to1(v)); };
        set("snap", 1.0f); set("retune", 5.0f); set("humanize", 0.0f);
        set("mix", 1.0f); set("output", 0.0f);
        set("range", 0.0f); // Deep (E1-E3) window
        auto setChoiceParam = [&](const char *id, int idx)
        { if (auto *cp = dynamic_cast<juce::AudioParameterChoice*>(p.apvts.getParameter(id)))
            cp->setValueNotifyingHost(cp->convertTo0to1((float) idx)); };
        setChoiceParam("key", 10); // G
        setChoiceParam("scale", 1); // Major

        const int total = static_cast<int>(3.0 * sr);
        juce::AudioBuffer<float> out(2, total);
        double phase = 0.0;
        for (int pos = 0; pos < total; pos += 512)
        {
            float *raw[2] = { out.getWritePointer(0, pos), out.getWritePointer(1, pos) };
            juce::AudioBuffer<float> block(raw, 2, 512);
            for (int i = 0; i < 512; ++i)
            {
                phase += 95.0 / sr; // G2 minus 53 cents
                if (phase >= 1.0) phase -= 1.0;
                const float s = vocalSample(phase, 95.0);
                block.setSample(0, i, s); block.setSample(1, i, s);
            }
            juce::MidiBuffer midi;
            p.processBlock(block, midi);
        }
        const int skip = static_cast<int>(1.5 * sr);
        const float outHz = measureHz(out, skip, total - skip);
        std::printf("Deep voice 98->G2 (95.0 Hz, -53c):  out %7.1f Hz  (target 98.0 Hz)  reported %.4f\n",
                    outHz, p.displayRatio.load());
    }

    runScenario("Hard tune, wrong input far off", 1.0f, 5.0f, 0.0f, 246.9, 0, 1); // B3 -> C4

    // Engine self-test: force ratio 1.25 (up a major third). If the shifter
    // works, output should be ~327 Hz.
    {
        VocalForgeProcessor p;
        p.prepareToPlay(sr, 512);
        p.debugMode.store(3); // forced 1.25x, no pitch detection involved

        const int total = static_cast<int>(3.0 * sr);
        juce::AudioBuffer<float> out(2, total);
        double phase = 0.0;
        for (int pos = 0; pos < total; pos += 512)
        {
            float *raw[2] = { out.getWritePointer(0, pos), out.getWritePointer(1, pos) };
            juce::AudioBuffer<float> block(raw, 2, 512);
            for (int i = 0; i < 512; ++i)
            {
                phase += 261.63 / sr;
                if (phase >= 1.0) phase -= 1.0;
                const float s = vocalSample(phase, 261.63);
                block.setSample(0, i, s);
                block.setSample(1, i, s);
            }
            juce::MidiBuffer midi;
            p.processBlock(block, midi);
        }
        const int skip = static_cast<int>(1.5 * sr);
        const float outHz = measureHz(out, skip, total - skip);
        std::printf("\nShifter self-test (forced 1.25x):  out %7.1f Hz  (expected ~327.0 Hz)  reported ratio %.4f\n",
                    outHz, p.displayRatio.load());
    }
    return 0;
}
