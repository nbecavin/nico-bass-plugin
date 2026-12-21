#pragma once
#include <juce_dsp/juce_dsp.h>
#include "EqStages.h"

// Cabinet stage: impulse-response convolution (user IR or a built-in
// synthetic 4x10-style cab), with low/high cut and dry/wet mix.
class CabStage
{
public:
    void prepare (const juce::dsp::ProcessSpec& spec)
    {
        fs = spec.sampleRate;
        convolution.prepare (spec);
        lowCut.prepare (spec);
        highCut.prepare (spec);
        dryBuffer.setSize ((int) spec.numChannels, (int) spec.maximumBlockSize, false, false, true);
        mix.reset (spec.sampleRate, 0.05);
        lastLow = lastHigh = -1.0f;
    }

    void reset() { convolution.reset(); lowCut.reset(); highCut.reset(); }

    // Thread-safe: may be called from the message thread.
    bool loadFile (const juce::File& file)
    {
        if (! file.existsAsFile())
            return false;
        convolution.loadImpulseResponse (file, juce::dsp::Convolution::Stereo::no,
                                         juce::dsp::Convolution::Trim::yes, 0,
                                         juce::dsp::Convolution::Normalise::yes);
        return true;
    }

    void loadBuiltIn()
    {
        constexpr double irRate = 48000.0;
        auto ir = makeBuiltInCab (irRate);
        convolution.loadImpulseResponse (std::move (ir), irRate, juce::dsp::Convolution::Stereo::no,
                                         juce::dsp::Convolution::Trim::no, juce::dsp::Convolution::Normalise::yes);
    }

    void setParameters (float mix01, float lowCutHz, float highCutHz)
    {
        mix.setTargetValue (mix01);
        if (! juce::exactlyEqual (lowCutHz, lastLow))
            *lowCut.state = *IIRCoefs::makeHighPass (fs, lowCutHz, 0.707f);
        if (! juce::exactlyEqual (highCutHz, lastHigh))
            *highCut.state = *IIRCoefs::makeLowPass (fs, juce::jmin (highCutHz, (float) fs * 0.45f), 0.707f);
        lastLow = lowCutHz; lastHigh = highCutHz;
    }

    void process (juce::AudioBuffer<float>& buffer)
    {
        const int n = buffer.getNumSamples();
        const int numCh = juce::jmin (buffer.getNumChannels(), dryBuffer.getNumChannels());
        for (int ch = 0; ch < numCh; ++ch)
            dryBuffer.copyFrom (ch, 0, buffer, ch, 0, n);

        juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), (size_t) numCh, (size_t) n);
        juce::dsp::ProcessContextReplacing<float> ctx (block);
        convolution.process (ctx);
        lowCut.process (ctx);
        highCut.process (ctx);

        if (mix.isSmoothing() || mix.getTargetValue() < 0.999f)
        {
            for (int i = 0; i < n; ++i)
            {
                const float m = mix.getNextValue();
                for (int ch = 0; ch < numCh; ++ch)
                {
                    auto* d = buffer.getWritePointer (ch);
                    d[i] = d[i] * m + dryBuffer.getSample (ch, i) * (1.0f - m);
                }
            }
        }
    }

    // A plausible closed-back bass cab response, built from filters applied to an impulse.
    static juce::AudioBuffer<float> makeBuiltInCab (double rate)
    {
        const int len = (int) (rate * 0.045); // 45 ms
        juce::AudioBuffer<float> ir (1, len);
        ir.clear();
        ir.setSample (0, 0, 1.0f);
        // A couple of early cabinet reflections
        ir.setSample (0, (int) (rate * 0.00045), 0.35f);
        ir.setSample (0, (int) (rate * 0.0011), -0.18f);
        ir.setSample (0, (int) (rate * 0.0023), 0.08f);

        using C = juce::dsp::IIR::Coefficients<float>;
        juce::dsp::IIR::Filter<float> filters[] = {
            juce::dsp::IIR::Filter<float> (C::makeHighPass (rate, 42.0, 0.9)),
            juce::dsp::IIR::Filter<float> (C::makePeakFilter (rate, 110.0, 0.9, juce::Decibels::decibelsToGain (4.0f))),
            juce::dsp::IIR::Filter<float> (C::makePeakFilter (rate, 420.0, 1.1, juce::Decibels::decibelsToGain (-5.0f))),
            juce::dsp::IIR::Filter<float> (C::makePeakFilter (rate, 1700.0, 1.4, juce::Decibels::decibelsToGain (3.5f))),
            juce::dsp::IIR::Filter<float> (C::makeLowPass (rate, 4200.0, 0.75)),
            juce::dsp::IIR::Filter<float> (C::makeLowPass (rate, 5200.0, 0.6)),
        };
        auto* d = ir.getWritePointer (0);
        for (auto& f : filters)
        {
            f.reset();
            for (int i = 0; i < len; ++i)
                d[i] = f.processSample (d[i]);
        }
        // Fade out the tail
        const int fade = len / 4;
        for (int i = 0; i < fade; ++i)
            d[len - fade + i] *= 1.0f - (float) i / (float) fade;
        return ir;
    }

private:
    double fs = 44100.0;
    juce::dsp::Convolution convolution;
    StereoIIR lowCut, highCut;
    juce::AudioBuffer<float> dryBuffer;
    juce::SmoothedValue<float> mix { 1.0f };
    float lastLow = -1.0f, lastHigh = -1.0f;
};
