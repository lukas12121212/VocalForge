#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>

#include <atomic>
#include <array>
#include <vector>

#include "PitchShifter.h"

class VocalForgeProcessor : public juce::AudioProcessor
{
public:
    VocalForgeProcessor();
    ~VocalForgeProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "VocalForge"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // 0 = normal, 1 = bypass, 2 = ratio 1.0, 3 = ratio 1.25,
    // 4 = ratio 0.8, 5 = pitch detection only.
    std::atomic<int> debugMode { 0 };

    // Detector vocal-range window (set from the editor / range preset).
    std::atomic<float> rangeMinHz { 55.0f };
    std::atomic<float> rangeMaxHz { 1200.0f };

    void setVocalRange(int presetIndex)
    {
        static constexpr float mins[]  = {  38.0f,  50.0f,  98.0f, 147.0f, 220.0f,  38.0f };
        static constexpr float maxs[]  = { 165.0f, 261.6f, 392.0f, 587.3f, 880.0f, 1300.0f };
        const int i = juce::jlimit(0, 5, presetIndex);
        rangeMinHz.store(mins[i]);
        rangeMaxHz.store(maxs[i]);
    }

    // Choice parameters return their selected INDEX.
    int paramChoice(const char* id) const;

    // Test-only access to the internal YIN detector.
    float testDetectYIN(const juce::AudioBuffer<float>& buf, int start, float& confOut);
    float testSnap(float hz, int key, int scale) const { return snapToScale(hz, key, scale); }
    bool traceOn = false;
    int traceCount = 0;

    // Values read by the editor.
    std::atomic<float> displayDetectedHz { 0.0f };
    std::atomic<float> displayTargetHz { 0.0f };
    std::atomic<float> displayConfidence { 0.0f };
    std::atomic<int> displayDetectedNote { -1 };
    std::atomic<int> displayTargetNote { -1 };
    std::atomic<float> displayRatio { 1.0f };
    std::atomic<float> displayRawRatio { 1.0f };
    std::atomic<bool> displayIsStable { false };
    std::atomic<int> displayStableFrames { 0 };
    std::atomic<float> displayInputPeak { 0.0f };
    std::atomic<float> displayOutputPeak { 0.0f };
    std::atomic<int> displayActiveGrains { 0 };
    std::atomic<int> displayGrainLen { 0 };
    std::atomic<int> displayHopLen { 0 };
    std::atomic<int> displayPhaseAlignOffset { 0 };
    std::atomic<float> displayAlignCorrelation { 0.0f };
    std::atomic<int> displayBlockSize { 0 };
    std::atomic<int> displayNumChannels { 0 };
    std::atomic<float> displaySampleRate { 0.0f };

    // Lock-free visual analyser data published by the audio thread.
    std::array<std::atomic<float>, 128> displaySpectrum {};

    // Live pitch gauge.
    std::atomic<float> displayPitchDeviationCents { 0.0f };
    std::atomic<float> displayCorrectionAmount { 0.0f };

private:
    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // Pitch detector: 3072 samples (resolves down to ~31 Hz at 48 kHz).
    static constexpr int yinBufferSize = 3072;
    std::vector<float> yinHistory;
    std::vector<float> yinWorkBuffer;
    std::vector<float> yinScratch;
    int yinHistoryWritePos = 0;

    static constexpr int trackerLen = 12;
    float trackerHistory[trackerLen] {};
    int trackerWriteIdx = 0;
    int trackerFilled = 0;
    float stableHz = 0.0f;
    float trackerDeviation = 0.0f;
    int stableFrames = 0;

    float lastDetectedHz = 0.0f;
    float lastConfidence = 0.0f;

    // Note-latch state for the correction engine (with hysteresis).
    int latchedNote = -1;
    int latchCandidate = -1;
    int latchCandidateFrames = 0;
    bool latchValid = false;
    float centreMidi = 0.0f;
    bool centreValid = false;
    int   centreStableFrames = 0;
    float centrePrevMidi = 0.0f;
    float thresholdCents_param = 4.0f;

    // Block-rate ratio smoother (the per-block value handed to the shifter).
    float ratioBlockSmooth = 1.0f;

    // Smoothed vibrato residual (fast pitch component), ~30 ms. Keeps the
    // per-frame detector jitter out of the ratio while still letting real
    // vibrato through at the rate Humanize asks for.
    float vibSmooth = 0.0f;
    bool  vibSmoothValid = false;

    // Signalsmith shifters. One per voice so their internal state does not
    // interfere. Lead is the corrected vocal; harmony and doubler are extra
    // voices derived from the same dry signal.
    PitchShifter pitchShifter;
    PitchShifter harmonyShifter;
    PitchShifter doublerShifter;

    // Reusable per-block scratch buffers so processBlock does no allocation.
    juce::AudioBuffer<float> dryBuffer;
    juce::AudioBuffer<float> wetBuffer;
    juce::AudioBuffer<float> harmBuffer;
    juce::AudioBuffer<float> dblBuffer;

    juce::dsp::FFT spectrumFFT { 9 }; // 512-point real-time spectrum
    std::array<float, 1024> spectrumData {};

    double currentSampleRate = 44100.0;
    int currentBlockSize = 512;
    float inPeakSmooth = 0.0f;
    float outPeakSmooth = 0.0f;

    float detectYIN(const float* data, int numSamples,
                    double sampleRate, float& confidenceOut);
    float snapToScale(float freqHz, int rootNote, int scaleType) const;
    float findMedian(const float* values, int n) const;
    void updateTracker(float detectedHz, float confidence);
    float computeTargetHz(float detectedHz, int key, int scale,
                          float correction, float humanize) const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VocalForgeProcessor)
};