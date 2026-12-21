#pragma once
#include <juce_dsp/juce_dsp.h>
#include <cmath>

// Tube-flavoured bass overdrive, in the spirit of classic bass DI preamps
// (original design). The driven path is pre-emphasised, saturated by two
// asymmetric stages at 4x oversampling, de-emphasised, then blended with the
// latency-aligned clean signal so the low end stays solid.
class DriveStage
{
public:
    using Duplicated = juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>>;

    void prepare (double sampleRate, int maxBlockSize, int numChannels)
    {
        fs = sampleRate;
        channels = numChannels;

        oversampling = std::make_unique<juce::dsp::Oversampling<float>> (
            (size_t) numChannels, 2, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
        oversampling->initProcessing ((size_t) maxBlockSize);
        latency = (int) std::lround (oversampling->getLatencyInSamples());

        const juce::dsp::ProcessSpec spec { sampleRate, (juce::uint32) maxBlockSize, (juce::uint32) numChannels };
        const juce::dsp::ProcessSpec osSpec { sampleRate * 4.0, (juce::uint32) maxBlockSize * 4, (juce::uint32) numChannels };

        dryDelay.setMaximumDelayInSamples (juce::jmax (1, latency + 1));
        dryDelay.prepare (spec);
        dryDelay.setDelay ((float) latency);

        using C = juce::dsp::IIR::Coefficients<float>;
        preHpf.prepare (spec);
        *preHpf.state = *C::makeHighPass (sampleRate, 55.0f, 0.707f);
        preEmph.prepare (spec);
        *preEmph.state = *C::makeHighShelf (sampleRate, 650.0f, 0.6f, juce::Decibels::decibelsToGain (7.0f));

        // Fizz control runs at the oversampled rate, before decimation
        osLowpass.prepare (osSpec);
        *osLowpass.state = *C::makeLowPass (sampleRate * 4.0, 7500.0f, 0.6f);

        deEmph.prepare (spec);
        *deEmph.state = *C::makeHighShelf (sampleRate, 650.0f, 0.6f, juce::Decibels::decibelsToGain (-7.0f));
        dcBlock.prepare (spec);
        *dcBlock.state = *C::makeHighPass (sampleRate, 18.0f, 0.707f);

        driveBuffer.setSize (numChannels, maxBlockSize, false, false, true);
        dryBuffer.setSize (numChannels, maxBlockSize, false, false, true);

        driveGain.reset (sampleRate, 0.05);
        compensation.reset (sampleRate, 0.05);
        blend.reset (sampleRate, 0.05);
        reset();
    }

    void reset()
    {
        if (oversampling) oversampling->reset();
        dryDelay.reset();
        preHpf.reset(); preEmph.reset(); osLowpass.reset(); deEmph.reset(); dcBlock.reset();
    }

    int getLatencySamples() const { return latency; }

    // drive01: 0..1, blend01: 0 = clean, 1 = fully driven
    void setParameters (float drive01, float blend01)
    {
        const float driveDb = 40.0f * drive01;
        driveGain.setTargetValue (juce::Decibels::decibelsToGain (driveDb));
        compensation.setTargetValue (juce::Decibels::decibelsToGain (-0.3f * driveDb));
        blend.setTargetValue (blend01);
    }

    void process (juce::AudioBuffer<float>& buffer)
    {
        const int n = buffer.getNumSamples();
        const int numCh = juce::jmin (buffer.getNumChannels(), channels);

        for (int ch = 0; ch < numCh; ++ch)
        {
            driveBuffer.copyFrom (ch, 0, buffer, ch, 0, n);
            dryBuffer.copyFrom (ch, 0, buffer, ch, 0, n);
        }

        // Clean path: delayed by the oversampling latency so the blend doesn't comb-filter
        {
            juce::dsp::AudioBlock<float> dryBlock (dryBuffer.getArrayOfWritePointers(), (size_t) numCh, (size_t) n);
            dryDelay.process (juce::dsp::ProcessContextReplacing<float> (dryBlock));
        }

        juce::dsp::AudioBlock<float> block (driveBuffer.getArrayOfWritePointers(), (size_t) numCh, (size_t) n);
        juce::dsp::ProcessContextReplacing<float> ctx (block);
        preHpf.process (ctx);
        preEmph.process (ctx);

        // Drive gain at base rate (smoothed)
        for (int i = 0; i < n; ++i)
        {
            const float g = driveGain.getNextValue();
            for (int ch = 0; ch < numCh; ++ch)
                driveBuffer.getWritePointer (ch)[i] *= g;
        }

        auto osBlock = oversampling->processSamplesUp (block);
        for (size_t ch = 0; ch < osBlock.getNumChannels(); ++ch)
        {
            auto* d = osBlock.getChannelPointer (ch);
            for (size_t i = 0; i < osBlock.getNumSamples(); ++i)
                d[i] = shape (d[i]);
        }
        juce::dsp::ProcessContextReplacing<float> osCtx (osBlock);
        osLowpass.process (osCtx);
        oversampling->processSamplesDown (block);

        deEmph.process (ctx);
        dcBlock.process (ctx);

        for (int i = 0; i < n; ++i)
        {
            const float comp = compensation.getNextValue();
            const float b = blend.getNextValue();
            // Equal-power-ish crossfade
            const float wetG = std::sin (b * juce::MathConstants<float>::halfPi);
            const float dryG = std::cos (b * juce::MathConstants<float>::halfPi);
            for (int ch = 0; ch < numCh; ++ch)
                buffer.getWritePointer (ch)[i] = dryBuffer.getSample (ch, i) * dryG
                                               + driveBuffer.getSample (ch, i) * comp * wetG;
        }
    }

private:
    static float shape (float x)
    {
        // Stage 1: biased tanh -> asymmetric, even-harmonic "tube" grit
        constexpr float bias = 0.25f;
        static const float tanhBias = std::tanh (bias);
        const float y1 = std::tanh (x + bias) - tanhBias;
        // Stage 2: gentle symmetric soft clip for the compressed, "solid state into tube" edge
        const float x2 = 1.6f * y1;
        const float y2 = x2 / std::sqrt (1.0f + x2 * x2);
        return 0.9f * y2;
    }

    double fs = 44100.0;
    int channels = 2, latency = 0;
    std::unique_ptr<juce::dsp::Oversampling<float>> oversampling;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> dryDelay { 64 };
    Duplicated preHpf, preEmph, osLowpass, deEmph, dcBlock;
    juce::AudioBuffer<float> driveBuffer, dryBuffer;
    juce::SmoothedValue<float> driveGain { 1.0f }, compensation { 1.0f }, blend { 0.5f };
};
