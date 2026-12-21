#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    using APF = juce::AudioParameterFloat;
    using APB = juce::AudioParameterBool;
    using APC = juce::AudioParameterChoice;
    using NR  = juce::NormalisableRange<float>;

    juce::AudioParameterFloatAttributes withUnit (const juce::String& unit, int decimals = 1)
    {
        return juce::AudioParameterFloatAttributes()
            .withLabel (unit)
            .withStringFromValueFunction ([decimals] (float v, int) { return juce::String (v, decimals); });
    }

    NR skewed (float lo, float hi, float centre)
    {
        NR r (lo, hi);
        r.setSkewForCentre (centre);
        return r;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout UndertowAudioProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> ps;
    auto pid = [] (const char* id) { return juce::ParameterID { id, 1 }; };

    ps.push_back (std::make_unique<APF> (pid ("input"), "Input", NR (-24.0f, 24.0f, 0.1f), 0.0f, withUnit ("dB")));

    ps.push_back (std::make_unique<APB> (pid ("compOn"), "Comp On", true));
    ps.push_back (std::make_unique<APF> (pid ("compThresh"), "Comp Threshold", NR (-50.0f, 0.0f, 0.1f), -22.0f, withUnit ("dB")));
    ps.push_back (std::make_unique<APF> (pid ("compRatio"), "Comp Ratio", skewed (1.0f, 20.0f, 4.0f), 4.0f, withUnit (":1")));
    ps.push_back (std::make_unique<APF> (pid ("compAttack"), "Comp Attack", skewed (0.3f, 100.0f, 10.0f), 12.0f, withUnit ("ms")));
    ps.push_back (std::make_unique<APF> (pid ("compRelease"), "Comp Release", skewed (20.0f, 1000.0f, 150.0f), 150.0f, withUnit ("ms", 0)));
    ps.push_back (std::make_unique<APF> (pid ("compMakeup"), "Comp Makeup", NR (0.0f, 24.0f, 0.1f), 4.0f, withUnit ("dB")));
    ps.push_back (std::make_unique<APF> (pid ("compMix"), "Comp Mix", NR (0.0f, 100.0f, 1.0f), 100.0f, withUnit ("%", 0)));

    ps.push_back (std::make_unique<APB> (pid ("boostOn"), "Boost On", false));
    ps.push_back (std::make_unique<APF> (pid ("boost"), "Boost", NR (0.0f, 20.0f, 0.1f), 8.0f, withUnit ("dB")));
    ps.push_back (std::make_unique<APC> (pid ("boostVoice"), "Boost Voice", juce::StringArray { "Flat", "Mid", "Bright" }, 1));

    ps.push_back (std::make_unique<APB> (pid ("driveOn"), "Drive On", true));
    ps.push_back (std::make_unique<APF> (pid ("drive"), "Drive", NR (0.0f, 10.0f, 0.01f), 5.0f, withUnit ("")));
    ps.push_back (std::make_unique<APF> (pid ("blend"), "Blend", NR (0.0f, 100.0f, 1.0f), 70.0f, withUnit ("%", 0)));
    ps.push_back (std::make_unique<APF> (pid ("bass"), "Bass", NR (-15.0f, 15.0f, 0.1f), 2.0f, withUnit ("dB")));
    ps.push_back (std::make_unique<APF> (pid ("mid"), "Mid", NR (-15.0f, 15.0f, 0.1f), 0.0f, withUnit ("dB")));
    ps.push_back (std::make_unique<APF> (pid ("midFreq"), "Mid Freq", skewed (200.0f, 3000.0f, 800.0f), 700.0f, withUnit ("Hz", 0)));
    ps.push_back (std::make_unique<APF> (pid ("treble"), "Treble", NR (-15.0f, 15.0f, 0.1f), 1.0f, withUnit ("dB")));
    ps.push_back (std::make_unique<APF> (pid ("presence"), "Presence", NR (-12.0f, 12.0f, 0.1f), 2.0f, withUnit ("dB")));

    ps.push_back (std::make_unique<APB> (pid ("cabOn"), "Cab On", true));
    ps.push_back (std::make_unique<APF> (pid ("cabMix"), "Cab Mix", NR (0.0f, 100.0f, 1.0f), 100.0f, withUnit ("%", 0)));
    ps.push_back (std::make_unique<APF> (pid ("cabLowCut"), "Cab Low Cut", skewed (20.0f, 300.0f, 60.0f), 35.0f, withUnit ("Hz", 0)));
    ps.push_back (std::make_unique<APF> (pid ("cabHighCut"), "Cab High Cut", skewed (2000.0f, 20000.0f, 7000.0f), 9000.0f, withUnit ("Hz", 0)));

    ps.push_back (std::make_unique<APF> (pid ("level"), "Level", NR (-24.0f, 12.0f, 0.1f), 0.0f, withUnit ("dB")));

    return { ps.begin(), ps.end() };
}

UndertowAudioProcessor::UndertowAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    cab.loadBuiltIn();
}

bool UndertowAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return layouts.getMainInputChannelSet() == out;
}

void UndertowAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const int numCh = juce::jmax (1, getTotalNumOutputChannels());
    const juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) samplesPerBlock, (juce::uint32) numCh };

    compressor.prepare (sampleRate);
    compressor.initSmoothers (sampleRate);
    boost.prepare (spec);
    drive.prepare (sampleRate, samplesPerBlock, numCh);
    tone.prepare (spec);
    cab.prepare (spec);

    inGain.reset (sampleRate, 0.05);
    outGain.reset (sampleRate, 0.05);

    setLatencySamples (drive.getLatencySamples());
    prepared = true;
}

void UndertowAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numIn = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();
    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    const int n = buffer.getNumSamples();
    juce::dsp::AudioBlock<float> block (buffer);

    // Input
    inGain.setTargetValue (juce::Decibels::decibelsToGain (p ("input")));
    for (int i = 0; i < n; ++i)
    {
        const float g = inGain.getNextValue();
        for (int ch = 0; ch < numOut; ++ch)
            buffer.getWritePointer (ch)[i] *= g;
    }
    inputPeak.store (juce::jmax (inputPeak.load() * 0.9f, buffer.getMagnitude (0, n)));

    // 1. Compressor (before the drive, like a pedal in front of a DI preamp)
    compressor.setParameters (p ("compThresh"), p ("compRatio"), p ("compAttack"), p ("compRelease"),
                              p ("compMakeup"), p ("compMix") * 0.01f);
    if (p ("compOn") > 0.5f) compressor.process (buffer);
    else                     compressor.gainReductionDb.store (0.0f);

    // 2. Boost
    boost.setParameters (p ("boost"), (int) p ("boostVoice"));
    if (p ("boostOn") > 0.5f) boost.process (block);

    // 3. Drive + blend (always processed so the plugin latency stays constant)
    const bool driveOn = p ("driveOn") > 0.5f;
    drive.setParameters (p ("drive") * 0.1f, driveOn ? p ("blend") * 0.01f : 0.0f);
    drive.process (buffer);

    // 4. Tone stack
    tone.setParameters (p ("bass"), p ("mid"), p ("midFreq"), p ("treble"), p ("presence"));
    tone.process (block);

    // 5. Cab / IR
    cab.setParameters (p ("cabMix") * 0.01f, p ("cabLowCut"), p ("cabHighCut"));
    if (p ("cabOn") > 0.5f) cab.process (buffer);

    // 6. Output level
    outGain.setTargetValue (juce::Decibels::decibelsToGain (p ("level")));
    for (int i = 0; i < n; ++i)
    {
        const float g = outGain.getNextValue();
        for (int ch = 0; ch < numOut; ++ch)
            buffer.getWritePointer (ch)[i] *= g;
    }
    outputPeak.store (juce::jmax (outputPeak.load() * 0.9f, buffer.getMagnitude (0, n)));
}

bool UndertowAudioProcessor::loadImpulseResponse (const juce::File& file)
{
    if (! cab.loadFile (file))
        return false;
    irFile = file;
    apvts.state.setProperty ("irPath", file.getFullPathName(), nullptr);
    if (onIrChanged) onIrChanged();
    return true;
}

void UndertowAudioProcessor::useBuiltInCab()
{
    cab.loadBuiltIn();
    irFile = juce::File();
    apvts.state.setProperty ("irPath", juce::String(), nullptr);
    if (onIrChanged) onIrChanged();
}

juce::String UndertowAudioProcessor::getIrName() const
{
    return irFile == juce::File() ? juce::String ("Built-in cab (4x10 style)") : irFile.getFileName();
}

void UndertowAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void UndertowAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            const juce::String path = apvts.state.getProperty ("irPath").toString();
            if (path.isNotEmpty() && juce::File::isAbsolutePath (path) && juce::File (path).existsAsFile())
                loadImpulseResponse (juce::File (path));
            else
                useBuiltInCab();
        }
    }
}

juce::AudioProcessorEditor* UndertowAudioProcessor::createEditor()
{
    return new UndertowAudioProcessorEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new UndertowAudioProcessor();
}
