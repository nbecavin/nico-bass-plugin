#include "PluginEditor.h"

namespace Colours
{
    const juce::Colour bg       { 0xff17181b };
    const juce::Colour panel    { 0xff222429 };
    const juce::Colour panelEdge{ 0xff34373e };
    const juce::Colour accent   { 0xffe8a33d }; // amber
    const juce::Colour text     { 0xffd9d6cf };
    const juce::Colour dim      { 0xff8a8780 };
}

//==============================================================================
UndertowLookAndFeel::UndertowLookAndFeel()
{
    setColour (juce::Label::textColourId, Colours::text);
    setColour (juce::Slider::textBoxTextColourId, Colours::text);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::backgroundColourId, Colours::bg);
    setColour (juce::ComboBox::outlineColourId, Colours::panelEdge);
    setColour (juce::ComboBox::textColourId, Colours::text);
    setColour (juce::PopupMenu::backgroundColourId, Colours::panel);
    setColour (juce::TextButton::buttonColourId, Colours::bg);
    setColour (juce::TextButton::textColourOffId, Colours::text);
}

void UndertowLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                            float startAngle, float endAngle, juce::Slider&)
{
    const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);
    const float arcR = radius - 2.0f;

    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (Colours::panelEdge);
    g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path value;
    value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, angle, true);
    g.setColour (Colours::accent);
    g.strokePath (value, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float knobR = radius * 0.72f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3b3e45), centre.x, centre.y - knobR,
                                             juce::Colour (0xff1c1d21), centre.x, centre.y + knobR, false));
    g.fillEllipse (centre.x - knobR, centre.y - knobR, knobR * 2.0f, knobR * 2.0f);
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.drawEllipse (centre.x - knobR, centre.y - knobR, knobR * 2.0f, knobR * 2.0f, 1.0f);

    juce::Path pointer;
    pointer.addRoundedRectangle (-1.5f, -knobR + 3.0f, 3.0f, knobR * 0.55f, 1.5f);
    g.setColour (Colours::text);
    g.fillPath (pointer, juce::AffineTransform::rotation (angle).translated (centre.x, centre.y));
}

void UndertowLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    const auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    g.setColour (on ? Colours::accent : Colours::bg);
    g.fillRoundedRectangle (r, 4.0f);
    g.setColour (highlighted ? Colours::text : Colours::panelEdge);
    g.drawRoundedRectangle (r, 4.0f, 1.0f);
    g.setColour (on ? Colours::bg : Colours::dim);
    g.setFont (juce::FontOptions (12.0f, juce::Font::bold));
    g.drawText (on ? "ON" : "OFF", r, juce::Justification::centred);
}

//==============================================================================
Knob::Knob (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& labelText)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 16);
    slider.setPopupDisplayEnabled (false, false, nullptr);
    slider.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    addAndMakeVisible (slider);

    label.setText (labelText.toUpperCase(), juce::dontSendNotification);
    label.setJustificationType (juce::Justification::centred);
    label.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    label.setColour (juce::Label::textColourId, Colours::dim);
    addAndMakeVisible (label);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, paramId, slider);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    label.setBounds (r.removeFromTop (16));
    slider.setBounds (r);
}

//==============================================================================
void Meter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    auto capArea = r.removeFromBottom (14.0f);
    g.setColour (Colours::dim);
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    g.drawText (caption, capArea, juce::Justification::centred);

    g.setColour (Colours::bg);
    g.fillRoundedRectangle (r, 3.0f);
    const float v = juce::jlimit (0.0f, 1.0f, level);
    auto fill = r.reduced (2.0f);
    if (inverted) fill = fill.removeFromTop (fill.getHeight() * v);
    else          fill = fill.removeFromBottom (fill.getHeight() * v);
    g.setColour (inverted ? Colours::accent.withAlpha (0.85f)
                          : (v > 0.95f ? juce::Colours::red : juce::Colour (0xff7fc47a)));
    g.fillRoundedRectangle (fill, 2.0f);
}

//==============================================================================
UndertowAudioProcessorEditor::UndertowAudioProcessorEditor (UndertowAudioProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      input (p.apvts, "input", "Input"),
      compThresh (p.apvts, "compThresh", "Thresh"), compRatio (p.apvts, "compRatio", "Ratio"),
      compAttack (p.apvts, "compAttack", "Attack"), compRelease (p.apvts, "compRelease", "Release"),
      compMakeup (p.apvts, "compMakeup", "Makeup"), compMix (p.apvts, "compMix", "Mix"),
      boost (p.apvts, "boost", "Boost"),
      drive (p.apvts, "drive", "Drive"), blend (p.apvts, "blend", "Blend"),
      bass (p.apvts, "bass", "Bass"), mid (p.apvts, "mid", "Mid"), midFreq (p.apvts, "midFreq", "Mid Freq"),
      treble (p.apvts, "treble", "Treble"), presence (p.apvts, "presence", "Presence"),
      cabMix (p.apvts, "cabMix", "Mix"), cabLowCut (p.apvts, "cabLowCut", "Low Cut"),
      cabHighCut (p.apvts, "cabHighCut", "High Cut"),
      level (p.apvts, "level", "Level")
{
    setLookAndFeel (&lnf);

    for (auto* k : { &input, &compThresh, &compRatio, &compAttack, &compRelease, &compMakeup, &compMix,
                     &boost, &drive, &blend, &bass, &mid, &midFreq, &treble, &presence,
                     &cabMix, &cabLowCut, &cabHighCut, &level })
        addAndMakeVisible (k);

    for (auto* b : { &compOn, &boostOn, &driveOn, &cabOn })
        addAndMakeVisible (b);
    compOnA  = std::make_unique<ButtonAttachment> (p.apvts, "compOn", compOn);
    boostOnA = std::make_unique<ButtonAttachment> (p.apvts, "boostOn", boostOn);
    driveOnA = std::make_unique<ButtonAttachment> (p.apvts, "driveOn", driveOn);
    cabOnA   = std::make_unique<ButtonAttachment> (p.apvts, "cabOn", cabOn);

    boostVoice.addItemList ({ "Flat", "Mid", "Bright" }, 1);
    addAndMakeVisible (boostVoice);
    boostVoiceA = std::make_unique<ComboAttachment> (p.apvts, "boostVoice", boostVoice);

    loadIrButton.onClick = [this] { chooseIr(); };
    builtInButton.onClick = [this] { proc.useBuiltInCab(); };
    addAndMakeVisible (loadIrButton);
    addAndMakeVisible (builtInButton);

    irLabel.setJustificationType (juce::Justification::centred);
    irLabel.setFont (juce::FontOptions (12.0f));
    irLabel.setColour (juce::Label::backgroundColourId, Colours::bg);
    irLabel.setTooltip ("Drop a .wav IR anywhere on the plugin");
    addAndMakeVisible (irLabel);

    grMeter.inverted = true;
    grMeter.caption = "GR";
    outMeter.caption = "OUT";
    addAndMakeVisible (grMeter);
    addAndMakeVisible (outMeter);

    proc.onIrChanged = [safe = juce::Component::SafePointer<UndertowAudioProcessorEditor> (this)]
    {
        juce::MessageManager::callAsync ([safe] { if (safe) safe->refreshIrLabel(); });
    };
    refreshIrLabel();

    setSize (1200, 380);
    startTimerHz (30);
}

UndertowAudioProcessorEditor::~UndertowAudioProcessorEditor()
{
    proc.onIrChanged = nullptr;
    setLookAndFeel (nullptr);
}

void UndertowAudioProcessorEditor::refreshIrLabel()
{
    irLabel.setText (proc.getIrName(), juce::dontSendNotification);
}

void UndertowAudioProcessorEditor::chooseIr()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose an impulse response",
                                                   juce::File::getSpecialLocation (juce::File::userDocumentsDirectory),
                                                   "*.wav;*.aif;*.aiff;*.flac");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              const auto f = fc.getResult();
                              if (f.existsAsFile())
                                  proc.loadImpulseResponse (f);
                          });
}

bool UndertowAudioProcessorEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (f.endsWithIgnoreCase (".wav") || f.endsWithIgnoreCase (".aif") || f.endsWithIgnoreCase (".aiff") || f.endsWithIgnoreCase (".flac"))
            return true;
    return false;
}

void UndertowAudioProcessorEditor::filesDropped (const juce::StringArray& files, int, int)
{
    dragHover = false;
    repaint();
    for (auto& f : files)
        if (proc.loadImpulseResponse (juce::File (f)))
            break;
}

void UndertowAudioProcessorEditor::timerCallback()
{
    grMeter.setLevel (proc.getGainReductionDb() / 24.0f);
    const float outDb = juce::Decibels::gainToDecibels (proc.outputPeak.load(), -60.0f);
    outMeter.setLevel ((outDb + 60.0f) / 60.0f);
}

void UndertowAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (Colours::bg);

    auto header = getLocalBounds().removeFromTop (50).reduced (16, 0);
    g.setColour (Colours::accent);
    g.setFont (juce::FontOptions (26.0f, juce::Font::bold));
    g.drawText ("UNDERTOW", header, juce::Justification::centredLeft);
    g.setColour (Colours::dim);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText ("bass drive DI  /  comp  /  boost  /  IR cab", header.withTrimmedLeft (170), juce::Justification::centredLeft);

    for (auto& s : sections)
    {
        g.setColour (Colours::panel);
        g.fillRoundedRectangle (s.bounds.toFloat(), 8.0f);
        g.setColour (Colours::panelEdge);
        g.drawRoundedRectangle (s.bounds.toFloat().reduced (0.5f), 8.0f, 1.0f);
        g.setColour (Colours::text);
        g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
        g.drawText (s.title, s.bounds.reduced (12, 8).removeFromTop (20), juce::Justification::centredLeft);
    }

    if (dragHover)
    {
        g.setColour (Colours::accent);
        g.drawRect (getLocalBounds(), 3);
    }
}

void UndertowAudioProcessorEditor::resized()
{
    sections.clear();
    auto area = getLocalBounds().reduced (12);
    area.removeFromTop (40);

    constexpr int gap = 10, knobW = 74, knobH = 100;

    auto makeSection = [&] (const juce::String& title, int width, juce::ToggleButton* toggle)
    {
        auto r = area.removeFromLeft (width);
        area.removeFromLeft (gap);
        sections.push_back ({ title, r });
        auto inner = r.reduced (10, 8);
        auto top = inner.removeFromTop (22);
        if (toggle != nullptr)
            toggle->setBounds (top.removeFromRight (42).reduced (0, 1));
        inner.removeFromTop (6);
        return inner;
    };

    auto placeGrid = [&] (juce::Rectangle<int> r, std::initializer_list<juce::Component*> comps, int cols)
    {
        int i = 0;
        for (auto* c : comps)
        {
            const int col = i % cols, row = i / cols;
            c->setBounds (r.getX() + col * knobW, r.getY() + row * (knobH + 14), knobW, knobH);
            ++i;
        }
    };

    // Compressor
    {
        auto r = makeSection ("COMPRESSOR", 3 * knobW + 46, &compOn);
        grMeter.setBounds (r.removeFromRight (26).withTrimmedBottom (20));
        placeGrid (r, { &compThresh, &compRatio, &compAttack, &compRelease, &compMakeup, &compMix }, 3);
    }
    // Boost
    {
        auto r = makeSection ("BOOST", knobW + 50, &boostOn);
        boost.setBounds (r.getX() + 15, r.getY(), knobW, knobH);
        boostVoice.setBounds (r.getX() + 15, r.getY() + knobH + 30, knobW, 24);
    }
    // Drive
    {
        auto r = makeSection ("DRIVE", knobW + 50, &driveOn);
        placeGrid (r.withTrimmedLeft (15), { &drive, &blend }, 1);
    }
    // EQ
    {
        auto r = makeSection ("EQ", 3 * knobW + 20, nullptr);
        placeGrid (r, { &bass, &mid, &treble, &midFreq, &presence }, 3);
    }
    // Cab
    {
        auto r = makeSection ("CAB / IR", 3 * knobW + 20, &cabOn);
        irLabel.setBounds (r.removeFromTop (26));
        r.removeFromTop (6);
        auto buttons = r.removeFromTop (26);
        loadIrButton.setBounds (buttons.removeFromLeft (buttons.getWidth() / 2).reduced (2, 0));
        builtInButton.setBounds (buttons.reduced (2, 0));
        r.removeFromTop (60);
        placeGrid (r, { &cabMix, &cabLowCut, &cabHighCut }, 3);
    }
    // Output
    {
        auto r = makeSection ("I/O", knobW + 46, nullptr);
        outMeter.setBounds (r.removeFromRight (26).withTrimmedBottom (20));
        placeGrid (r, { &input, &level }, 1);
    }
}
