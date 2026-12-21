#pragma once
#include <juce_dsp/juce_dsp.h>

using StereoIIR = juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>>;
using IIRCoefs = juce::dsp::IIR::Coefficients<float>;

// Clean boost placed before the drive: pushes the preamp harder and can
// colour the signal (Flat / Low-mid push / Bright).
class BoostStage
{
public:
    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        fs = spec.sampleRate;
        voiceFilter.prepare (spec);
        gain.reset (spec.sampleRate, 0.05);
        lastVoice = -1;
    }

    void reset() { voiceFilter.reset(); }

    void setParameters (float boostDb, int voice)
    {
        gain.setTargetValue (juce::Decibels::decibelsToGain (boostDb));
        if (voice != lastVoice)
        {
            lastVoice = voice;
            switch (voice)
            {
                case 1:  *voiceFilter.state = *IIRCoefs::makePeakFilter (fs, 500.0f, 0.8f, juce::Decibels::decibelsToGain (6.0f)); break;
                case 2:  *voiceFilter.state = *IIRCoefs::makeHighShelf (fs, 1200.0f, 0.7f, juce::Decibels::decibelsToGain (7.0f)); break;
                default: *voiceFilter.state = *IIRCoefs::makePeakFilter (fs, 1000.0f, 0.7f, 1.0f); break; // flat
            }
        }
    }

    void process (juce::dsp::AudioBlock<float> block)
    {
        juce::dsp::ProcessContextReplacing<float> ctx (block);
        voiceFilter.process (ctx);
        for (size_t i = 0; i < block.getNumSamples(); ++i)
        {
            const float g = gain.getNextValue();
            for (size_t ch = 0; ch < block.getNumChannels(); ++ch)
                block.getChannelPointer (ch)[i] *= g;
        }
    }

private:
    double fs = 44100.0;
    int lastVoice = -1;
    StereoIIR voiceFilter;
    juce::SmoothedValue<float> gain { 1.0f };
};

// Post-drive active EQ: Bass shelf, sweepable Mid, Treble shelf, Presence.
class ToneStack
{
public:
    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        fs = spec.sampleRate;
        bass.prepare (spec); mid.prepare (spec); treble.prepare (spec); presence.prepare (spec);
        lastBass = lastMid = lastMidFreq = lastTreble = lastPresence = -1000.0f;
    }

    void reset() { bass.reset(); mid.reset(); treble.reset(); presence.reset(); }

    void setParameters (float bassDb, float midDb, float midFreq, float trebleDb, float presenceDb)
    {
        using D = juce::Decibels;
        if (! juce::exactlyEqual (bassDb, lastBass))
            *bass.state = *IIRCoefs::makeLowShelf (fs, 90.0f, 0.65f, D::decibelsToGain (bassDb));
        if (! juce::exactlyEqual (midDb, lastMid) || ! juce::exactlyEqual (midFreq, lastMidFreq))
            *mid.state = *IIRCoefs::makePeakFilter (fs, midFreq, 0.9f, D::decibelsToGain (midDb));
        if (! juce::exactlyEqual (trebleDb, lastTreble))
            *treble.state = *IIRCoefs::makeHighShelf (fs, 2500.0f, 0.65f, D::decibelsToGain (trebleDb));
        if (! juce::exactlyEqual (presenceDb, lastPresence))
            *presence.state = *IIRCoefs::makePeakFilter (fs, 5500.0f, 0.7f, D::decibelsToGain (presenceDb));
        lastBass = bassDb; lastMid = midDb; lastMidFreq = midFreq; lastTreble = trebleDb; lastPresence = presenceDb;
    }

    void process (juce::dsp::AudioBlock<float> block)
    {
        juce::dsp::ProcessContextReplacing<float> ctx (block);
        bass.process (ctx); mid.process (ctx); treble.process (ctx); presence.process (ctx);
    }

private:
    double fs = 44100.0;
    StereoIIR bass, mid, treble, presence;
    float lastBass, lastMid, lastMidFreq, lastTreble, lastPresence;
};
