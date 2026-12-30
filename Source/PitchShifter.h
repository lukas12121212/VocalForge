#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_core/juce_core.h>

// Signalsmith's public header. The include path is set by the
// `signalsmith::stretch` CMake target. Recent versions of the repo moved the
// header into a signalsmith-stretch/ subfolder, so try both layouts.
#if __has_include(<signalsmith-stretch.h>)
  #include <signalsmith-stretch.h>
#elif __has_include(<signalsmith-stretch/signalsmith-stretch.h>)
  #include <signalsmith-stretch/signalsmith-stretch.h>
#else
  #error "signalsmith-stretch.h not found on the include path"
#endif

// Thin wrapper around Signalsmith Stretch so the rest of the processor talks
// to a stable interface. If you later swap the algorithm (e.g. WORLD), only
// this file changes.
//
// Signalsmith is a block-based phase-vocoder-class shifter. Unlike the old
// dual-delay-line shifter, it has no read-head wrap and therefore no sawtooth
// wobble. It does not preserve formants by default; use setFormantSemitones
// if you want that.
class PitchShifter
{
public:
    PitchShifter() = default;

    void prepare(double sampleRate, int maxBlockSize, int numChannels)
    {
        juce::ignoreUnused(maxBlockSize);
        const int ch = juce::jlimit(1, 2, numChannels);
        stretch.presetDefault(ch, static_cast<float>(sampleRate));
        stretch.setTransposeSemitones(0.0f);

        prepared = true;
        lastRatio = 1.0f;
    }

    // ratio > 1 = pitch up, ratio < 1 = pitch down. Applied to all channels.
    void setRatio(float ratio)
    {
        if (!prepared)
            return;

        ratio = juce::jlimit(0.5f, 2.0f, ratio);
        if (std::abs(ratio - lastRatio) < 1.0e-5f)
            return;

        lastRatio = ratio;
        const float semis = 12.0f * std::log2(ratio);
        stretch.setTransposeSemitones(semis);
    }

    // Optional formant compensation hook. Not available in Signalsmith 1.x,
    // so this is a no-op kept for interface stability.
    void setFormantCompensation(float formantSemitones, bool compensate)
    {
        juce::ignoreUnused(formantSemitones);
        juce::ignoreUnused(compensate);
    }

    // Process in place. buffer may be 1 or 2 channels; numSamples must match
    // buffer.getNumSamples(). Signalsmith 1.x reads its input while writing
    // its output, so we never pass the same memory as both: input is staged
    // in a scratch buffer, then the result is copied back.
    void process(juce::AudioBuffer<float>& buffer, int numSamples)
    {
        if (!prepared || numSamples <= 0)
            return;

        const int numCh = buffer.getNumChannels();

        if (procBuffer.getNumChannels() < numCh
            || procBuffer.getNumSamples() < numSamples)
        {
            procBuffer.setSize(numCh, numSamples, false, false, true);
            outBuffer.setSize(numCh, numSamples, false, false, true);
        }

        for (int c = 0; c < numCh; ++c)
            procBuffer.copyFrom(c, 0, buffer, c, 0, numSamples);

        if (numCh == 1)
        {
            float* in[1]  = { procBuffer.getWritePointer(0) };
            float* out[1] = { outBuffer.getWritePointer(0) };
            stretch.process(in, numSamples, out, numSamples);
        }
        else
        {
            float* in[2]  = { procBuffer.getWritePointer(0),
                              procBuffer.getWritePointer(1) };
            float* out[2] = { outBuffer.getWritePointer(0),
                              outBuffer.getWritePointer(1) };
            stretch.process(in, numSamples, out, numSamples);
        }

        for (int c = 0; c < numCh; ++c)
            buffer.copyFrom(c, 0, outBuffer, c, 0, numSamples);
    }

    // Reported latency in samples. Returns 0 if Signalsmith's accessor is
    // not available in the version you pulled.
    int getLatencySamples() const
    {
        if (!prepared)
            return 0;
        // Signalsmith 1.x reports analysis + synthesis latency separately.
        return static_cast<int>(stretch.inputLatency() + stretch.outputLatency());
    }

    bool isPrepared() const { return prepared; }

private:
    signalsmith::stretch::SignalsmithStretch<float> stretch;
    juce::AudioBuffer<float> procBuffer;
    juce::AudioBuffer<float> outBuffer;
    bool prepared = false;
    float lastRatio = 1.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PitchShifter)
};