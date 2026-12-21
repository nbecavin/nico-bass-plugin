#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/BassCompressor.h"
#include "DSP/DriveStage.h"
#include "DSP/EqStages.h"
#include "DSP/CabStage.h"

class UndertowAudioProcessor : public juce::AudioProcessor
{
public:
    UndertowAudioProcessor();
    ~UndertowAudioProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.05; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // IR management (message thread)
    bool loadImpulseResponse (const juce::File& file);
    void useBuiltInCab();
    juce::String getIrName() const;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::AudioProcessorValueTreeState apvts;

    std::atomic<float> inputPeak { 0.0f }, outputPeak { 0.0f };
    float getGainReductionDb() const { return compressor.gainReductionDb.load(); }

    std::function<void()> onIrChanged; // editor hook (message thread)

private:
    float p (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    BassCompressor compressor;
    BoostStage boost;
    DriveStage drive;
    ToneStack tone;
    CabStage cab;

    juce::SmoothedValue<float> inGain { 1.0f }, outGain { 1.0f };
    juce::File irFile; // empty = built-in cab
    bool prepared = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UndertowAudioProcessor)
};
