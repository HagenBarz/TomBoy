#pragma once

#include <JuceHeader.h>
#include <cmath>
#include <cstdint>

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

    float processHighpass (float v0) noexcept
    {
        const float v3 = v0 - ic2eq;
        const float v1 = a1 * ic1eq + a2 * v3;
        const float v2 = ic2eq + a2 * ic1eq + a3 * v3;
        ic1eq = 2.0f * v1 - ic1eq;
        ic2eq = 2.0f * v2 - ic2eq;
        return v0 - k * v1 - v2;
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
        return (static_cast<float> (x & 0x00FFFFFFu) / 8388608.0f) - 1.0f;
    }
};

// Single hybrid Tom-Tom synthesizer voice
class TomVoice
{
public:
    void prepare (double newSampleRate, uint32_t noiseSeed) noexcept
    {
        sampleRate = static_cast<float> (juce::jmax (8000.0, newSampleRate));
        invSampleRate = 1.0f / sampleRate;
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
        ampEnv = 0.0f;
        pitchEnv = 0.0f;
        shellEnv = 0.0f;
        snapEnv = 0.0f;
        noiseEnv = 0.0f;
        attackEnv = 0.0f;
        clickFilter.reset();
        noiseFilter.reset();
    }

    void trigger (int sourceTomIndex,
                  int noteNumber,
                  float velocity,
                  float overrideFreqHz,
                  const TomParams& p) noexcept
    {
        active       = true;
        tomIndex     = sourceTomIndex;
        midiNote     = noteNumber;
        ageSamples   = 0;
        vel          = juce::jlimit (0.05f, 1.0f, velocity);
        velGain      = 0.25f + 0.75f * (vel * vel * 0.45f + vel * 0.55f);

        baseFreqHz   = (overrideFreqHz > 0.0f) ? overrideFreqHz : p.tuneHz;
        baseFreqHz   = juce::jlimit (28.0f, 1200.0f, baseFreqHz);

        // Snapshot voice timbre parameters at trigger; pan/level can also update smoothly
        sweepSemitones = p.sweep * (34.0f + 6.0f * vel); // Up to ~3+ octaves on hard hits
        shellAmount    = p.shell;
        snapAmount     = p.snap;
        noiseAmount    = p.noise;
        panValue       = p.pan;
        levelValue     = p.level;

        // Equal-power pan gains
        const float panAngle = (juce::jlimit (-1.0f, 1.0f, panValue) + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
        panL = std::cos (panAngle);
        panR = std::sin (panAngle);

        // Phase reset for consistent, punchy attack transient
        bodyPhase  = 0.0f;
        mode1Phase = 0.0f;
        mode2Phase = 0.0f;
        fmPhase    = 0.0f;

        // Envelope initial states
        ampEnv    = 1.0f;
        pitchEnv  = 1.0f;
        shellEnv  = 1.0f;
        snapEnv   = 1.0f;
        noiseEnv  = 1.0f;
        attackEnv = 0.0f;

        // Micro anti-click attack (~0.35 ms)
        attackStep = 1.0f / juce::jmax (1.0f, sampleRate * 0.00035f);

        // Exponential decay coefficients
        const float decaySec = juce::jlimit (0.035f, 2.0f, p.decayMs * 0.001f);
        ampDecayCoeff = std::exp (-6.2f / (decaySec * sampleRate));

        // Pitch sweep decays fast (18 ms .. 110 ms scaled by sweep & decay)
        const float pitchDecaySec = juce::jlimit (0.016f, 0.14f, 0.022f + p.sweep * 0.055f + decaySec * 0.06f);
        pitchDecayCoeff = std::exp (-5.5f / (pitchDecaySec * sampleRate));

        // Shell/overtone ring decays slightly faster than the fundamental body
        const float shellDecaySec = juce::jlimit (0.030f, 1.2f, decaySec * (0.48f + 0.30f * p.shell));
        shellDecayCoeff = std::exp (-6.5f / (shellDecaySec * sampleRate));

        // Stick click transient is very tight (2.5 ms .. 7 ms)
        const float snapDecaySec = 0.0025f + 0.0045f * (0.4f + 0.6f * p.snap);
        snapDecayCoeff = std::exp (-6.5f / (snapDecaySec * sampleRate));

        // Noise burst (Simmons / snare-wire / head air): 12 ms .. 140 ms
        const float noiseDecaySec = juce::jlimit (0.012f, 0.18f, 0.018f + p.noise * 0.085f + decaySec * 0.05f);
        noiseDecayCoeff = std::exp (-6.0f / (noiseDecaySec * sampleRate));

        // Configure transient & noise filters scaled by drum pitch & velocity
        clickFilter.reset();
        const float clickCutoff = juce::jlimit (900.0f, 5200.0f, baseFreqHz * 7.5f + 1200.0f + vel * 950.0f);
        clickFilter.setBandpass (clickCutoff, 2.4f, sampleRate);

        noiseFilter.reset();
        const float noiseCutoff = juce::jlimit (650.0f, 6500.0f, baseFreqHz * 5.0f + 900.0f + p.shell * 1400.0f);
        noiseFilter.setBandpass (noiseCutoff, 1.15f, sampleRate);
    }

    void updateLiveMix (float pan, float level) noexcept
    {
        panValue = pan;
        levelValue = level;
        const float panAngle = (juce::jlimit (-1.0f, 1.0f, panValue) + 1.0f) * 0.25f * juce::MathConstants<float>::pi;
        panL = std::cos (panAngle);
        panR = std::sin (panAngle);
    }

    void processSample (float& outL, float& outR) noexcept
    {
        if (! active)
            return;

        ++ageSamples;

        // Instantaneous pitch with exponential sweep
        const float freqMult = std::pow (2.0f, (sweepSemitones * pitchEnv) / 12.0f);
        const float instFreq = juce::jmin (sampleRate * 0.42f, baseFreqHz * freqMult);

        const float twoPi = juce::MathConstants<float>::twoPi;

        // Circular membrane Bessel overtone ratios (1.594 and 2.136) + subtle FM shell ring
        const float fmFreq    = instFreq * 1.594f;
        const float mode2Freq = instFreq * 2.136f;

        fmPhase += fmFreq * invSampleRate;
        if (fmPhase >= 1.0f) fmPhase -= 1.0f;

        const float fmOsc = std::sin (twoPi * fmPhase);
        const float fmIndex = shellAmount * shellAmount * 1.85f * shellEnv * (0.6f + 0.4f * vel);

        bodyPhase += instFreq * invSampleRate;
        if (bodyPhase >= 1.0f) bodyPhase -= 1.0f;

        // Analog body: phase-modulated sine + subtle 2nd harmonic warmth
        const float rawBody = std::sin (twoPi * bodyPhase + fmIndex * fmOsc);
        const float warmBody = rawBody + 0.14f * std::sin (twoPi * bodyPhase * 2.0f) * (0.25f + 0.75f * pitchEnv);

        // Modal membrane/shell overtones
        mode1Phase += (instFreq * 1.594f) * invSampleRate;
        if (mode1Phase >= 1.0f) mode1Phase -= 1.0f;

        mode2Phase += mode2Freq * invSampleRate;
        if (mode2Phase >= 1.0f) mode2Phase -= 1.0f;

        const float modalRing = (0.62f * std::sin (twoPi * mode1Phase)
                               + 0.38f * std::sin (twoPi * mode2Phase)) * shellEnv;

        const float bodyMix = warmBody * (1.0f - 0.18f * shellAmount)
                            + modalRing * (shellAmount * 0.65f);

        // Stick click transient (filtered impulse + sharp pitch-burst)
        const float noiseSample = noiseGen.nextFloat();
        const float snapSource  = (noiseSample * 0.75f + std::sin (twoPi * bodyPhase * 3.0f) * 0.45f) * snapEnv;
        const float snapSignal  = clickFilter.processBandpass (snapSource) * snapAmount * (1.45f + 0.7f * vel);

        // Simmons / acoustic head air noise burst
        const float noiseFiltered = noiseFilter.processBandpass (noiseSample);
        const float noiseSignal   = noiseFiltered * noiseEnv * noiseAmount * (0.95f + 0.45f * vel);

        // Smooth micro-attack to avoid hard step click
        if (attackEnv < 1.0f)
            attackEnv = juce::jmin (1.0f, attackEnv + attackStep);

        // Combine voice components
        float sample = (bodyMix * ampEnv + snapSignal + noiseSignal) * attackEnv * velGain * levelValue;

        // Gentle per-voice analog headroom rounding
        sample = std::tanh (sample * 1.05f) * 0.92f;

        outL += sample * panL;
        outR += sample * panR;

        // Advance envelopes
        ampEnv   *= ampDecayCoeff;
        pitchEnv *= pitchDecayCoeff;
        shellEnv *= shellDecayCoeff;
        snapEnv  *= snapDecayCoeff;
        noiseEnv *= noiseDecayCoeff;

        // Voice deactivation threshold
        if (ampEnv < 0.00025f && noiseEnv < 0.00025f && snapEnv < 0.00025f)
            active = false;
    }

    bool isActive() const noexcept       { return active; }
    int getTomIndex() const noexcept     { return tomIndex; }
    int getMidiNote() const noexcept     { return midiNote; }
    uint64_t getAge() const noexcept     { return ageSamples; }

private:
    float sampleRate    = 44100.0f;
    float invSampleRate = 1.0f / 44100.0f;

    bool active         = false;
    int tomIndex        = -1;
    int midiNote        = -1;
    uint64_t ageSamples = 0;

    float baseFreqHz     = 140.0f;
    float vel            = 1.0f;
    float velGain        = 1.0f;
    float sweepSemitones = 12.0f;
    float shellAmount    = 0.25f;
    float snapAmount     = 0.35f;
    float noiseAmount    = 0.12f;
    float panValue       = 0.0f;
    float levelValue     = 0.8f;
    float panL           = 0.7071f;
    float panR           = 0.7071f;

    float bodyPhase  = 0.0f;
    float mode1Phase = 0.0f;
    float mode2Phase = 0.0f;
    float fmPhase    = 0.0f;

    float ampEnv    = 0.0f;
    float pitchEnv  = 0.0f;
    float shellEnv  = 0.0f;
    float snapEnv   = 0.0f;
    float noiseEnv  = 0.0f;
    float attackEnv = 0.0f;

    float attackStep      = 0.05f;
    float ampDecayCoeff   = 0.999f;
    float pitchDecayCoeff = 0.99f;
    float shellDecayCoeff = 0.998f;
    float snapDecayCoeff  = 0.97f;
    float noiseDecayCoeff = 0.99f;

    SimpleSVF clickFilter;
    SimpleSVF noiseFilter;
    FastNoise noiseGen;
};

} // namespace tomboy
