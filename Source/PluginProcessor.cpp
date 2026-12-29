#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
constexpr const char* kTomNames[TomBoyAudioProcessor::kNumToms]      = { "HIGH", "MID", "LOW", "FLOOR" };
constexpr const char* kTomMidiLabels[TomBoyAudioProcessor::kNumToms] = { "D2",   "B1",  "A1",  "F1"    };

inline void atomicUpdateMax (std::atomic<float>& target, float candidate) noexcept
{
    float prev = target.load (std::memory_order_relaxed);
    while (candidate > prev && ! target.compare_exchange_weak (prev, candidate, std::memory_order_relaxed))
    {
    }
}
} // namespace

//==============================================================================
juce::String TomBoyAudioProcessor::makeTomParamId (int tomIndex, const char* suffix)
{
    return "tom" + juce::String (tomIndex) + "_" + suffix;
}

const char* TomBoyAudioProcessor::getTomName (int tomIndex) noexcept
{
    return kTomNames[juce::jlimit (0, kNumToms - 1, tomIndex)];
}

const char* TomBoyAudioProcessor::getTomMidiLabel (int tomIndex) noexcept
{
    return kTomMidiLabels[juce::jlimit (0, kNumToms - 1, tomIndex)];
}

juce::AudioProcessorValueTreeState::ParameterLayout TomBoyAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    const auto& initPreset = tomboy::PresetManager::getFactoryPresets()[0];

    auto pctFormat = [] (float v, int)
    {
        return juce::String (juce::roundToInt (v * 100.0f)) + "%";
    };

    auto panFormat = [] (float v, int)
    {
        const int pct = juce::roundToInt (v * 100.0f);
        if (std::abs (pct) <= 1)
            return juce::String ("C");
        return (pct < 0) ? ("L" + juce::String (-pct)) : ("R" + juce::String (pct));
    };

    auto hzFormat = [] (float v, int)
    {
        return juce::String (juce::roundToInt (v)) + " Hz";
    };

    auto msFormat = [] (float v, int)
    {
        return juce::String (juce::roundToInt (v)) + " ms";
    };

    auto dbFormat = [] (float v, int)
    {
        return juce::String (v, 1) + " dB";
    };

    for (int t = 0; t < kNumToms; ++t)
    {
        const juce::String namePrefix = juce::String (kTomNames[t]) + " ";
        const auto& def = initPreset.toms[static_cast<size_t> (t)];

        juce::NormalisableRange<float> tuneRange (40.0f, 450.0f, 0.1f);
        tuneRange.setSkewForCentre (145.0f);

        juce::NormalisableRange<float> decayRange (40.0f, 1800.0f, 1.0f);
        decayRange.setSkewForCentre (340.0f);

        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID (makeTomParamId (t, "tune"), 1),
            namePrefix + "Tune", tuneRange, def.tuneHz,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (hzFormat)));

        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID (makeTomParamId (t, "sweep"), 1),
            namePrefix + "Sweep", juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), def.sweep,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (pctFormat)));

        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID (makeTomParamId (t, "decay"), 1),
            namePrefix + "Decay", decayRange, def.decayMs,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (msFormat)));

        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID (makeTomParamId (t, "shell"), 1),
            namePrefix + "Shell", juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), def.shell,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (pctFormat)));

        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID (makeTomParamId (t, "snap"), 1),
            namePrefix + "Snap", juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), def.snap,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (pctFormat)));

        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID (makeTomParamId (t, "noise"), 1),
            namePrefix + "Noise", juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), def.noise,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (pctFormat)));

        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID (makeTomParamId (t, "pan"), 1),
            namePrefix + "Pan", juce::NormalisableRange<float> (-1.0f, 1.0f, 0.01f), def.pan,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (panFormat)));

        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID (makeTomParamId (t, "level"), 1),
            namePrefix + "Level", juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), def.level,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction (pctFormat)));
    }

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID ("play_mode", 1),
        "Play Mode",
        juce::StringArray { "Kit", "Chromatic" },
        0));

    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID ("chrom_tom", 1),
        "Chromatic Source",
        juce::StringArray { "High", "Mid", "Low", "Floor" },
        0));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("master_punch", 1),
        "Master Punch", juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), initPreset.masterPunch,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (pctFormat)));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("master_drive", 1),
        "Master Drive", juce::NormalisableRange<float> (0.0f, 1.0f, 0.001f), initPreset.masterDrive,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (pctFormat)));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID ("master_level", 1),
        "Master Level", juce::NormalisableRange<float> (-24.0f, 6.0f, 0.1f), initPreset.masterLevelDb,
        juce::AudioParameterFloatAttributes().withStringFromValueFunction (dbFormat)));

    return { params.begin(), params.end() };
}

//==============================================================================
TomBoyAudioProcessor::TomBoyAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
    : AudioProcessor (BusesProperties()
                     #if ! JucePlugin_IsMidiEffect
                      #if ! JucePlugin_IsSynth
                       .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                      #endif
                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                     #endif
                       ),
#else
    :
#endif
      apvts (*this, nullptr, "TOMBOY_STATE", createParameterLayout())
{
    for (int t = 0; t < kNumToms; ++t)
    {
        auto& p = tomParamPtrs[static_cast<size_t> (t)];
        p.tune  = apvts.getRawParameterValue (makeTomParamId (t, "tune"));
        p.sweep = apvts.getRawParameterValue (makeTomParamId (t, "sweep"));
        p.decay = apvts.getRawParameterValue (makeTomParamId (t, "decay"));
        p.shell = apvts.getRawParameterValue (makeTomParamId (t, "shell"));
        p.snap  = apvts.getRawParameterValue (makeTomParamId (t, "snap"));
        p.noise = apvts.getRawParameterValue (makeTomParamId (t, "noise"));
        p.pan   = apvts.getRawParameterValue (makeTomParamId (t, "pan"));
        p.level = apvts.getRawParameterValue (makeTomParamId (t, "level"));

        uiTriggerVel[static_cast<size_t> (t)].store (0.0f, std::memory_order_relaxed);
        tomVisualPeak[static_cast<size_t> (t)].store (0.0f, std::memory_order_relaxed);
    }

    playModePtr    = apvts.getRawParameterValue ("play_mode");
    chromTomPtr    = apvts.getRawParameterValue ("chrom_tom");
    masterPunchPtr = apvts.getRawParameterValue ("master_punch");
    masterDrivePtr = apvts.getRawParameterValue ("master_drive");
    masterLevelPtr = apvts.getRawParameterValue ("master_level");

    presetManager.initialize();
}

TomBoyAudioProcessor::~TomBoyAudioProcessor() = default;

//==============================================================================
const juce::String TomBoyAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool TomBoyAudioProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool TomBoyAudioProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool TomBoyAudioProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double TomBoyAudioProcessor::getTailLengthSeconds() const
{
    return 1.8;
}

int TomBoyAudioProcessor::getNumPrograms()
{
    return juce::jmax (1, presetManager.getNumPresets());
}

int TomBoyAudioProcessor::getCurrentProgram()
{
    const int idx = presetManager.getCurrentPresetIndex();
    return (idx >= 0) ? idx : 0;
}

void TomBoyAudioProcessor::setCurrentProgram (int index)
{
    loadPresetByIndex (index);
}

const juce::String TomBoyAudioProcessor::getProgramName (int index)
{
    return presetManager.getPresetDisplayPath (index);
}

void TomBoyAudioProcessor::changeProgramName (int, const juce::String&)
{
}

bool TomBoyAudioProcessor::loadPresetByIndex (int index)
{
    return presetManager.loadPresetByIndex (apvts, index);
}

bool TomBoyAudioProcessor::saveCurrentPresetToFile (const juce::File& file)
{
    return presetManager.savePresetToFile (apvts, file);
}

//==============================================================================
void TomBoyAudioProcessor::prepareToPlay (double sampleRate, int /*samplesPerBlock*/)
{
    for (int i = 0; i < kNumVoices; ++i)
        voices[static_cast<size_t> (i)].prepare (sampleRate, 0x9E3779B9u ^ (static_cast<uint32_t> (i) * 2654435761u + 17u));

    masterBus.prepare (sampleRate);
}

void TomBoyAudioProcessor::releaseResources()
{
    for (auto& v : voices)
        v.reset();
    masterBus.reset();
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool TomBoyAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
   #if JucePlugin_IsMidiEffect
    juce::ignoreUnused (layouts);
    return true;
   #else
    if (layouts.getMainOutputChannelSet() != juce::AudioChannelSet::mono()
     && layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;

   #if ! JucePlugin_IsSynth
    if (layouts.getMainOutputChannelSet() != layouts.getMainInputChannelSet())
        return false;
   #endif

    return true;
   #endif
}
#endif

//==============================================================================
tomboy::TomParams TomBoyAudioProcessor::readTomParams (int tomIndex) const noexcept
{
    const auto& ptrs = tomParamPtrs[static_cast<size_t> (juce::jlimit (0, kNumToms - 1, tomIndex))];
    tomboy::TomParams p;
    p.tuneHz  = ptrs.tune->load  (std::memory_order_relaxed);
    p.sweep   = ptrs.sweep->load (std::memory_order_relaxed);
    p.decayMs = ptrs.decay->load (std::memory_order_relaxed);
    p.shell   = ptrs.shell->load (std::memory_order_relaxed);
    p.snap    = ptrs.snap->load  (std::memory_order_relaxed);
    p.noise   = ptrs.noise->load (std::memory_order_relaxed);
    p.pan     = ptrs.pan->load   (std::memory_order_relaxed);
    p.level   = ptrs.level->load (std::memory_order_relaxed);
    return p;
}

int TomBoyAudioProcessor::mapMidiNoteToKitTom (int midiNote) noexcept
{
    // Standard General MIDI Tom mapping:
    // 50 (D2)        -> High Tom  (0)
    // 47 (B1), 48(C2)-> Mid Tom   (1)
    // 45 (A1)        -> Low Tom   (2)
    // 41 (F1), 43(G1)-> Floor Tom (3)
    switch (midiNote)
    {
        case 50: return 0;
        case 48:
        case 47: return 1;
        case 45: return 2;
        case 43:
        case 41: return 3;
        default: return -1;
    }
}

void TomBoyAudioProcessor::triggerVoice (int tomIndex, int midiNote, float velocity, float overrideFreqHz) noexcept
{
    const int clampedTom = juce::jlimit (0, kNumToms - 1, tomIndex);
    const auto params = readTomParams (clampedTom);

    tomboy::TomVoice* chosen = nullptr;
    for (auto& v : voices)
    {
        if (! v.isActive())
        {
            chosen = &v;
            break;
        }
    }

    if (chosen == nullptr)
    {
        uint64_t oldestSameAge = 0;
        tomboy::TomVoice* oldestSame = nullptr;
        uint64_t oldestAnyAge = 0;
        tomboy::TomVoice* oldestAny = &voices[0];

        for (auto& v : voices)
        {
            if (v.getTomIndex() == clampedTom && v.getAge() >= oldestSameAge)
            {
                oldestSameAge = v.getAge();
                oldestSame = &v;
            }
            if (v.getAge() >= oldestAnyAge)
            {
                oldestAnyAge = v.getAge();
                oldestAny = &v;
            }
        }
        chosen = (oldestSame != nullptr) ? oldestSame : oldestAny;
    }

    chosen->trigger (clampedTom, midiNote, velocity, overrideFreqHz, params);
    atomicUpdateMax (tomVisualPeak[static_cast<size_t> (clampedTom)], juce::jlimit (0.15f, 1.0f, velocity));
}

void TomBoyAudioProcessor::triggerTomFromUI (int tomIndex, float velocity) noexcept
{
    if (tomIndex < 0 || tomIndex >= kNumToms)
        return;

    uiTriggerVel[static_cast<size_t> (tomIndex)].store (
        juce::jlimit (0.1f, 1.0f, velocity), std::memory_order_release);
}

float TomBoyAudioProcessor::consumeTomTriggerVisual (int tomIndex) noexcept
{
    if (tomIndex < 0 || tomIndex >= kNumToms)
        return 0.0f;
    return tomVisualPeak[static_cast<size_t> (tomIndex)].exchange (0.0f, std::memory_order_relaxed);
}

float TomBoyAudioProcessor::consumeOutputPeakL() noexcept
{
    return outputPeakL.exchange (0.0f, std::memory_order_relaxed);
}

float TomBoyAudioProcessor::consumeOutputPeakR() noexcept
{
    return outputPeakR.exchange (0.0f, std::memory_order_relaxed);
}

//==============================================================================
void TomBoyAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    const int numOutCh   = getTotalNumOutputChannels();

    for (int ch = 0; ch < numOutCh; ++ch)
        buffer.clear (ch, 0, numSamples);

    if (numSamples <= 0 || numOutCh <= 0)
        return;

    // 1. Handle UI pad triggers right at the start of the block
    for (int t = 0; t < kNumToms; ++t)
    {
        const float vel = uiTriggerVel[static_cast<size_t> (t)].exchange (0.0f, std::memory_order_acq_rel);
        if (vel > 0.0f)
            triggerVoice (t, -1, vel, 0.0f);
    }

    // 2. Read block-level parameters
    const bool chromaticMode = (playModePtr->load (std::memory_order_relaxed) >= 0.5f);
    const int chromSourceTom = juce::jlimit (0, kNumToms - 1, juce::roundToInt (chromTomPtr->load (std::memory_order_relaxed)));

    const float punchAmount = masterPunchPtr->load (std::memory_order_relaxed);
    const float driveAmount = masterDrivePtr->load (std::memory_order_relaxed);
    const float masterGain  = juce::Decibels::decibelsToGain (masterLevelPtr->load (std::memory_order_relaxed));

    std::array<float, kNumToms> livePan {};
    std::array<float, kNumToms> liveLevel {};
    for (int t = 0; t < kNumToms; ++t)
    {
        livePan[static_cast<size_t> (t)]   = tomParamPtrs[static_cast<size_t> (t)].pan->load   (std::memory_order_relaxed);
        liveLevel[static_cast<size_t> (t)] = tomParamPtrs[static_cast<size_t> (t)].level->load (std::memory_order_relaxed);
    }
    for (auto& v : voices)
    {
        if (v.isActive())
        {
            const int ti = v.getTomIndex();
            if (ti >= 0 && ti < kNumToms)
                v.updateLiveMix (livePan[static_cast<size_t> (ti)], liveLevel[static_cast<size_t> (ti)]);
        }
    }

    auto* outL = buffer.getWritePointer (0);
    auto* outR = (numOutCh > 1) ? buffer.getWritePointer (1) : nullptr;

    float blockPeakL = 0.0f;
    float blockPeakR = 0.0f;

    auto renderRange = [&] (int startSample, int endSample)
    {
        for (int s = startSample; s < endSample; ++s)
        {
            float sumL = 0.0f;
            float sumR = 0.0f;

            for (auto& v : voices)
            {
                if (v.isActive())
                    v.processSample (sumL, sumR);
            }

            masterBus.processStereoSample (sumL, sumR, punchAmount, driveAmount, masterGain);

            if (outR != nullptr)
            {
                outL[s] = sumL;
                outR[s] = sumR;
                blockPeakL = juce::jmax (blockPeakL, std::abs (sumL));
                blockPeakR = juce::jmax (blockPeakR, std::abs (sumR));
            }
            else
            {
                const float mono = 0.5f * (sumL + sumR);
                outL[s] = mono;
                blockPeakL = juce::jmax (blockPeakL, std::abs (mono));
                blockPeakR = blockPeakL;
            }
        }
    };

    // 3. Sample-accurate MIDI event loop
    int currentSample = 0;
    for (const auto metadata : midiMessages)
    {
        const int eventPos = juce::jlimit (currentSample, numSamples, metadata.samplePosition);
        if (eventPos > currentSample)
        {
            renderRange (currentSample, eventPos);
            currentSample = eventPos;
        }

        const auto msg = metadata.getMessage();
        if (msg.isNoteOn())
        {
            const float vel = msg.getFloatVelocity();
            const int note  = msg.getNoteNumber();

            if (chromaticMode)
            {
                const float freqHz = static_cast<float> (juce::MidiMessage::getMidiNoteInHertz (note));
                triggerVoice (chromSourceTom, note, vel, freqHz);
            }
            else
            {
                const int kitTom = mapMidiNoteToKitTom (note);
                if (kitTom >= 0)
                    triggerVoice (kitTom, note, vel, 0.0f);
            }
        }
        else if (msg.isAllNotesOff() || msg.isAllSoundOff())
        {
            for (auto& v : voices)
                v.reset();
        }
    }

    if (currentSample < numSamples)
        renderRange (currentSample, numSamples);

    atomicUpdateMax (outputPeakL, blockPeakL);
    atomicUpdateMax (outputPeakR, blockPeakR);
}

//==============================================================================
bool TomBoyAudioProcessor::hasEditor() const
{
    return true;
}

juce::AudioProcessorEditor* TomBoyAudioProcessor::createEditor()
{
    return new TomBoyAudioProcessorEditor (*this);
}

//==============================================================================
void TomBoyAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("currentPresetPath", presetManager.getCurrentPresetRelativePath(), nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void TomBoyAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            const juce::String savedPath = tree.getProperty ("currentPresetPath", "").toString();
            const int legacyIdx = tree.getProperty ("currentPreset", 0);
            apvts.replaceState (tree);
            presetManager.setCurrentPresetByRelativePath (savedPath, legacyIdx);
        }
    }
}

//==============================================================================
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new TomBoyAudioProcessor();
}
