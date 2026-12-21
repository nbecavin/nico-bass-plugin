#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

class UndertowLookAndFeel : public juce::LookAndFeel_V4
{
public:
    UndertowLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
};

class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& labelText);
    void resized() override;

private:
    juce::Slider slider;
    juce::Label label;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
};

class Meter : public juce::Component
{
public:
    void setLevel (float v) { level = v; repaint(); }
    void paint (juce::Graphics&) override;
    bool inverted = false; // gain-reduction style
    juce::String caption;
private:
    float level = 0.0f; // 0..1
};

class UndertowAudioProcessorEditor : public juce::AudioProcessorEditor,
                                     public juce::FileDragAndDropTarget,
                                     private juce::Timer
{
public:
    explicit UndertowAudioProcessorEditor (UndertowAudioProcessor&);
    ~UndertowAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dragHover = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dragHover = false; repaint(); }

private:
    void timerCallback() override;
    void refreshIrLabel();
    void chooseIr();

    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using ComboAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    UndertowAudioProcessor& proc;
    UndertowLookAndFeel lnf;

    struct Section { juce::String title; juce::Rectangle<int> bounds; };
    std::vector<Section> sections;

    Knob input, compThresh, compRatio, compAttack, compRelease, compMakeup, compMix,
         boost, drive, blend, bass, mid, midFreq, treble, presence,
         cabMix, cabLowCut, cabHighCut, level;

    juce::ToggleButton compOn { "ON" }, boostOn { "ON" }, driveOn { "ON" }, cabOn { "ON" };
    std::unique_ptr<ButtonAttachment> compOnA, boostOnA, driveOnA, cabOnA;

    juce::ComboBox boostVoice;
    std::unique_ptr<ComboAttachment> boostVoiceA;

    juce::TextButton loadIrButton { "Load IR..." }, builtInButton { "Built-in" };
    juce::Label irLabel;
    std::unique_ptr<juce::FileChooser> chooser;

    Meter grMeter, outMeter;
    bool dragHover = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UndertowAudioProcessorEditor)
};
