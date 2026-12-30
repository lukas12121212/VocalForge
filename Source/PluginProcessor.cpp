#include "PluginProcessor.h"
#include "PluginEditor.h"

#include <cmath>
#include <algorithm>

namespace
{
    constexpr float kTwoPi = juce::MathConstants<float>::twoPi;
    constexpr float kMinRatio = 0.70f;
    constexpr float kMaxRatio = 1.40f;
    constexpr float kPitchConfidenceThreshold = 0.50f;
}

VocalForgeProcessor::VocalForgeProcessor()
    : AudioProcessor(BusesProperties()
        .withInput("Input", juce::AudioChannelSet::stereo(), true)
        .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMS", createLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout VocalForgeProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "snap", "Correction", 0.0f, 1.0f, 0.85f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "retune", "Retune Speed", juce::NormalisableRange<float>(1.0f, 400.0f, 0.1f, 0.45f), 35.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "humanize", "Humanize", 0.0f, 1.0f, 0.25f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "harmony", "Harmony", juce::NormalisableRange<float>(-24.0f, 24.0f, 1.0f), 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "harmonyMix", "Harmony Mix", 0.0f, 1.5f, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "threshold", "Threshold", juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 4.0f));
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "mode", "Tune Mode", juce::StringArray { "Natural", "Hard Tune" }, 0));
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "fx", "FX Character", juce::StringArray { "Modern", "Vintage", "Robot" }, 0));
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "range", "Vocal Range",
        juce::StringArray { "Deep (E1-E3)", "Low (A1-C4)", "Tenor (C3-G4)",
                            "Alto (G3-D5)", "Soprano (C4-A5)", "Wide" }, 3));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "doubler", "Doubler", 0.0f, 1.5f, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "mix", "Mix", 0.0f, 1.0f, 1.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        "output", "Output", -24.0f, 12.0f, 0.0f));

    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "key", "Key",
        juce::StringArray { "C", "C#", "D", "D#", "E", "F",
                            "F#", "G", "G#", "A", "A#", "B" }, 0));
    layout.add(std::make_unique<juce::AudioParameterChoice>(
        "scale", "Scale",
        juce::StringArray { "Chromatic", "Major", "Minor",
                            "Pentatonic", "Blues" }, 0));
    layout.add(std::make_unique<juce::AudioParameterBool>(
        "enabled", "Enabled", true));

    return layout;
}

void VocalForgeProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    currentBlockSize = juce::jmax(1, samplesPerBlock);

    yinHistory.assign(yinBufferSize, 0.0f);
    yinWorkBuffer.assign(yinBufferSize, 0.0f);
    yinScratch.assign(yinBufferSize / 2 + 2, 0.0f);
    yinHistoryWritePos = 0;

    for (int i = 0; i < trackerLen; ++i)
        trackerHistory[i] = 0.0f;

    trackerWriteIdx = 0;
    trackerFilled = 0;
    stableHz = 0.0f;
    trackerDeviation = 0.0f;
    stableFrames = 0;
    lastDetectedHz = 0.0f;
    lastConfidence = 0.0f;
    latchedNote = -1;
    latchCandidate = -1;
    latchCandidateFrames = 0;
    latchValid = false;
    centreMidi = 0.0f;
    centreValid = false;
    centreStableFrames = 0;
    centrePrevMidi = 0.0f;
    ratioBlockSmooth = 1.0f;
    vibSmooth = 0.0f;
    vibSmoothValid = false;
    thresholdCents_param = 4.0f;

    inPeakSmooth = 0.0f;
    outPeakSmooth = 0.0f;
    spectrumData.fill(0.0f);
    for (auto& bin : displaySpectrum) bin.store(0.0f);

    // Prepare the three Signalsmith shifters.
    pitchShifter.prepare(currentSampleRate, currentBlockSize, 2);
    harmonyShifter.prepare(currentSampleRate, currentBlockSize, 2);
    doublerShifter.prepare(currentSampleRate, currentBlockSize, 2);

    // Preallocate the scratch buffers used in processBlock (2 channels).
    dryBuffer.setSize(2, juce::jmax(1, currentBlockSize), false, true, true);
    wetBuffer.setSize(2, juce::jmax(1, currentBlockSize), false, true, true);
    harmBuffer.setSize(2, juce::jmax(1, currentBlockSize), false, true, true);
    dblBuffer.setSize(2, juce::jmax(1, currentBlockSize), false, true, true);

    displaySampleRate.store(static_cast<float>(currentSampleRate));
    displayDetectedHz.store(0.0f);
    displayTargetHz.store(0.0f);
    displayConfidence.store(0.0f);
    displayRatio.store(1.0f);
    displayRawRatio.store(1.0f);
    displayIsStable.store(false);
    displayStableFrames.store(0);

    // Report Signalsmith's own latency to the host.
    const int lat = pitchShifter.getLatencySamples();
    setLatencySamples(lat > 0 ? lat : 0);
}

bool VocalForgeProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto input = layouts.getMainInputChannelSet();
    const auto output = layouts.getMainOutputChannelSet();

    return input == juce::AudioChannelSet::stereo()
        && output == juce::AudioChannelSet::stereo();
}

float VocalForgeProcessor::detectYIN(const float* data, int numSamples,
                                     double sampleRate, float& confidenceOut)
{
    confidenceOut = 0.0f;

    const int halfSize = numSamples / 2;
    if (data == nullptr || halfSize < 64
        || static_cast<int>(yinScratch.size()) < halfSize)
        return 0.0f;

    double energy = 0.0;
    for (int i = 0; i < numSamples; ++i)
        energy += static_cast<double>(data[i]) * data[i];

    const float rms = static_cast<float>(
        std::sqrt(energy / static_cast<double>(numSamples)));

    if (!std::isfinite(rms) || rms < 1.0e-5f)
        return 0.0f;

    auto& yin = yinScratch;
    std::fill(yin.begin(), yin.begin() + halfSize, 0.0f);

    const double minF = rangeMinHz.load();
    const double maxF = rangeMaxHz.load();
    const int maxSafeTau = halfSize - 2;
    const int tauUpper = juce::jmin(static_cast<int>(sampleRate / minF), maxSafeTau);
    const int minTau = juce::jmax(2, static_cast<int>(sampleRate / maxF));
    const int maxTau = tauUpper;

    if (maxTau <= minTau)
        return 0.0f;

    for (int tau = 1; tau <= maxTau; ++tau)
    {
        double sum = 0.0;
        for (int i = 0; i < halfSize; ++i)
        {
            const float difference = data[i] - data[i + tau];
            sum += static_cast<double>(difference) * difference;
        }
        yin[tau] = static_cast<float>(sum);
    }

    yin[0] = 1.0f;
    double runningSum = 0.0;

    for (int tau = 1; tau <= maxTau; ++tau)
    {
        runningSum += yin[tau];
        if (runningSum <= 1.0e-20)
            return 0.0f;

        yin[tau] = static_cast<float>(
            static_cast<double>(yin[tau]) * tau / runningSum);
    }

    constexpr float threshold = 0.15f;
    int tauEstimate = -1;

    for (int tau = minTau; tau < maxTau; ++tau)
    {
        if (yin[tau] < threshold)
        {
            while (tau + 1 < maxTau && yin[tau + 1] < yin[tau])
                ++tau;

            tauEstimate = tau;
            break;
        }
    }

    if (tauEstimate < 0)
        return 0.0f;

    float betterTau = static_cast<float>(tauEstimate);

    if (tauEstimate > 0 && tauEstimate < maxTau)
    {
        const float s0 = yin[tauEstimate - 1];
        const float s1 = yin[tauEstimate];
        const float s2 = yin[tauEstimate + 1];
        const float denominator = 2.0f * (2.0f * s1 - s2 - s0);

        if (std::abs(denominator) > 1.0e-9f)
            betterTau += (s2 - s0) / denominator;
    }

    if (!std::isfinite(betterTau) || betterTau <= 0.0f)
        return 0.0f;

    confidenceOut = juce::jlimit(0.0f, 1.0f, 1.0f - yin[tauEstimate]);
    return static_cast<float>(sampleRate) / betterTau;
}

float VocalForgeProcessor::snapToScale(float freqHz, int rootNote,
                                       int scaleType) const
{
    if (freqHz <= 0.0f || !std::isfinite(freqHz))
        return 0.0f;

    static constexpr int major[]      = { 0, 2, 4, 5, 7, 9, 11 };
    static constexpr int minor[]      = { 0, 2, 3, 5, 7, 8, 10 };
    static constexpr int pentatonic[] = { 0, 2, 4, 7, 9 };
    static constexpr int blues[]      = { 0, 3, 5, 6, 7, 10 };

    const float midi = 69.0f + 12.0f * std::log2(freqHz / 440.0f);
    const int nearestMidi = static_cast<int>(std::round(midi));

    auto allowed = [&](int note) -> bool
    {
        const int pitchClass = ((note - rootNote) % 12 + 12) % 12;
        if (scaleType == 0) return true;
        if (scaleType == 1) return std::find(std::begin(major), std::end(major), pitchClass) != std::end(major);
        if (scaleType == 2) return std::find(std::begin(minor), std::end(minor), pitchClass) != std::end(minor);
        if (scaleType == 3) return std::find(std::begin(pentatonic), std::end(pentatonic), pitchClass) != std::end(pentatonic);
        if (scaleType == 4) return std::find(std::begin(blues), std::end(blues), pitchClass) != std::end(blues);
        return true;
    };

    int bestNote = nearestMidi;
    float bestDistance = 1000.0f;
    for (int candidate = nearestMidi - 6; candidate <= nearestMidi + 6; ++candidate)
    {
        if (!allowed(candidate)) continue;
        const float distance = std::abs(midi - static_cast<float>(candidate));
        if (distance < bestDistance)
        {
            bestDistance = distance;
            bestNote = candidate;
        }
    }

    return 440.0f * std::pow(2.0f, (static_cast<float>(bestNote) - 69.0f) / 12.0f);
}

float VocalForgeProcessor::findMedian(const float* values, int n) const
{
    if (n <= 0)
        return 0.0f;

    float sorted[trackerLen] {};

    const int count = juce::jlimit(0, trackerLen, n);
    for (int i = 0; i < count; ++i)
        sorted[i] = values[i];

    for (int i = 1; i < count; ++i)
    {
        const float value = sorted[i];
        int j = i - 1;

        while (j >= 0 && sorted[j] > value)
        {
            sorted[j + 1] = sorted[j];
            --j;
        }
        sorted[j + 1] = value;
    }

    return sorted[count / 2];
}

void VocalForgeProcessor::updateTracker(float detectedHz, float confidence)
{
        if (!std::isfinite(detectedHz) || confidence < kPitchConfidenceThreshold
        || detectedHz < 38.0f || detectedHz > 1300.0f)
    {
        if (stableFrames > 0) --stableFrames;
        return;
    }

    trackerHistory[trackerWriteIdx] = detectedHz;
    trackerWriteIdx = (trackerWriteIdx + 1) % trackerLen;
    trackerFilled = juce::jmin(trackerFilled + 1, trackerLen);

    const float median = trackerFilled >= 3
        ? findMedian(trackerHistory, trackerFilled) : detectedHz;
    if (median <= 0.0f || !std::isfinite(median)) return;

    const float deviation = std::abs(detectedHz - median) / median;
    trackerDeviation += (deviation - trackerDeviation) * 0.18f;
    stableHz = median;
    stableFrames = 10;
}

// Returns the target frequency. Also updates the shared latch and centre
// state, so it is not const in spirit (mutable state via const_cast).
float VocalForgeProcessor::computeTargetHz(float detectedHz, int key, int scale,
                                           float correction, float humanize) const
{
    if (detectedHz <= 0.0f || !std::isfinite(detectedHz))
        return 0.0f;

    auto* self = const_cast<VocalForgeProcessor*>(this);
    const float detectedMidi = 69.0f + 12.0f * std::log2(detectedHz / 440.0f);

    // ---- Slow note-centre first, so the latch uses it ----
    const float centreSmooth = std::exp(-1.0 / (0.08 * currentSampleRate));
    if (!self->centreValid)
    {
        self->centreMidi = detectedMidi;
        self->centreValid = true;
    }
    else
    {
        self->centreMidi += (detectedMidi - self->centreMidi) * (1.0f - centreSmooth);
    }

        // ---- Latch driven by the CENTRE, and only once the centre has settled ----
    // The first voiced frame of a phrase is often a consonant glitch or an
    // octave error. We refuse to latch until the centre has been stable for
    // at least 4 frames. After that the latch works as before.
    const int centreNote = static_cast<int>(std::lround(self->centreMidi));

    if (!self->latchValid)
    {
        const float drift = std::abs(self->centreMidi - self->centrePrevMidi);
        if (drift < 0.15f)      // < 15 cents movement since last frame
            ++self->centreStableFrames;
        else
            self->centreStableFrames = 0;

        self->centrePrevMidi = self->centreMidi;

        if (self->centreStableFrames >= 4)
        {
            self->latchedNote = centreNote;
            self->latchValid = true;
            self->latchCandidate = centreNote;
            self->latchCandidateFrames = 0;
        }
        // Still not latched: pass the vocal through cleanly while the
        // centre settles (the first ~40 ms of the phrase).
        if (!self->latchValid)
            return detectedHz;
    }
    else if (centreNote == self->latchedNote)
    {
        self->latchCandidateFrames = 0;
    }
    else if (centreNote == self->latchCandidate)
    {
        if (++self->latchCandidateFrames >= 7)
        {
            self->latchedNote = centreNote;
            self->latchCandidateFrames = 0;
        }
    }
    else
    {
        self->latchCandidate = centreNote;
        self->latchCandidateFrames = 1;
    }

    const float latchedMidi = static_cast<float>(latchedNote);
    const float snappedHz = snapToScale(
        440.0f * std::pow(2.0f, (latchedMidi - 69.0f) / 12.0f), key, scale);
    if (snappedHz <= 0.0f)
        return detectedHz;

    const float snappedMidi = 69.0f + 12.0f * std::log2(snappedHz / 440.0f);

    // Vibrato is the fast component only, capped at +-0.8 st.
    const float vibrato = juce::jlimit(-0.8f, 0.8f,
                                       detectedMidi - self->centreMidi);
    const float humanizeAmount = juce::jlimit(0.0f, 1.0f, humanize);
    const float expressiveTargetMidi = snappedMidi + vibrato * humanizeAmount;

    // Smooth, continuous dead-zone (smoothstep, no copysign step).
    const float rawCents = (detectedMidi - expressiveTargetMidi) * 100.0f;
    const float over = std::abs(rawCents) - thresholdCents_param;
    const float t = juce::jlimit(0.0f, 1.0f, over / 20.0f);
    const float smooth = t * t * (3.0f - 2.0f * t);
    const float pull = juce::jlimit(0.0f, 1.0f, correction) * smooth;

    if (self->traceOn && self->traceCount++ % 40 == 0)
        std::fprintf(stderr, "[tgt] det=%.3f centre=%.3f latched=%d snapped=%.3f vib=%.3f rawC=%.1f pull=%.2f\n",
                     detectedMidi, self->centreMidi, latchedNote, snappedMidi,
                     vibrato, rawCents, pull);

    const float correctedMidi = detectedMidi
        + (expressiveTargetMidi - detectedMidi) * pull;

    return 440.0f * std::pow(2.0f, (correctedMidi - 69.0f) / 12.0f);
}

void VocalForgeProcessor::processBlock(juce::AudioBuffer<float>& buffer,
                                       juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    if (numSamples <= 0 || numChannels <= 0)
        return;

    displayBlockSize.store(numSamples);
    displayNumChannels.store(numChannels);

    const bool enabled = apvts.getRawParameterValue("enabled")->load() > 0.5f;
    const int debug = debugMode.load();

    const float snap = apvts.getRawParameterValue("snap")->load();
    const float retuneMs = apvts.getRawParameterValue("retune")->load();
    const float humanize = apvts.getRawParameterValue("humanize")->load();
    thresholdCents_param = apvts.getRawParameterValue("threshold")->load();
    const int tuneMode = paramChoice("mode");
    const int fxC = paramChoice("fx");
    const float mix = apvts.getRawParameterValue("mix")->load();
    const float harmonyInterval = apvts.getRawParameterValue("harmony")->load();
    const float harmonyMix = apvts.getRawParameterValue("harmonyMix")->load();
    const float doubler = apvts.getRawParameterValue("doubler")->load();
    const int rangePreset = paramChoice("range");
    setVocalRange(rangePreset);
    const float outputGain = juce::Decibels::decibelsToGain(
        apvts.getRawParameterValue("output")->load());
    const int key = paramChoice("key");
    const int scale = paramChoice("scale");

        // If the previous block ended silent, reset everything so each playback
    // and each phrase is deterministic regardless of the last one.
    if (lastConfidence < 0.20f && lastDetectedHz <= 0.0f)
    {
        latchValid = false;
        latchCandidate = -1;
        latchCandidateFrames = 0;
        latchedNote = -1;
        centreValid = false;
        centreStableFrames = 0;
        centrePrevMidi = 0.0f;
        vibSmoothValid = false;
    }

    // ---- Capture input and keep the YIN history ----
    float inputPeak = 0.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        const float left = buffer.getSample(0, i);
        const float right = numChannels > 1 ? buffer.getSample(1, i) : left;
        inputPeak = juce::jmax(inputPeak, std::abs(left), std::abs(right));

        yinHistory[yinHistoryWritePos] = 0.5f * (left + right);
        yinHistoryWritePos = (yinHistoryWritePos + 1) % yinBufferSize;
    }

    int source = yinHistoryWritePos;
    for (int i = 0; i < yinBufferSize; ++i)
    {
        yinWorkBuffer[i] = yinHistory[source];
        source = (source + 1) % yinBufferSize;
    }

    // ---- Spectrum (visual only) ----
    spectrumData.fill(0.0f);
    for (int i = 0; i < 512; ++i)
    {
        const float window = 0.5f - 0.5f * std::cos(
            juce::MathConstants<float>::twoPi * static_cast<float>(i) / 511.0f);
        spectrumData[static_cast<size_t>(i)] = yinWorkBuffer[1536 + i] * window;
    }
    spectrumFFT.performFrequencyOnlyForwardTransform(spectrumData.data());
    float spectrumMax = 1.0e-8f;
    for (int i = 1; i < 128; ++i)
        spectrumMax = juce::jmax(spectrumMax, spectrumData[static_cast<size_t>(i)]);
    for (int i = 0; i < 128; ++i)
    {
        const float magnitude = spectrumData[static_cast<size_t>(i)] / spectrumMax;
        const float displayValue = juce::jlimit(0.0f, 1.0f,
            std::sqrt(juce::jmax(0.0f, magnitude)));
        displaySpectrum[static_cast<size_t>(i)].store(displayValue);
    }

    // ---- Pitch detection ----
    float confidence = 0.0f;
    const float detectedHz = detectYIN(yinWorkBuffer.data(), yinBufferSize,
                                       currentSampleRate, confidence);

    updateTracker(detectedHz, confidence);

    if (confidence >= kPitchConfidenceThreshold
        && detectedHz >= 38.0f && detectedHz <= 1300.0f)
    {
        lastDetectedHz = detectedHz;
        lastConfidence = confidence;
    }
        else
    {
        lastConfidence *= 0.72f;
        if (lastConfidence < 0.20f)
        {
            lastConfidence = 0.0f;
            lastDetectedHz = 0.0f;
            // Reset the full latch state on any voicing loss so every
            // playback and every phrase starts from the same clean state.
            latchValid = false;
            latchCandidate = -1;
            latchCandidateFrames = 0;
            latchedNote = -1;
            centreValid = false;
            centreStableFrames = 0;
            centrePrevMidi = 0.0f;
            vibSmoothValid = false;
        }
    }

    // ---- Target pitch ----
    float targetHz = lastDetectedHz;
    if (lastDetectedHz > 0.0f && lastConfidence >= kPitchConfidenceThreshold)
    {
        targetHz = computeTargetHz(lastDetectedHz, key, scale, snap, humanize);
        if (targetHz <= 0.0f) targetHz = lastDetectedHz;
    }

        // ---- Ratio = corrected target / detected pitch ----
    // computeTargetHz already contains EVERY knob (latched scale note,
    // Correction pull, Threshold dead-zone, Humanize vibrato layering) and
    // all of its inputs are smoothed (80 ms centre, latched note, ~30 ms
    // vibrato), so the ratio it implies is smooth by construction. Dividing
    // by the detected pitch makes the shifter remove exactly the error the
    // meter shows - no more, no less. The block smoother below removes any
    // residual frame-to-frame detector jitter.
    float rawRatio = 1.0f;
    if (lastDetectedHz > 0.0f && targetHz > 0.0f
        && lastConfidence >= kPitchConfidenceThreshold)
    {
        // Ratio = corrected target / detected pitch. The target already
        // contains every knob (latched scale note, Correction pull,
        // Threshold dead-zone, Humanize vibrato), and its inputs are all
        // smoothed (80 ms centre, hysteresis latch), so the ratio is smooth
        // by construction; the block smoother below removes the residual
        // frame-to-frame detector jitter.
        rawRatio = targetHz / lastDetectedHz;
    }
    rawRatio = juce::jlimit(kMinRatio, kMaxRatio, rawRatio);

    float requestedRatio = rawRatio;
    if (debug == 2) requestedRatio = 1.0f;
    if (debug == 3) requestedRatio = 1.25f;
    if (debug == 4) requestedRatio = 0.80f;
    if (debug == 1 || debug == 5 || !enabled) requestedRatio = 1.0f;

    displayDetectedHz.store(lastDetectedHz);
    displayTargetHz.store(targetHz);
    displayConfidence.store(lastConfidence);
    displayRawRatio.store(rawRatio);
    displayRatio.store(requestedRatio);
    displayIsStable.store(stableFrames > 0);
    displayStableFrames.store(stableFrames);

    if (lastDetectedHz > 0.0f && std::isfinite(lastDetectedHz))
    {
        const int detectedNote = static_cast<int>(std::round(
            69.0f + 12.0f * std::log2(lastDetectedHz / 440.0f)));
        const float noteTargetHz = targetHz > 0.0f ? targetHz : lastDetectedHz;
        const int targetNote = static_cast<int>(std::round(
            69.0f + 12.0f * std::log2(noteTargetHz / 440.0f)));

        displayDetectedNote.store(detectedNote);
        displayTargetNote.store(targetNote);

        const float devCents = 1200.0f * std::log2(lastDetectedHz / noteTargetHz);
        displayPitchDeviationCents.store(juce::jlimit(-100.0f, 100.0f, devCents));
        displayCorrectionAmount.store(juce::jlimit(0.0f, 1.0f,
            std::abs(devCents) / 50.0f));
    }

    inPeakSmooth = juce::jmax(inputPeak, inPeakSmooth * 0.90f);
    displayInputPeak.store(inPeakSmooth);

    // ---- Bypass / detection-only path ----
    if (!enabled || debug == 1 || debug == 5)
    {
        displayOutputPeak.store(inputPeak);
        displayActiveGrains.store(0);
        displayGrainLen.store(0);
        displayHopLen.store(0);
        displayPhaseAlignOffset.store(0);
        displayAlignCorrelation.store(0.0f);
        return;
    }

    // ---- Block-rate ratio smoother ----
    // Two things keep this from sounding like a flanger:
    // 1. DEADBAND - the shifter only gets a new ratio when the requested one
    //    differs by more than ~1.5 cents. Micro-renders of the phase vocoder
    //    at slightly different ratios are what produce the chorus/flange
    //    wash; holding one ratio per note = clean autotune lock.
    // 2. The smoothing time constant is the retune speed, so note changes
    //    glide over that time and held notes stay perfectly still.
    const float modeSpeedFactor = (tuneMode == 1) ? 0.20f : 1.0f;
    const float fxFactor = (fxC == 1) ? 2.0f : (fxC == 2) ? 0.15f : 1.0f;
    const float effectiveRetuneMs = juce::jlimit(1.0f, 400.0f,
        retuneMs * modeSpeedFactor * fxFactor);

    const float ratioDeltaCents = 1200.0f
        * std::log2(requestedRatio / ratioBlockSmooth);
    if (std::abs(ratioDeltaCents) > 1.5f)
    {
        const float blockSmoothCoeff = 1.0f - std::exp(
            -static_cast<float>(numSamples)
            / ((effectiveRetuneMs * 0.001f) * static_cast<float>(currentSampleRate)));
        ratioBlockSmooth += (requestedRatio - ratioBlockSmooth) * blockSmoothCoeff;
    }
    // Fast-return: if the note has clearly moved (>= 25 cents), snap the
    // smoother directly so it never lags a whole new note behind.
    if (std::abs(ratioDeltaCents) > 25.0f)
        ratioBlockSmooth = requestedRatio;
    ratioBlockSmooth = juce::jlimit(kMinRatio, kMaxRatio, ratioBlockSmooth);

    // ---- Copy dry signal into the scratch buffer ----
    // Make sure the scratch buffers match this block's channel/sample size.
    const int ch = juce::jmin(2, numChannels);
    if (dryBuffer.getNumChannels() < ch || dryBuffer.getNumSamples() < numSamples)
    {
        dryBuffer.setSize(ch, numSamples, false, true, true);
        wetBuffer.setSize(ch, numSamples, false, true, true);
        harmBuffer.setSize(ch, numSamples, false, true, true);
        dblBuffer.setSize(ch, numSamples, false, true, true);
    }

    for (int c = 0; c < ch; ++c)
    {
        dryBuffer.copyFrom(c, 0, buffer, c, 0, numSamples);
        wetBuffer.copyFrom(c, 0, buffer, c, 0, numSamples);
    }

    // ---- Lead pitch shift ----
    pitchShifter.setRatio(ratioBlockSmooth);
    pitchShifter.process(wetBuffer, numSamples);

    // ---- Harmony voice (separate shifter so its state does not interfere) ----
    const bool harmonyActive = harmonyMix > 0.001f && std::abs(harmonyInterval) > 0.01f;
    if (harmonyActive)
    {
        for (int c = 0; c < ch; ++c)
            harmBuffer.copyFrom(c, 0, buffer, c, 0, numSamples);
        harmonyShifter.setRatio(std::pow(2.0f, harmonyInterval / 12.0f));
        harmonyShifter.process(harmBuffer, numSamples);
    }

    // ---- Doubler (+12 cents, opposite-panned) ----
    const bool doublerActive = doubler > 0.001f;
    if (doublerActive)
    {
        for (int c = 0; c < ch; ++c)
            dblBuffer.copyFrom(c, 0, buffer, c, 0, numSamples);
        doublerShifter.setRatio(std::pow(2.0f, 12.0f / 1200.0f));
        doublerShifter.process(dblBuffer, numSamples);
    }

    // ---- Sum the voices, mix, output gain, soft-clip ----
    // Headroom management: the lead gets progressively ducked as harmony /
    // doubler voices come up, so the total sum never hard-clips the lead.
    // Without this, raising HARMONY MIX just squashes everything (the lead
    // and the harmony land in the same soft-clipper at full level).
    const float extraVoices = harmonyMix + doubler * 0.6f;
    const float leadDuck = 1.0f / (1.0f + extraVoices * 0.7f);

    float outputPeak = 0.0f;
    auto softClip = [](float v)
    {
        return v / (1.0f + std::abs(v)) * 1.15f;
    };

    for (int c = 0; c < ch; ++c)
    {
        const float* dry = dryBuffer.getReadPointer(c);
        const float* wet = wetBuffer.getReadPointer(c);
        float* out = buffer.getWritePointer(c);

        for (int i = 0; i < numSamples; ++i)
        {
            const float mixed = (dry[i] + (wet[i] - dry[i]) * mix) * leadDuck;
            float voice = mixed;

            if (harmonyActive)
                voice += harmBuffer.getSample(c, i) * harmonyMix * 0.75f;

            if (doublerActive)
            {
                const int srcCh = (ch > 1) ? (1 - c) : 0;
                voice += dblBuffer.getSample(srcCh, i) * doubler * 0.6f;
            }

            voice *= outputGain;
            const float clipped = softClip(voice);
            out[i] = clipped;
            outputPeak = juce::jmax(outputPeak, std::abs(clipped));
        }
    }

    outPeakSmooth = juce::jmax(outputPeak, outPeakSmooth * 0.90f);
    displayOutputPeak.store(outPeakSmooth);

    displayActiveGrains.store(0);
    displayGrainLen.store(0);
    displayHopLen.store(0);
    displayPhaseAlignOffset.store(0);
    displayAlignCorrelation.store(0.0f);
}

juce::AudioProcessorEditor* VocalForgeProcessor::createEditor()
{
    return new VocalForgeEditor(*this);
}

void VocalForgeProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    const auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void VocalForgeProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xmlState(
        getXmlFromBinary(data, sizeInBytes));

    if (xmlState && xmlState->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xmlState));
}

int VocalForgeProcessor::paramChoice(const char* id) const
{
    if (auto* cp = dynamic_cast<juce::AudioParameterChoice*>(
            apvts.getParameter(id)))
        return cp->getIndex();
    return 0;
}

float VocalForgeProcessor::testDetectYIN(const juce::AudioBuffer<float>& buf,
                                         int start, float& confOut)
{
    confOut = 0.0f;
    const int n = juce::jmin(yinBufferSize, buf.getNumSamples() - start);
    if (n < yinBufferSize) return 0.0f;
    std::vector<float> win((size_t) yinBufferSize);
    for (int i = 0; i < n; ++i)
        win[(size_t) i] = buf.getSample(0, start + i);
    return detectYIN(win.data(), yinBufferSize, 48000.0, confOut);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VocalForgeProcessor();
}