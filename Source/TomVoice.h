/*
  ==============================================================================

    TomBoy - TomVoice.h

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include <cmath>
#include <cstdint>
#include "MasterBus.h"

namespace tomboy
{

struct TomParams
{
    float tuneHz     = 140.0f; // Base fundamental frequency (40..450 Hz)
    float sweep      = 0.45f;  // Pitch envelope amount (0..1 -> 0..36 semitones)
    float decayMs    = 320.0f; // Amplitude decay time (40..1800 ms)
    float shell      = 0.25f;  // Shell/membrane overtones & FM (0..1)
    float snap       = 0.35f;  // Stick click / transient impulse (0..1)
    float noise      = 0.12f;  // Filtered noise burst (0..1)
    float pan        = 0.0f;   // Stereo pan (-1..+1)
    float level      = 0.8f;   // Output level (0..1)
};

// Lightweight state-variable bandpass/highpass filter for stick click & noise shaping
struct SimpleSVF
{
    float ic1eq = 0.0f;
    float ic2eq = 0.0f;
    float g     = 0.1f;
    float k     = 1.0f;
    float a1    = 0.0f;
    float a2    = 0.0f;
    float a3    = 0.0f;

    void reset() noexcept
    {
        ic1eq = 0.0f;
        ic2eq = 0.0f;
    }

    void setBandpass (float cutoffHz, float q, float sampleRate) noexcept
    {
        const float clampedFreq = juce::jlimit (40.0f, sampleRate * 0.44f, cutoffHz);
        g  = std::tan (juce::MathConstants<float>::pi * clampedFreq / sampleRate);
        k  = 1.0f / juce::jmax (0.3f, q);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }

    float processBandpass (float v0) noexcept
    {
        const float v3 = v0 - ic2eq;
        const float v1 = a1 * ic1eq + a2 * v3;
        const float v2 = ic2eq + a2 * ic1eq + a3 * v3;
        ic1eq = 2.0f * v1 - ic1eq;
        ic2eq = 2.0f * v2 - ic2eq;
        return v1 * k;
    }
};

// Fast deterministic xorshift32 noise generator (audio-thread safe, zero allocations)
struct FastNoise
{
    uint32_t state = 0x12345678u;

    void seed (uint32_t s) noexcept
    {
        state = (s == 0u) ? 0x6D2B79F5u : s;
    }

    float nextFloat() noexcept
    {
        uint32_t x = state;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        state = x;
        return (static_cast<float> (x & 0x00FFFFFFu) * (1.0f / 8388608.0f)) - 1.0f;
    }
};

// Single hybrid Tom-Tom synthesizer voice
class TomVoice
{
public:
    void prepare (double newSampleRate, uint32_t noiseSeed) noexcept
    {
        sampleRate    = static_cast<float> (juce::jmax (8000.0, newSampleRate));
        invSampleRate = 1.0f / sampleRate;
        maxInstFreq   = sampleRate * 0.42f;
        noiseGen.seed (noiseSeed);
        reset();
    }

    void reset() noexcept
    {
        active = false;
        tomIndex = -1;
        midiNote = -1;
        ageSamples = 0;
        bodyPhase = 0.0f;
        mode1Phase = 0.0f;
        mode2Phase = 0.0f;
        fmPhase = 0.0f;
        knockPhase = 0.0f;
        ampEnv = 0.0f;
        pitchEnv = 0.0f;
        tensionEnv = 0.0f;
        shellEnv = 0.0f;
        snapEnv = 0.0f;
        knockEnv = 0.0f;
        noiseEnv = 0.0f;
        attackEnv = 0.0f;
        bodyAttackEnv = 0.0f;
        clickFilter.reset();
        slapFilter.reset();
        noiseFilter.reset();
    }

    void trigger (int sourceTomIndex,
                  int noteNumber,
                  float velocity,
                  float overrideFreqHz,
                  const TomParams& p,
                  float humanizeAmount = 0.0f) noexcept
    {
        active       = true;
        tomIndex     = sourceTomIndex;
        midiNote     = noteNumber;
        ageSamples   = 0;
        vel          = juce::jlimit (0.015f, 1.0f, velocity);
        const float velSq = vel * vel;

        const float hum = juce::jlimit (0.0f, 1.0f, humanizeAmount);
        // Subtle per-hit organic variations (different stick impact position & angle on the drumhead)
        const float rPitch = (hum > 0.0005f) ? (noiseGen.nextFloat() * hum) : 0.0f;
        const float rTone  = (hum > 0.0005f) ? (noiseGen.nextFloat() * hum) : 0.0f;
        const float rShell = (hum > 0.0005f) ? (noiseGen.nextFloat() * hum) : 0.0f;
        const float rDecay = (hum > 0.0005f) ? (noiseGen.nextFloat() * hum) : 0.0f;
        const float rGain  = (hum > 0.0005f) ? (noiseGen.nextFloat() * hum) : 0.0f;
        const float rPhase = (hum > 0.0005f) ? (noiseGen.nextFloat() * hum) : 0.0f;

        // True percussion dynamic range (~36 dB across playable velocities) + subtle +/- 6% micro-level variation
        velGain      = std::pow (vel, 2.15f) * (1.0f + 0.06f * rGain);

        baseFreqHz   = (overrideFreqHz > 0.0f) ? overrideFreqHz : p.tuneHz;
        if (hum > 0.0005f)
            baseFreqHz *= std::exp2 (0.16f * rPitch * (1.0f / 12.0f));
        baseFreqHz   = juce::jlimit (28.0f, 1200.0f, baseFreqHz);

        // Non-linear drumhead tension modulation: harder strikes stretch the head farther,
        // raising the starting pitch and intensifying the pitch drop (scales with vel^2)
        const float sweepVelScale = 0.22f + 0.88f * (0.35f * vel + 0.65f * velSq);
        sweepSemitones   = p.sweep * 36.0f * sweepVelScale * (1.0f + 0.09f * rDecay);
        tensionSemitones = 2.4f * velSq * (1.0f + 0.12f * rPitch);

        const float shellAmt = juce::jlimit (0.0f, 1.0f, p.shell * (1.0f + 0.24f * rShell));
        const float snapAmt  = juce::jlimit (0.0f, 1.0f, p.snap  * (1.0f + 0.16f * rTone));
        const float noiseAmt = p.noise;

        // Precompute per-voice DSP gains once at trigger (avoids per-sample recomputation)
        hasShell    = (shellAmt > 0.0005f);
        fmGain      = shellAmt * shellAmt * 1.95f * (0.25f + 0.75f * vel);
        bodyWeight  = 1.0f - 0.18f * shellAmt;
        modalWeight = shellAmt * 0.65f;

        const float stickDrive = (0.10f * velSq) + snapAmt * (0.18f + 1.38f * velSq);
        knockGain   = stickDrive * 0.65f;
        clickGain   = stickDrive * 1.45f;
        slapGain    = stickDrive * (0.45f + 1.45f * velSq);
        hasStrike   = (stickDrive > 0.0005f);

        noiseGain   = noiseAmt * (0.45f + 0.95f * vel);
        hasNoise    = (noiseGain > 0.0005f);

        panValue   = p.pan;
        levelValue = p.level;
        velLevelGain = velGain * levelValue;

        const float panAngle = (juce::jlimit (-1.0f, 1.0f, panValue) + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
        panL = std::cos (panAngle);
        panR = std::sin (panAngle);

        // Keep fundamental phase at 0 for consistent low-end punch; subtly vary overtone/knock phases when humanizing
        bodyPhase  = 0.0f;
        mode1Phase = (hum > 0.001f) ? (0.5f * (rPhase + 1.0f) * hum * 0.45f) : 0.0f;
        mode2Phase = (hum > 0.001f) ? (0.5f * (rShell + 1.0f) * hum * 0.45f) : 0.0f;
        fmPhase    = (hum > 0.001f) ? (0.5f * (rTone  + 1.0f) * hum * 0.35f) : 0.0f;
        knockPhase = (hum > 0.001f) ? (0.5f * (rGain  + 1.0f) * hum * 0.25f) : 0.0f;

        // Envelope initial states
        ampEnv        = 1.0f;
        pitchEnv      = (sweepSemitones   > 0.002f) ? 1.0f : 0.0f;
        tensionEnv    = (tensionSemitones > 0.002f) ? 1.0f : 0.0f;
        shellEnv      = hasShell  ? 1.0f : 0.0f;
        snapEnv       = hasStrike ? 1.0f : 0.0f;
        knockEnv      = hasStrike ? 1.0f : 0.0f;
        noiseEnv      = hasNoise  ? 1.0f : 0.0f;
        attackEnv     = 0.0f;
        bodyAttackEnv = 0.0f;

        // Ultra-fast anti-DC edge for the stick strike (~0.08 ms), slightly softer bloom for body (~0.9 ms)
        attackStep     = 1.0f / juce::jmax (1.0f, sampleRate * 0.00008f);
        bodyAttackStep = 1.0f / juce::jmax (1.0f, sampleRate * 0.0009f);

        // Exponential decay coefficients (very soft taps decay slightly tighter than hard accents)
        const float decaySec = juce::jlimit (0.035f, 2.0f, p.decayMs * 0.001f * (0.78f + 0.24f * vel) * (1.0f + 0.10f * rDecay));
        ampDecayCoeff = std::exp (-6.2f / (decaySec * sampleRate));

        const float pitchVelTime  = 0.72f + 0.38f * vel;
        const float pitchDecaySec = juce::jlimit (0.014f, 0.16f, (0.022f + p.sweep * 0.055f + decaySec * 0.06f) * pitchVelTime);
        pitchDecayCoeff = std::exp (-5.5f / (pitchDecaySec * sampleRate));

        const float tensionDecaySec = juce::jlimit (0.065f, 0.26f, decaySec * 0.36f * (0.8f + 0.25f * vel));
        tensionDecayCoeff = std::exp (-5.0f / (tensionDecaySec * sampleRate));

        const float shellDecaySec = juce::jlimit (0.030f, 1.2f, decaySec * (0.48f + 0.30f * p.shell));
        shellDecayCoeff = std::exp (-6.5f / (shellDecaySec * sampleRate));

        // Dual-layer stick/mallet strike envelopes & filters
        if (hasStrike)
        {
            const float knockDecaySec = 0.0085f + 0.0055f * (0.4f + 0.6f * p.snap) * (0.8f + 0.3f * vel);
            knockDecayCoeff = std::exp (-6.0f / (knockDecaySec * sampleRate));
            knockFreqHz     = juce::jlimit (360.0f, 1350.0f, (baseFreqHz * 2.9f + 360.0f + vel * 240.0f) * (1.0f + 0.16f * rTone));

            const float snapDecaySec = 0.0040f + 0.0065f * (0.35f + 0.65f * p.snap) * (0.75f + 0.4f * vel);
            snapDecayCoeff = std::exp (-6.0f / (snapDecaySec * sampleRate));

            const float toneMult = 1.0f + 0.18f * rTone;
            clickFilter.reset();
            const float clickCutoff = juce::jlimit (850.0f, 4800.0f, (baseFreqHz * 5.2f + 820.0f + velSq * 1950.0f) * toneMult);
            clickFilter.setBandpass (clickCutoff, 1.15f, sampleRate);

            slapFilter.reset();
            const float slapCutoff = juce::jlimit (2100.0f, 7200.0f, (2100.0f + baseFreqHz * 3.0f + velSq * 2600.0f) * toneMult);
            slapFilter.setBandpass (slapCutoff, 0.85f, sampleRate);
        }

        if (hasNoise)
        {
            const float noiseDecaySec = juce::jlimit (0.012f, 0.18f, 0.018f + p.noise * 0.085f + decaySec * 0.05f);
            noiseDecayCoeff = std::exp (-6.0f / (noiseDecaySec * sampleRate));

            noiseFilter.reset();
            const float noiseCutoff = juce::jlimit (550.0f, 6800.0f, (baseFreqHz * 4.2f + 700.0f + p.shell * 1300.0f + vel * 700.0f) * (1.0f + 0.14f * rShell));
            noiseFilter.setBandpass (noiseCutoff, 1.15f, sampleRate);
        }
    }

    // Only recomputes pan trig when pan actually changes (zero cos/sin cost when idle!)
    void updateLiveMix (float pan, float level) noexcept
    {
        if (std::abs (pan - panValue) > 1.0e-5f)
        {
            panValue = pan;
            const float panAngle = (juce::jlimit (-1.0f, 1.0f, panValue) + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
            panL = std::cos (panAngle);
            panR = std::sin (panAngle);
        }
        levelValue   = level;
        velLevelGain = velGain * levelValue;
    }

    void processSample (float& outL, float& outR) noexcept
    {
        if (! active)
            return;

        const float sample = renderNextSample();
        outL += sample * panL;
        outR += sample * panR;
    }

    bool isActive() const noexcept       { return active; }
    int getTomIndex() const noexcept     { return tomIndex; }
    int getMidiNote() const noexcept     { return midiNote; }
    uint64_t getAge() const noexcept     { return ageSamples; }

private:
    float renderNextSample() noexcept
    {
        ++ageSamples;

        constexpr float twoPi = juce::MathConstants<float>::twoPi;
        constexpr float inv12 = 1.0f / 12.0f;
        constexpr float gate  = 0.0004f;

        // 1. Instantaneous pitch (skip exp2 completely once pitch & tension envelopes settle!)
        float instFreq = baseFreqHz;
        const float totalPitchSt = sweepSemitones * pitchEnv + tensionSemitones * tensionEnv;
        if (totalPitchSt > 0.002f)
        {
            instFreq = juce::jmin (maxInstFreq, baseFreqHz * std::exp2 (totalPitchSt * inv12));
            pitchEnv   *= pitchDecayCoeff;
            tensionEnv *= tensionDecayCoeff;
            if (pitchEnv   < 0.0001f) pitchEnv   = 0.0f;
            if (tensionEnv < 0.0001f) tensionEnv = 0.0f;
        }
        else
        {
            pitchEnv   = 0.0f;
            tensionEnv = 0.0f;
        }

        // 2. Analog body + gated circular-membrane shell overtones & FM
        bodyPhase += instFreq * invSampleRate;
        if (bodyPhase >= 1.0f) bodyPhase -= 1.0f;

        const float bodyRad  = twoPi * bodyPhase;
        const float harm2    = 0.14f * std::sin (bodyRad * 2.0f) * (0.25f + 0.75f * pitchEnv);
        float bodyMix        = 0.0f;

        if (shellEnv > gate)
        {
            const float fmStep = instFreq * 1.594f * invSampleRate;
            fmPhase += fmStep;
            if (fmPhase >= 1.0f) fmPhase -= 1.0f;

            const float fmMod   = (fmGain * shellEnv) * std::sin (twoPi * fmPhase);
            const float rawBody = std::sin (bodyRad + fmMod);

            mode1Phase += fmStep;
            if (mode1Phase >= 1.0f) mode1Phase -= 1.0f;

            mode2Phase += instFreq * 2.136f * invSampleRate;
            if (mode2Phase >= 1.0f) mode2Phase -= 1.0f;

            const float modalRing = (0.62f * std::sin (twoPi * mode1Phase)
                                   + 0.38f * std::sin (twoPi * mode2Phase)) * shellEnv;

            bodyMix = (rawBody + harm2) * bodyWeight + modalRing * modalWeight;
            shellEnv *= shellDecayCoeff;
            if (shellEnv <= gate) shellEnv = 0.0f;
        }
        else
        {
            bodyMix = (std::sin (bodyRad) + harm2) * bodyWeight;
        }

        // 3. Gated dual-layer Stick / Mallet Strike & Noise (skipped during ~95% of tail!)
        float strikeAndNoise = 0.0f;

        if (knockEnv > gate)
        {
            const float instKnockFreq = knockFreqHz * (0.65f + 0.75f * knockEnv);
            knockPhase += instKnockFreq * invSampleRate;
            if (knockPhase >= 1.0f) knockPhase -= 1.0f;

            strikeAndNoise += std::sin (twoPi * knockPhase) * (knockEnv * knockGain);
            knockEnv *= knockDecayCoeff;
            if (knockEnv <= gate) knockEnv = 0.0f;
        }

        const bool snapActive  = (snapEnv  > gate);
        const bool noiseActive = (noiseEnv > gate);

        if (snapActive || noiseActive)
        {
            const float noiseSample = noiseGen.nextFloat();

            if (snapActive)
            {
                const float midClick   = clickFilter.processBandpass (noiseSample) * snapEnv;
                const float brightSlap = slapFilter.processBandpass (noiseSample) * (snapEnv * snapEnv);
                strikeAndNoise += midClick * clickGain + brightSlap * slapGain;

                snapEnv *= snapDecayCoeff;
                if (snapEnv <= gate) snapEnv = 0.0f;
            }

            if (noiseActive)
            {
                strikeAndNoise += noiseFilter.processBandpass (noiseSample) * (noiseEnv * noiseGain);
                noiseEnv *= noiseDecayCoeff;
                if (noiseEnv <= gate) noiseEnv = 0.0f;
            }
        }

        // 4. Separate micro-attacks: stick hits immediately, body blooms ~0.9 ms behind it
        if (attackEnv < 1.0f)
            attackEnv = juce::jmin (1.0f, attackEnv + attackStep);
        if (bodyAttackEnv < 1.0f)
            bodyAttackEnv = juce::jmin (1.0f, bodyAttackEnv + bodyAttackStep);

        const float combined = (bodyMix * (ampEnv * bodyAttackEnv) + strikeAndNoise * attackEnv) * velLevelGain;

        // Gentle per-voice analog headroom rounding (C1 fastTanh)
        const float sample = fastTanh (combined * 1.05f) * 0.92f;

        ampEnv *= ampDecayCoeff;
        if (ampEnv < 0.00025f && noiseEnv == 0.0f && snapEnv == 0.0f && knockEnv == 0.0f)
            active = false;

        return sample;
    }

    float sampleRate    = 44100.0f;
    float invSampleRate = 1.0f / 44100.0f;
    float maxInstFreq   = 18522.0f;

    bool active         = false;
    int tomIndex        = -1;
    int midiNote        = -1;
    uint64_t ageSamples = 0;

    float baseFreqHz       = 140.0f;
    float vel              = 1.0f;
    float velGain          = 1.0f;
    float velLevelGain     = 0.8f;
    float sweepSemitones   = 12.0f;
    float tensionSemitones = 0.0f;
    float panValue         = 0.0f;
    float levelValue       = 0.8f;
    float panL             = 0.7071f;
    float panR             = 0.7071f;

    // Trigger-precomputed gains
    bool  hasShell    = true;
    bool  hasStrike   = true;
    bool  hasNoise    = false;
    float fmGain      = 0.0f;
    float bodyWeight  = 1.0f;
    float modalWeight = 0.0f;
    float knockGain   = 0.0f;
    float clickGain   = 0.0f;
    float slapGain    = 0.0f;
    float noiseGain   = 0.0f;

    float bodyPhase   = 0.0f;
    float mode1Phase  = 0.0f;
    float mode2Phase  = 0.0f;
    float fmPhase     = 0.0f;
    float knockPhase  = 0.0f;
    float knockFreqHz = 680.0f;

    float ampEnv        = 0.0f;
    float pitchEnv      = 0.0f;
    float tensionEnv    = 0.0f;
    float shellEnv      = 0.0f;
    float knockEnv      = 0.0f;
    float snapEnv       = 0.0f;
    float noiseEnv      = 0.0f;
    float attackEnv     = 0.0f;
    float bodyAttackEnv = 0.0f;

    float attackStep        = 0.05f;
    float bodyAttackStep    = 0.02f;
    float ampDecayCoeff     = 0.999f;
    float pitchDecayCoeff   = 0.99f;
    float tensionDecayCoeff = 0.995f;
    float shellDecayCoeff   = 0.998f;
    float knockDecayCoeff   = 0.985f;
    float snapDecayCoeff    = 0.97f;
    float noiseDecayCoeff   = 0.99f;

    SimpleSVF clickFilter;
    SimpleSVF slapFilter;
    SimpleSVF noiseFilter;
    FastNoise noiseGen;
};

} // namespace tomboy
