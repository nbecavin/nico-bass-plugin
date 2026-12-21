#pragma once
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <cmath>

// Stereo-linked feed-forward compressor with a soft knee, an RMS-ish detector
// and a program-dependent release. Tuned for bass: smooth and musical.
class BassCompressor
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        envDb = 0.0f;
        detector = 0.0f;
        detectorCoef = coef (10.0f); // 10 ms detector smoothing
        updateTimes();
    }

    void reset() { envDb = 0.0f; detector = 0.0f; }

    void setParameters (float thresholdDb, float ratio, float attackMs, float releaseMs, float makeupDb, float mix)
    {
        threshold = thresholdDb;
        ratioValue = juce::jmax (1.0f, ratio);
        if (! juce::exactlyEqual (attackMs, attack) || ! juce::exactlyEqual (releaseMs, release))
        {
            attack = attackMs;
            release = releaseMs;
            updateTimes();
        }
        makeup.setTargetValue (juce::Decibels::decibelsToGain (makeupDb));
        mixAmount.setTargetValue (mix);
    }

    void initSmoothers (double sampleRate)
    {
        makeup.reset (sampleRate, 0.05);
        mixAmount.reset (sampleRate, 0.05);
    }

    void process (juce::AudioBuffer<float>& buffer)
    {
        const int numCh = buffer.getNumChannels();
        const int n = buffer.getNumSamples();
        float maxGr = 0.0f;

        for (int i = 0; i < n; ++i)
        {
            // Linked detector: max of channels' squared signal
            float sq = 0.0f;
            for (int ch = 0; ch < numCh; ++ch)
            {
                const float s = buffer.getSample (ch, i);
                sq = juce::jmax (sq, s * s);
            }
            detector = sq + detectorCoef * (detector - sq);
            const float levelDb = 10.0f * std::log10 (detector + 1.0e-12f);

            // Soft-knee static curve -> desired gain reduction (positive dB)
            const float over = levelDb - threshold;
            float grTarget = 0.0f;
            const float slope = 1.0f - 1.0f / ratioValue;
            if (2.0f * over < -knee)        grTarget = 0.0f;
            else if (2.0f * over > knee)    grTarget = slope * over;
            else                            grTarget = slope * (over + knee * 0.5f) * (over + knee * 0.5f) / (2.0f * knee);

            // Ballistics
            const float c = grTarget > envDb ? attCoef : relCoef;
            envDb = grTarget + c * (envDb - grTarget);
            maxGr = juce::jmax (maxGr, envDb);

            const float gain = juce::Decibels::decibelsToGain (-envDb) * makeup.getNextValue();
            const float wet = mixAmount.getNextValue();

            for (int ch = 0; ch < numCh; ++ch)
            {
                const float dry = buffer.getSample (ch, i);
                buffer.setSample (ch, i, dry * (1.0f - wet) + dry * gain * wet);
            }
        }
        gainReductionDb.store (maxGr);
    }

    std::atomic<float> gainReductionDb { 0.0f };

private:
    float coef (float ms) const { return std::exp (-1.0f / (0.001f * ms * (float) fs)); }
    void updateTimes() { attCoef = coef (attack); relCoef = coef (release); }

    double fs = 44100.0;
    float threshold = -20.0f, ratioValue = 4.0f, attack = 10.0f, release = 120.0f, knee = 6.0f;
    float attCoef = 0.0f, relCoef = 0.0f, detectorCoef = 0.0f;
    float envDb = 0.0f, detector = 0.0f;
    juce::SmoothedValue<float> makeup { 1.0f }, mixAmount { 1.0f };
};
