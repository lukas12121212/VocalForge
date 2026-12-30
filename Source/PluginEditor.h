#pragma once

#include "PluginProcessor.h"

class VocalForgeEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VocalForgeEditor(VocalForgeProcessor&);
    ~VocalForgeEditor() override { setLookAndFeel(nullptr); }

    void paint(juce::Graphics&) override;
    void resized() override;

    // Retro-80s Waves-style custom knob look and feel.
    class RetroKnobLookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h,
                              float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                              juce::Slider&) override;
    };

private:
    // Waves-style knob behaviour: mouse-wheel adjust, Shift = ultra-fine drag.
    class Knob : public juce::Slider
    {
    public:
        Knob() { setWantsKeyboardFocus(true); }
        void mouseWheelMove(const juce::MouseEvent& e, const juce::MouseWheelDetails& wheel) override
        {
            const float dir = wheel.deltaY > 0.0f ? 1.0f : -1.0f;
            const float step = (e.mods.isShiftDown() ? 0.001f : 0.01f)
                               * (wheel.isReversed ? -dir : dir);
            setValue(getValue() + step * (getMaximum() - getMinimum()), juce::sendNotificationSync);
        }
    };

    RetroKnobLookAndFeel knobLookAndFeel;
    VocalForgeProcessor& processor;

    juce::Label titleLabel, versionLabel, subtitleLabel;
    juce::Label detectedLabel, targetLabel, confidenceLabel, ratioLabel, statusLabel;
    juce::Label correctionLabel, retuneLabel, humanizeLabel, mixLabel, outputLabel;
    juce::Label harmonyLabel, harmonyMixLabel, thresholdLabel;
    juce::Label rangeLabel, doublerLabel;
    juce::Label keyLabel, scaleLabel, modeLabel, fxLabel;

    Knob correctionSlider, retuneSlider, humanizeSlider, mixSlider, outputSlider;
    Knob harmonySlider, harmonyMixSlider, thresholdSlider;
    Knob doublerSlider;
    juce::ComboBox keyBox, scaleBox, modeBox, fxBox, rangeBox;
    juce::ToggleButton enabledButton { "PLUGIN ON" };

    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> correctionAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> retuneAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> humanizeAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> mixAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> outputAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> harmonyAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> harmonyMixAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> thresholdAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> keyAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> scaleAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> fxAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> rangeAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> doublerAtt;

    // Voice presets: sets several knobs at once.
    juce::ComboBox presetBox;
    juce::TextButton presetSaveButton { "SAVE" };
    void applyPreset(int index);
    int userPresetSlot = -1;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> enabledAtt;

    float dispInPeak = 0.0f, dispOutPeak = 0.0f;

    void setupSlider(juce::Slider&, const juce::String& parameter,
                     std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>&);
    void styleSlider(juce::Slider&);
    void styleLabel(juce::Label&, const juce::String&, bool accent = false);
    void styleCombo(juce::ComboBox&);
    void timerCallback() override;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VocalForgeEditor)
};
