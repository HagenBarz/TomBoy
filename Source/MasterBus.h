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

// Smooth C1-continuous Padé [3/2] tanh approximation (exact value 1.0 and slope 0.0 at |x| = 3)
inline float fastTanh (float x) noexcept
{
    if (x <= -3.0f) return -1.0f;
    if (x >=  3.0f) return  1.0f;
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

inline float softLimitSample (float x) noexcept
{
    constexpr float knee    = 0.88f;
    constexpr float invSpan = 1.0f / (1.0f - knee);
    const float ax = std::abs (x);
    if (ax <= knee)
        return x;
    const float excess  = (ax - knee) * invSpan;
    const float limited = knee + (1.0f - knee) * fastTanh (excess);
    return (x >= 0.0f) ? limited : -limited;
}

// Precomputed per-block parameters for MasterBus (avoids per-sample divisions & tanh(asym))
struct MasterBlockParams
{
    float punchAmount      = 0.0f;
    bool  hasPunch         = false;
    bool  hasDrive         = false;
    float preGain          = 1.0f;
    float asym             = 0.0f;
    float tanhAsym         = 0.0f;
    float compWet          = 0.0f;
    float dryWeight        = 1.0f;
    float outputGainLinear = 1.0f;

    static MasterBlockParams make (float punch, float drive, float outGainLin) noexcept
    {
        MasterBlockParams p;
        p.punchAmount      = punch;
        p.hasPunch         = (punch > 0.0001f);
        p.hasDrive         = (drive > 0.0001f);
        p.outputGainLinear = outGainLin;

        if (p.hasDrive)
        {
            p.preGain   = 1.0f + drive * drive * 7.5f + drive * 1.5f;
            p.asym      = 0.08f * drive;
            p.tanhAsym  = fastTanh (p.asym);
            const float comp = 1.0f / (1.0f + drive * 0.58f);
            const float wet  = juce::jmin (1.0f, drive * 1.8f);
            p.compWet   = comp * wet;
            p.dryWeight = 1.0f - wet;
        }
        return p;
    }
};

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

    bool isSilent() const noexcept
    {
        constexpr float eps = 1.0e-7f;
        return fastEnv < eps
            && slowEnv < eps
            && std::abs (dcPrevOutL) < eps
            && std::abs (dcPrevOutR) < eps
            && std::abs (dcPrevInL)  < eps
            && std::abs (dcPrevInR)  < eps;
    }

    void flushDenormals() noexcept
    {
        constexpr float eps = 1.0e-9f;
        if (fastEnv < eps)               fastEnv    = 0.0f;
        if (slowEnv < eps)               slowEnv    = 0.0f;
        if (std::abs (dcPrevOutL) < eps) dcPrevOutL = 0.0f;
        if (std::abs (dcPrevOutR) < eps) dcPrevOutR = 0.0f;
        if (std::abs (dcPrevInL)  < eps) dcPrevInL  = 0.0f;
        if (std::abs (dcPrevInR)  < eps) dcPrevInR  = 0.0f;
    }

    void processStereoSample (float& sampleL,
                              float& sampleR,
                              const MasterBlockParams& p) noexcept
    {
        // 1. DC Blocker (keeps sub pitch sweeps tight)
        const float hpL = sampleL - dcPrevInL + dcCoeff * dcPrevOutL;
        dcPrevInL  = sampleL;
        dcPrevOutL = hpL;

        const float hpR = sampleR - dcPrevInR + dcCoeff * dcPrevOutR;
        dcPrevInR  = sampleR;
        dcPrevOutR = hpR;

        float l = hpL;
        float r = hpR;

        // 2. Transient Punch Shaper
        if (p.hasPunch)
        {
            const float detector = juce::jmax (std::abs (l), std::abs (r));

            const float fastC = (detector > fastEnv) ? fastAttackCoeff : fastReleaseCoeff;
            fastEnv = fastC * fastEnv + (1.0f - fastC) * detector;

            const float slowC = (detector > slowEnv) ? slowAttackCoeff : slowReleaseCoeff;
            slowEnv = slowC * slowEnv + (1.0f - slowC) * detector;

            const float transient = fastEnv - slowEnv;
            if (transient > 0.0f)
            {
                const float punchGain = 1.0f + p.punchAmount * juce::jmin (2.4f, transient * 9.5f);
                l *= punchGain;
                r *= punchGain;
            }
        }
        else if (fastEnv > 0.0f || slowEnv > 0.0f)
        {
            fastEnv *= fastReleaseCoeff;
            slowEnv *= slowReleaseCoeff;
        }

        // 3. Analog Saturation / Drive (warm asymmetric soft clip with precomputed auto-gain)
        if (p.hasDrive)
        {
            const float satL = fastTanh ((l * p.preGain) + p.asym) - p.tanhAsym;
            const float satR = fastTanh ((r * p.preGain) + p.asym) - p.tanhAsym;

            l = l * p.dryWeight + satL * p.compWet;
            r = r * p.dryWeight + satR * p.compWet;
        }

        // 4. Master output gain + transparent safety ceiling
        sampleL = softLimitSample (l * p.outputGainLinear);
        sampleR = softLimitSample (r * p.outputGainLinear);
    }

private:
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

    bool isSilent() const noexcept
    {
        constexpr float eps = 1.0e-7f;
        return std::abs (dcPrevOutL) < eps
            && std::abs (dcPrevOutR) < eps
            && std::abs (dcPrevInL)  < eps
            && std::abs (dcPrevInR)  < eps;
    }

    void flushDenormals() noexcept
    {
        constexpr float eps = 1.0e-9f;
        if (std::abs (dcPrevOutL) < eps) dcPrevOutL = 0.0f;
        if (std::abs (dcPrevOutR) < eps) dcPrevOutR = 0.0f;
        if (std::abs (dcPrevInL)  < eps) dcPrevInL  = 0.0f;
        if (std::abs (dcPrevInR)  < eps) dcPrevInR  = 0.0f;
    }

    void processStereoSample (float& sampleL, float& sampleR) noexcept
    {
        const float hpL = sampleL - dcPrevInL + dcCoeff * dcPrevOutL;
        dcPrevInL  = sampleL;
        dcPrevOutL = hpL;

        const float hpR = sampleR - dcPrevInR + dcCoeff * dcPrevOutR;
        dcPrevInR  = sampleR;
        dcPrevOutR = hpR;

        sampleL = softLimitSample (hpL);
        sampleR = softLimitSample (hpR);
    }

private:
    float dcCoeff    = 0.997f;
    float dcPrevInL  = 0.0f;
    float dcPrevOutL = 0.0f;
    float dcPrevInR  = 0.0f;
    float dcPrevOutR = 0.0f;
};

} // namespace tomboy
