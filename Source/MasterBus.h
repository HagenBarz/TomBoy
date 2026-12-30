/*
  ==============================================================================

    TomBoy - MasterBus.h

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include <cmath>

namespace tomboy
{

// Master stereo bus: Transient Punch Shaper + Analog Drive/Saturation + DC Blocker + Soft Limiter
// (Deliberately no reverb per specification)
class MasterBus
{
public:
    void prepare (double newSampleRate) noexcept
    {
        sampleRate = static_cast<float> (juce::jmax (8000.0, newSampleRate));

        // Dual envelope followers for transient shaper (linked stereo detection)
        fastAttackCoeff  = std::exp (-1.0f / (0.0008f * sampleRate)); // 0.8 ms
        fastReleaseCoeff = std::exp (-1.0f / (0.028f  * sampleRate)); // 28 ms
        slowAttackCoeff  = std::exp (-1.0f / (0.032f  * sampleRate)); // 32 ms
        slowReleaseCoeff = std::exp (-1.0f / (0.120f  * sampleRate)); // 120 ms

        // 20 Hz DC-blocking high-pass filter coefficient
        dcCoeff = std::exp (-juce::MathConstants<float>::twoPi * 20.0f / sampleRate);

        reset();
    }

    void reset() noexcept
    {
        fastEnv = 0.0f;
        slowEnv = 0.0f;
        dcPrevInL = dcPrevOutL = 0.0f;
        dcPrevInR = dcPrevOutR = 0.0f;
    }

    void processStereoSample (float& sampleL,
                              float& sampleR,
                              float punchAmount,
                              float driveAmount,
                              float outputGainLinear) noexcept
    {
        // 1. DC Blocker (keeps sub pitch sweeps tight)
        const float hpL = sampleL - dcPrevInL + dcCoeff * dcPrevOutL;
        dcPrevInL = sampleL;
        dcPrevOutL = hpL;

        const float hpR = sampleR - dcPrevInR + dcCoeff * dcPrevOutR;
        dcPrevInR = sampleR;
        dcPrevOutR = hpR;

        float l = hpL;
        float r = hpR;

        // 2. Transient Punch Shaper
        const float detector = juce::jmax (std::abs (l), std::abs (r));

        if (detector > fastEnv)
            fastEnv = fastAttackCoeff * fastEnv + (1.0f - fastAttackCoeff) * detector;
        else
            fastEnv = fastReleaseCoeff * fastEnv + (1.0f - fastReleaseCoeff) * detector;

        if (detector > slowEnv)
            slowEnv = slowAttackCoeff * slowEnv + (1.0f - slowAttackCoeff) * detector;
        else
            slowEnv = slowReleaseCoeff * slowEnv + (1.0f - slowReleaseCoeff) * detector;

        if (punchAmount > 0.0001f)
        {
            const float transient = juce::jmax (0.0f, fastEnv - slowEnv);
            // Boost attack transients musically (+0 dB to ~+10 dB peak push)
            const float punchGain = 1.0f + punchAmount * juce::jmin (2.4f, transient * 9.5f);
            l *= punchGain;
            r *= punchGain;
        }

        // 3. Analog Saturation / Drive (warm asymmetric soft clip with auto-gain compensation)
        if (driveAmount > 0.0001f)
        {
            const float preGain = 1.0f + driveAmount * driveAmount * 7.5f + driveAmount * 1.5f;
            const float asym    = 0.08f * driveAmount;
            const float comp    = 1.0f / (1.0f + driveAmount * 0.58f);

            const float satL = std::tanh ((l * preGain) + asym) - std::tanh (asym);
            const float satR = std::tanh ((r * preGain) + asym) - std::tanh (asym);

            // Blend dry/wet slightly at low drive for smooth transition
            const float wet = juce::jmin (1.0f, driveAmount * 1.8f);
            l = l * (1.0f - wet) + (satL * comp) * wet;
            r = r * (1.0f - wet) + (satR * comp) * wet;
        }

        // 4. Master output gain + transparent safety ceiling
        l *= outputGainLinear;
        r *= outputGainLinear;

        sampleL = softLimit (l);
        sampleR = softLimit (r);
    }

private:
    static float softLimit (float x) noexcept
    {
        constexpr float knee = 0.88f;
        const float ax = std::abs (x);
        if (ax <= knee)
            return x;
        const float excess = (ax - knee) / (1.0f - knee);
        const float limited = knee + (1.0f - knee) * std::tanh (excess);
        return (x >= 0.0f) ? limited : -limited;
    }

    float sampleRate       = 44100.0f;
    float fastAttackCoeff  = 0.9f;
    float fastReleaseCoeff = 0.99f;
    float slowAttackCoeff  = 0.99f;
    float slowReleaseCoeff = 0.999f;
    float dcCoeff          = 0.997f;

    float fastEnv = 0.0f;
    float slowEnv = 0.0f;

    float dcPrevInL  = 0.0f;
    float dcPrevOutL = 0.0f;
    float dcPrevInR  = 0.0f;
    float dcPrevOutR = 0.0f;
};

// Lightweight stereo direct-out conditioning (20 Hz DC blocker + transparent soft limiter)
class StereoDirectOutBus
{
public:
    void prepare (double newSampleRate) noexcept
    {
        const float sr = static_cast<float> (juce::jmax (8000.0, newSampleRate));
        dcCoeff = std::exp (-juce::MathConstants<float>::twoPi * 20.0f / sr);
        reset();
    }

    void reset() noexcept
    {
        dcPrevInL = dcPrevOutL = 0.0f;
        dcPrevInR = dcPrevOutR = 0.0f;
    }

    void processStereoSample (float& sampleL, float& sampleR) noexcept
    {
        const float hpL = sampleL - dcPrevInL + dcCoeff * dcPrevOutL;
        dcPrevInL  = sampleL;
        dcPrevOutL = hpL;

        const float hpR = sampleR - dcPrevInR + dcCoeff * dcPrevOutR;
        dcPrevInR  = sampleR;
        dcPrevOutR = hpR;

        sampleL = softLimit (hpL);
        sampleR = softLimit (hpR);
    }

private:
    static float softLimit (float x) noexcept
    {
        constexpr float knee = 0.88f;
        const float ax = std::abs (x);
        if (ax <= knee)
            return x;
        const float excess  = (ax - knee) / (1.0f - knee);
        const float limited = knee + (1.0f - knee) * std::tanh (excess);
        return (x >= 0.0f) ? limited : -limited;
    }

    float dcCoeff    = 0.997f;
    float dcPrevInL  = 0.0f;
    float dcPrevOutL = 0.0f;
    float dcPrevInR  = 0.0f;
    float dcPrevOutR = 0.0f;
};

} // namespace tomboy
