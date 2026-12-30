#include "PluginEditor.h"

namespace
{
    const juce::Colour bgTop       (0xff1d1812);   // warm dark brown
    const juce::Colour bgBottom    (0xff0d0a07);
    const juce::Colour panel       (0xff171208);
    const juce::Colour panelEdge   (0xff5a4a2a);   // brass edge
    const juce::Colour cyan        (0xffe8c87a);   // warm gold (kept name to avoid wide refactor)
    const juce::Colour orange      (0xffffad55);
    const juce::Colour green       (0xffa8d890);
    const juce::Colour text        (0xfff5ead0);   // cream text
    const juce::Colour muted       (0xffa89a7d);
        constexpr const char* buildTag = "VocalForge 1.0";
}

//==============================================================================
// Classic amp / Waves-compressor style rotary knob.
void VocalForgeEditor::RetroKnobLookAndFeel::drawRotarySlider(juce::Graphics& g,
    int x, int y, int w, int h, float sliderPos,
    float rotaryStartAngle, float rotaryEndAngle, juce::Slider&)
{
    auto bounds = juce::Rectangle<float>((float)x, (float)y, (float)w, (float)h).reduced(4.0f);
    const float diameter = juce::jmin(bounds.getWidth(), bounds.getHeight());
    const juce::Rectangle<float> body(bounds.getCentreX() - diameter * 0.5f,
                                      bounds.getCentreY() - diameter * 0.5f,
                                      diameter, diameter);
    const float radius = body.getWidth() * 0.5f;
    const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

    // --- Track arc: cream-tinted, matches the amp look ---
    juce::Path track;
    track.addArc(body.getX(), body.getY(), body.getWidth(), body.getHeight(),
                 rotaryStartAngle, rotaryEndAngle, true);
    g.setColour(juce::Colour(0xff3a3226));
    g.strokePath(track, juce::PathStrokeType(3.5f, juce::PathStrokeType::curved,
                                             juce::PathStrokeType::rounded));

    if (sliderPos > 0.001f)
    {
        juce::Path value;
        value.addArc(body.getX(), body.getY(), body.getWidth(), body.getHeight(),
                     rotaryStartAngle, angle, true);
        g.setColour(juce::Colour(0xffe8c87a)); // warm gold
        g.strokePath(value, juce::PathStrokeType(3.5f, juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));
    }

    // --- Knob body: vintage amp style - cream face, dark skirt, gold notch.
    // Outer dark skirt ring.
    g.setColour(juce::Colour(0xff14100c));
    g.fillEllipse(body);
    // Cream inner cap.
    const float capR = radius * 0.72f;
    juce::Rectangle<float> cap(radius - capR, radius - capR, capR * 2.0f, capR * 2.0f);
    cap.setCentre(body.getCentre());
    juce::ColourGradient cream(juce::Colour(0xfff3e6c4), body.getCentreX(),
                               body.getY() + radius * 0.35f,
                               juce::Colour(0xffc9a86a), body.getCentreX(),
                               body.getBottom(), false);
    g.setGradientFill(cream);
    g.fillEllipse(cap);
    g.setColour(juce::Colour(0xff4a3413).withAlpha(0.7f));
    g.drawEllipse(cap, 1.2f);

    // Gold value notch with dark shadow.
    juce::Point<float> tip(body.getCentreX() + std::sin(angle) * (capR - 4.0f),
                           body.getCentreY() - std::cos(angle) * (capR - 4.0f));
    juce::Point<float> hub(body.getCentreX() + std::sin(angle) * capR * 0.2f,
                           body.getCentreY() - std::cos(angle) * capR * 0.2f);
    g.setColour(juce::Colours::black.withAlpha(0.4f));
    g.drawLine({ hub.getX() + 1.3f, hub.getY() + 1.3f, tip.getX() + 1.3f, tip.getY() + 1.3f }, 2.6f);
    g.setColour(juce::Colour(0xff8a5a1c));
    g.drawLine({ hub, tip }, 2.6f);

    // Skirt tick at the current angle (pointer on the dark ring, like old
    // valve amps had).
    juce::Point<float> tickOut(body.getCentreX() + std::sin(angle) * (radius - 1.0f),
                               body.getCentreY() - std::cos(angle) * (radius - 1.0f));
    juce::Point<float> tickIn(body.getCentreX() + std::sin(angle) * (capR + 1.0f),
                              body.getCentreY() - std::cos(angle) * (capR + 1.0f));
    g.setColour(juce::Colour(0xffe8d9a8));
    g.drawLine({ tickIn, tickOut }, 2.0f);
}

//==============================================================================
VocalForgeEditor::VocalForgeEditor(VocalForgeProcessor& p)
    : AudioProcessorEditor(&p), processor(p)
{
    setSize(900, 940);
    setResizable(true, true);              // user-draggable corner resize
    setResizeLimits(450, 470, 1800, 1880); // down to half size, up to double
    getConstrainer()->setFixedAspectRatio(900.0 / 940.0);
    setLookAndFeel(&knobLookAndFeel);

    styleLabel(titleLabel, "VOCALFORGE", true);
    titleLabel.setFont(juce::Font(juce::FontOptions(30.0f).withStyle("Bold")));
    addAndMakeVisible(titleLabel);
    styleLabel(versionLabel, juce::String("VERSION ") + buildTag);
    versionLabel.setFont(juce::Font(juce::FontOptions(10.0f).withStyle("Bold")));
    versionLabel.setColour(juce::Label::textColourId, orange);
    addAndMakeVisible(versionLabel);
    styleLabel(subtitleLabel, "REAL-TIME MONOPHONIC VOCAL PITCH CORRECTION");
    subtitleLabel.setColour(juce::Label::textColourId, muted);
    addAndMakeVisible(subtitleLabel);

    setupSlider(correctionSlider, "snap", correctionAtt);
    setupSlider(retuneSlider, "retune", retuneAtt);
    setupSlider(humanizeSlider, "humanize", humanizeAtt);
    correctionSlider.setTextValueSuffix(" %");
    correctionSlider.setNumDecimalPlacesToDisplay(0);
    correctionSlider.textFromValueFunction = [](double v) { return juce::String(juce::roundToInt(v * 100.0)) + "%"; };
    correctionSlider.valueFromTextFunction = [](const juce::String& t) { return t.getFloatValue() / 100.0; };
    humanizeSlider.setTextValueSuffix(" %");
    humanizeSlider.setNumDecimalPlacesToDisplay(0);
    humanizeSlider.textFromValueFunction = [](double v) { return juce::String(juce::roundToInt(v * 100.0)) + "%"; };
    humanizeSlider.valueFromTextFunction = [](const juce::String& t) { return t.getFloatValue() / 100.0; };
    retuneSlider.setTextValueSuffix(" ms");
    setupSlider(mixSlider, "mix", mixAtt);
    setupSlider(outputSlider, "output", outputAtt);
    setupSlider(harmonySlider, "harmony", harmonyAtt);
    setupSlider(harmonyMixSlider, "harmonyMix", harmonyMixAtt);
    setupSlider(thresholdSlider, "threshold", thresholdAtt);
    setupSlider(doublerSlider, "doubler", doublerAtt);
    thresholdSlider.setTextValueSuffix(" ¢");
    thresholdSlider.setNumDecimalPlacesToDisplay(0);
    doublerSlider.setNumDecimalPlacesToDisplay(0);

    // Waves-style double-click reset to each knob's factory default.
    correctionSlider.setDoubleClickReturnValue(true, 0.85f);
    retuneSlider.setDoubleClickReturnValue(true, 35.0f);
    humanizeSlider.setDoubleClickReturnValue(true, 0.25f);
    mixSlider.setDoubleClickReturnValue(true, 1.0f);
    outputSlider.setDoubleClickReturnValue(true, 0.0f);
    harmonySlider.setDoubleClickReturnValue(true, 0.0f);
    harmonyMixSlider.setDoubleClickReturnValue(true, 0.0f);
    thresholdSlider.setDoubleClickReturnValue(true, 4.0f);

    styleLabel(correctionLabel, "CORRECTION AMOUNT");
    styleLabel(retuneLabel, "RETUNE SPEED (ms)");
    styleLabel(humanizeLabel, "HUMANIZE / VIBRATO");
    styleLabel(mixLabel, "MIX");
    styleLabel(outputLabel, "OUTPUT");
    styleLabel(harmonyLabel, "HARMONY (ST)");
    styleLabel(harmonyMixLabel, "HARMONY MIX");
    styleLabel(thresholdLabel, "THRESHOLD (CENTS)");
    for (auto* l : { &correctionLabel, &retuneLabel, &humanizeLabel, &mixLabel, &outputLabel,
                     &harmonyLabel, &harmonyMixLabel, &thresholdLabel })
        addAndMakeVisible(*l);

    keyBox.addItemList({ "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 1);
    scaleBox.addItemList({ "Chromatic", "Major", "Minor", "Pentatonic", "Blues" }, 1);
    modeBox.addItemList({ "Natural Tune", "Hard Tune" }, 1);
    fxBox.addItemList({ "Modern", "Vintage", "Robot" }, 1);
    rangeBox.addItemList({ "Deep (E1-E3)", "Low (A1-C4)", "Tenor (C3-G4)",
                           "Alto (G3-D5)", "Soprano (C4-A5)", "Wide" }, 1);
    rangeBox.setSelectedId(4, juce::dontSendNotification); // Alto default
    for (auto* c : { &keyBox, &scaleBox, &modeBox, &fxBox, &rangeBox })
    {
        styleCombo(*c);
        addAndMakeVisible(*c);
    }
    keyAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.apvts, "key", keyBox);
    scaleAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.apvts, "scale", scaleBox);
    modeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.apvts, "mode", modeBox);
    fxAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.apvts, "fx", fxBox);
    rangeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(processor.apvts, "range", rangeBox);

    styleLabel(keyLabel, "KEY"); styleLabel(scaleLabel, "SCALE"); styleLabel(modeLabel, "STYLE");
    addAndMakeVisible(keyLabel); addAndMakeVisible(scaleLabel); addAndMakeVisible(modeLabel);
    styleLabel(fxLabel, "FX"); addAndMakeVisible(fxLabel); addAndMakeVisible(fxBox);
    styleLabel(rangeLabel, "RANGE"); addAndMakeVisible(rangeLabel); addAndMakeVisible(rangeBox);
    styleLabel(doublerLabel, "DOUBLER"); addAndMakeVisible(doublerLabel);

    // ---- Preset bar ----
    presetBox.addItem("- Presets -", 1);
    presetBox.addSeparator();
    presetBox.addItem("T-Pain Hard", 2);
    presetBox.addItem("Modern Pop", 3);
    presetBox.addItem("Natural Vox", 4);
    presetBox.addItem("Deep Voice Lock", 5);
    presetBox.addItem("Choir Stack", 6);
    presetBox.addItem("Cher 1998", 7);
    presetBox.setSelectedId(1, juce::dontSendNotification);
    styleCombo(presetBox);
    presetBox.onChange = [this] { applyPreset(presetBox.getSelectedItemIndex() - 1); };
    addAndMakeVisible(presetBox);

    enabledButton.setColour(juce::ToggleButton::textColourId, text);
    enabledButton.setColour(juce::ToggleButton::tickColourId, cyan);
    addAndMakeVisible(enabledButton);
    enabledAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(processor.apvts, "enabled", enabledButton);

    styleLabel(detectedLabel, "INPUT NOTE: --", true);
    styleLabel(targetLabel, "TARGET NOTE: --");
    styleLabel(confidenceLabel, "TRACKING: 0%");
    styleLabel(ratioLabel, "PITCH RATIO: 1.000x");
    styleLabel(statusLabel, "WAITING FOR VOCAL");
    statusLabel.setJustificationType(juce::Justification::centredRight);
    for (auto* l : { &detectedLabel, &targetLabel, &confidenceLabel, &ratioLabel, &statusLabel })
        addAndMakeVisible(*l);

    startTimerHz(20);
}

void VocalForgeEditor::setupSlider(juce::Slider& s, const juce::String& id,
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>& a)
{
    styleSlider(s);
    addAndMakeVisible(s);
    a = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(processor.apvts, id, s);
}

void VocalForgeEditor::styleSlider(juce::Slider& s)
{
    s.setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
    s.setTextBoxStyle(juce::Slider::TextBoxBelow, false, 76, 20);
    s.setMouseDragSensitivity(400);      // finer drag resolution for precise autotune dialing
    s.setRotaryParameters(juce::Slider::RotaryParameters{ juce::MathConstants<float>::pi * 1.25f,
                          juce::MathConstants<float>::pi * 2.75f, true });
    s.setColour(juce::Slider::rotarySliderFillColourId, cyan);
    s.setColour(juce::Slider::rotarySliderOutlineColourId, panelEdge);
    s.setColour(juce::Slider::thumbColourId, orange);
    s.setColour(juce::Slider::textBoxTextColourId, text);
    s.setColour(juce::Slider::textBoxBackgroundColourId, bgBottom);
    s.setColour(juce::Slider::textBoxOutlineColourId, panelEdge);
}

void VocalForgeEditor::styleLabel(juce::Label& l, const juce::String& value, bool accent)
{
    l.setText(value, juce::dontSendNotification);
    l.setFont(juce::Font(juce::FontOptions(12.0f).withStyle("Bold")));
    l.setColour(juce::Label::textColourId, accent ? cyan : text);
}

void VocalForgeEditor::styleCombo(juce::ComboBox& c)
{
    c.setColour(juce::ComboBox::backgroundColourId, panel);
    c.setColour(juce::ComboBox::textColourId, text);
    c.setColour(juce::ComboBox::outlineColourId, panelEdge);
    c.setColour(juce::ComboBox::arrowColourId, cyan);
}

void VocalForgeEditor::applyPreset(int index)
{
    if (index < 0) return;
    auto set = [](juce::Slider& s, double v) { s.setValue(v, juce::sendNotificationSync); };
    auto setChoice = [](juce::ComboBox& c, int oneBased) { c.setSelectedId(oneBased, juce::dontSendNotification); };

    switch (index)
    {
    case 0: // T-Pain Hard
        set(correctionSlider, 1.0); set(retuneSlider, 1.0); set(humanizeSlider, 0.0);
        set(thresholdSlider, 0.0); setChoice(modeBox, 2); setChoice(fxBox, 3);
        setChoice(rangeBox, 4); set(harmonyMixSlider, 0.0); set(doublerSlider, 0.0);
        break;
    case 1: // Modern Pop
        set(correctionSlider, 0.95); set(retuneSlider, 12.0); set(humanizeSlider, 0.30);
        set(thresholdSlider, 6.0); setChoice(modeBox, 2); setChoice(fxBox, 1);
        setChoice(rangeBox, 4); set(harmonyMixSlider, 0.0); set(doublerSlider, 0.15);
        break;
    case 2: // Natural Vox
        set(correctionSlider, 0.70); set(retuneSlider, 55.0); set(humanizeSlider, 0.65);
        set(thresholdSlider, 12.0); setChoice(modeBox, 1); setChoice(fxBox, 1);
        setChoice(rangeBox, 4); set(harmonyMixSlider, 0.0); set(doublerSlider, 0.0);
        break;
    case 3: // Deep Voice Lock - your voice: wide detector window down to E1,
        // harder correction to hold the low notes, moderate vibrato kept.
        set(correctionSlider, 1.0); set(retuneSlider, 20.0); set(humanizeSlider, 0.35);
        set(thresholdSlider, 8.0); setChoice(modeBox, 2); setChoice(fxBox, 1);
        setChoice(rangeBox, 2); set(harmonyMixSlider, 0.0); set(doublerSlider, 0.20);
        break;
    case 4: // Choir Stack
        set(correctionSlider, 0.90); set(retuneSlider, 30.0); set(humanizeSlider, 0.45);
        set(thresholdSlider, 8.0); setChoice(modeBox, 1); setChoice(fxBox, 1);
        setChoice(rangeBox, 6); set(harmonySlider, 7.0); set(harmonyMixSlider, 0.35);
        set(doublerSlider, 0.45);
        break;
    case 5: // Cher 1998
        set(correctionSlider, 1.0); set(retuneSlider, 1.0); set(humanizeSlider, 0.0);
        set(thresholdSlider, 0.0); setChoice(modeBox, 2); setChoice(fxBox, 2);
        setChoice(rangeBox, 4); set(harmonyMixSlider, 0.0); set(doublerSlider, 0.0);
        break;
    }
}

void VocalForgeEditor::timerCallback()
{
    const int dn = processor.displayDetectedNote.load();
    const int tn = processor.displayTargetNote.load();
    const float hz = processor.displayDetectedHz.load();
    const float targetHz = processor.displayTargetHz.load();
    const float conf = processor.displayConfidence.load();
    const float ratio = processor.displayRatio.load();
    const bool stable = processor.displayIsStable.load();
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    auto note = [](int n) -> juce::String
    {
        if (n < 0) return "--";
        static const char* nm[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        return juce::String(nm[(n % 12 + 12) % 12]) + juce::String(n / 12 - 1);
    };
    juce::ignoreUnused(names);
    detectedLabel.setText("INPUT NOTE: " + note(dn) + "  /  " + juce::String(hz, 1) + " Hz", juce::dontSendNotification);
    targetLabel.setText("TARGET NOTE: " + note(tn) + "  /  " + juce::String(targetHz, 1) + " Hz", juce::dontSendNotification);
    confidenceLabel.setText("TRACKING CONFIDENCE: " + juce::String((int)(conf * 100.0f)) + "%", juce::dontSendNotification);
    ratioLabel.setText("PITCH RATIO: " + juce::String(ratio, 3) + "x", juce::dontSendNotification);
    statusLabel.setText(stable ? (conf > 0.75f ? "PITCH LOCKED" : "TRACKING") : "LISTENING FOR VOICE", juce::dontSendNotification);
    statusLabel.setColour(juce::Label::textColourId, stable ? green : muted);
    dispInPeak = juce::jmax(processor.displayInputPeak.load(), dispInPeak * 0.85f);
    dispOutPeak = juce::jmax(processor.displayOutputPeak.load(), dispOutPeak * 0.85f);
    repaint();
}

void VocalForgeEditor::paint(juce::Graphics& g)
{
    juce::ColourGradient grad(bgTop, 0.0f, 0.0f, bgBottom, 0.0f,
                              static_cast<float>(getHeight()), false);
    g.setGradientFill(grad);
    g.fillAll();

    g.setColour(juce::Colour(0xff20203c));
    g.fillRect(0, 0, getWidth(), 82);
    g.setColour(cyan.withAlpha(0.75f));
    g.fillRect(0, 81, getWidth(), 2);

    // Subtle sheen on the header for a brushed-metal look.
    juce::ColourGradient headerSheen(juce::Colours::white.withAlpha(0.06f),
                                     0.0f, 0.0f,
                                     juce::Colours::black.withAlpha(0.25f),
                                     0.0f, 82.0f, false);
    g.setGradientFill(headerSheen);
    g.fillRect(0, 0, getWidth(), 82);

    auto panelBox = [&g](float x, float y, float w, float h)
    {
        // Soft drop shadow + brass edge, much more depth than a flat box.
        g.setColour(juce::Colours::black.withAlpha(0.35f));
        g.fillRoundedRectangle(x - 2.0f, y - 1.0f, w + 4.0f, h + 4.0f, 14.0f);
        juce::ColourGradient fill(juce::Colour(0xff1d1710), x, y,
                                  juce::Colour(0xff120e08), x, y + h, false);
        g.setGradientFill(fill);
        g.fillRoundedRectangle(x, y, w, h, 12.0f);
        g.setColour(panelEdge.withAlpha(0.85f));
        g.drawRoundedRectangle(x, y, w, h, 12.0f, 1.2f);
        g.setColour(juce::Colours::white.withAlpha(0.05f));
        g.drawRoundedRectangle(x + 1.5f, y + 1.5f, w - 3.0f, h - 3.0f, 10.0f, 1.0f);
    };
    panelBox(18.0f, 96.0f, 864.0f, 124.0f);   // status
    panelBox(18.0f, 232.0f, 864.0f, 166.0f);  // spectrum
    panelBox(18.0f, 410.0f, 864.0f, 140.0f);  // tuning meter
    panelBox(18.0f, 562.0f, 864.0f, 240.0f);  // knobs (2 rows)
    panelBox(18.0f, 814.0f, 864.0f, 106.0f);  // key/scale/style/fx/range + presets

    // FabFilter-inspired live spectrum display: logarithmic-looking visual
    // bars, a subtle grid, and a live level trace. No external graphics needed.
    const juce::Rectangle<float> plot(38.0f, 263.0f, 824.0f, 112.0f);
    g.setColour(juce::Colour(0xff090d19));
    g.fillRoundedRectangle(plot, 6.0f);
    g.setColour(juce::Colour(0xff26314a));
    for (int i = 1; i < 5; ++i)
    {
        const float y = plot.getY() + plot.getHeight() * static_cast<float>(i) / 5.0f;
        g.drawHorizontalLine(static_cast<int>(y), plot.getX(), plot.getRight());
    }
    for (int i = 1; i < 9; ++i)
    {
        const float x = plot.getX() + plot.getWidth() * static_cast<float>(i) / 9.0f;
        g.drawVerticalLine(static_cast<int>(x), plot.getY(), plot.getBottom());
    }

    const float barWidth = plot.getWidth() / 128.0f;
    juce::Path spectrumPath;
    spectrumPath.startNewSubPath(plot.getX(), plot.getBottom());
    for (int i = 0; i < 128; ++i)
    {
        const float magnitude = processor.displaySpectrum[static_cast<size_t>(i)].load();
        const float h = juce::jlimit(1.0f, plot.getHeight(), magnitude * plot.getHeight());
        const float x = plot.getX() + static_cast<float>(i) * barWidth;
        const float y = plot.getBottom() - h;
        g.setColour(cyan.withAlpha(0.20f + 0.70f * magnitude));
        g.fillRoundedRectangle(x + 0.7f, y, juce::jmax(1.0f, barWidth - 1.4f), h, 1.2f);
        spectrumPath.lineTo(x + barWidth * 0.5f, y);
    }
    spectrumPath.lineTo(plot.getRight(), plot.getBottom());
    g.setColour(cyan.withAlpha(0.75f));
    g.strokePath(spectrumPath, juce::PathStrokeType(1.4f));

    g.setColour(muted);
    g.setFont(juce::Font(juce::FontOptions(9.0f).withStyle("Bold")));
    g.drawText("LOW", 40, 378, 40, 12, juce::Justification::left);
    g.drawText("MID", 430, 378, 40, 12, juce::Justification::centred);
    g.drawText("HIGH", 818, 378, 40, 12, juce::Justification::right);

    // ---- Live tuning meter (Graillon-style needle strip) ----
    const juce::Rectangle<float> meter(38.0f, 470.0f, 824.0f, 30.0f);
    const float devCents = juce::jlimit(-100.0f, 100.0f,
        processor.displayPitchDeviationCents.load());
    const float corrAmount = processor.displayCorrectionAmount.load();

    g.setColour(juce::Colour(0xff090d19));
    g.fillRoundedRectangle(meter, 6.0f);

    // Centre = in tune. Green zone +-10 cents.
    const float cx = meter.getCentreX();
    g.setColour(green.withAlpha(0.20f));
    g.fillRect(cx - 0.10f * meter.getWidth(), meter.getY(),
               0.20f * meter.getWidth(), meter.getHeight());
    g.setColour(panelEdge);
    for (int c = -100; c <= 100; c += 25)
    {
        const float x = cx + (c / 100.0f) * meter.getWidth() * 0.5f;
        g.drawVerticalLine((int) x, meter.getY(), meter.getBottom());
    }
    g.drawVerticalLine((int) cx, meter.getY(), meter.getBottom());

    // Needle
    const float nx = cx + (devCents / 100.0f) * meter.getWidth() * 0.5f;
    const bool inTune = std::abs(devCents) < 10.0f;
    g.setColour(inTune ? green : (std::abs(devCents) < 35.0f ? orange : juce::Colours::red));
    g.drawLine(nx, meter.getY(), nx, meter.getBottom(), 3.0f);

    g.setColour(muted);
    g.setFont(juce::Font(juce::FontOptions(9.0f).withStyle("Bold")));
    g.drawText("-100", 38, 502, 40, 12, juce::Justification::left);
    g.drawText("IN TUNE", 430, 502, 60, 12, juce::Justification::centred);
    g.drawText("+100", 822, 502, 40, 12, juce::Justification::right);

    // Correction strength bar under the meter.
    g.setColour(panelEdge);
    g.fillRoundedRectangle(38.0f, 518.0f, 824.0f, 6.0f, 3.0f);
    g.setColour(cyan);
    g.fillRoundedRectangle(38.0f, 518.0f, 824.0f * corrAmount, 6.0f, 3.0f);
    g.drawText("CORRECTION", 38, 530, 120, 12, juce::Justification::left);

    // Input/output meters - top right corner, kept fully inside the header
    // panel (they used to cross the gold divider line at the bottom of it).
    g.setColour(muted);
    g.drawText("IN", 700, 48, 22, 12, juce::Justification::left);
    g.drawText("OUT", 700, 62, 28, 12, juce::Justification::left);
    juce::Rectangle<float> in(728, 50, 152, 6), out(728, 64, 152, 6);
    g.setColour(panelEdge);
    g.fillRoundedRectangle(in, 3.0f);
    g.fillRoundedRectangle(out, 3.0f);
    g.setColour(cyan);
    g.fillRoundedRectangle(in.withWidth(in.getWidth() * juce::jlimit(0.0f, 1.0f, dispInPeak)), 3.0f);
    g.setColour(green);
    g.fillRoundedRectangle(out.withWidth(out.getWidth() * juce::jlimit(0.0f, 1.0f, dispOutPeak)), 3.0f);
}

void VocalForgeEditor::resized()
{
    // Transform-based scaling: the whole UI is designed at 900x940 and
    // scaled uniformly to whatever window size the host/user gives us, so
    // it fits on small laptop screens and scales up on big monitors.
    const double scale = juce::jmin(getWidth() / 900.0, getHeight() / 940.0);
    setTransform(juce::AffineTransform::scale((float) scale));

    // All child bounds below are in the 900x940 design coordinate space.
    titleLabel.setBounds(24, 8, 320, 38);
    versionLabel.setBounds(27, 45, 360, 15);
    subtitleLabel.setBounds(27, 62, 500, 14);
    enabledButton.setBounds(744, 25, 130, 28);

    detectedLabel.setBounds(38, 108, 390, 22);
    targetLabel.setBounds(38, 137, 390, 22);
    confidenceLabel.setBounds(470, 108, 360, 22);
    ratioLabel.setBounds(470, 137, 300, 22);
    statusLabel.setBounds(38, 178, 820, 20);

    // 8 knobs in two rows of 4.
    correctionLabel.setBounds(32, 578, 150, 16);
    retuneLabel.setBounds(232, 578, 150, 16);
    humanizeLabel.setBounds(432, 578, 150, 16);
    mixLabel.setBounds(632, 578, 120, 16);
    correctionSlider.setBounds(30, 594, 150, 100);
    retuneSlider.setBounds(230, 594, 150, 100);
    humanizeSlider.setBounds(430, 594, 150, 100);
    mixSlider.setBounds(630, 594, 140, 100);

    thresholdLabel.setBounds(32, 694, 150, 16);
    harmonyMixLabel.setBounds(232, 694, 150, 16);
    harmonyLabel.setBounds(432, 694, 150, 16);
    outputLabel.setBounds(632, 694, 150, 16);
    doublerLabel.setBounds(632, 694, 150, 16);
    thresholdSlider.setBounds(30, 710, 150, 80);
    harmonyMixSlider.setBounds(230, 710, 150, 80);
    harmonySlider.setBounds(430, 710, 150, 80);
    outputSlider.setBounds(630, 710, 150, 80);

    doublerSlider.setBounds(630, 710, 150, 80);

    presetBox.setBounds(748, 848, 122, 26);

    keyLabel.setBounds(42, 830, 90, 16);
    keyBox.setBounds(42, 848, 100, 26);
    scaleLabel.setBounds(165, 830, 90, 16);
    scaleBox.setBounds(165, 848, 130, 26);
    modeLabel.setBounds(315, 830, 90, 16);
    modeBox.setBounds(315, 848, 130, 26);
    fxLabel.setBounds(465, 830, 90, 16);
    fxBox.setBounds(465, 848, 120, 26);
    rangeLabel.setBounds(605, 830, 90, 16);
    rangeBox.setBounds(605, 848, 130, 26);
}
