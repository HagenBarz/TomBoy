/*
  ==============================================================================

    TomBoy - PluginProcessor.h

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include <array>
#include <atomic>
#include "TomVoice.h"
#include "MasterBus.h"
#include "Presets/PresetManager.h"

class TomBoyAudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr int kNumToms    = tomboy::kNumToms;
    static constexpr int kNumAuxOuts = 4;
    static constexpr int kNumVoices  = 8;

    TomBoyAudioProcessor();
    ~TomBoyAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

   #ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
   #endif

    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // Parameter Tree & External XML Preset Manager
    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
    tomboy::PresetManager& getPresetManager() noexcept { return presetManager; }
    const tomboy::PresetManager& getPresetManager() const noexcept { return presetManager; }
    bool loadPresetByIndex (int index);
    bool saveCurrentPresetToFile (const juce::File& file);

    // UI Hover Tooltips toggle (persisted across editor reopen & DAW sessions)
    bool areTooltipsEnabled() const noexcept { return tooltipsEnabled.load (std::memory_order_relaxed); }
    void setTooltipsEnabled (bool enabled) noexcept { tooltipsEnabled.store (enabled, std::memory_order_relaxed); }

    // UI Pad Triggering & Live Metering (lock-free)
    void triggerTomFromUI (int tomIndex, float velocity = 0.88f) noexcept;
    float consumeTomMidiVisual (int tomIndex) noexcept;
    float consumeOutputPeakL() noexcept;
    float consumeOutputPeakR() noexcept;

    // Parameter ID helpers
    static juce::String makeTomParamId (int tomIndex, const char* suffix);
    static const char* getTomName (int tomIndex) noexcept;
    static const char* getTomMidiLabel (int tomIndex) noexcept;

    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

private:
    struct TomParamPointers
    {
        std::atomic<float>* tune  = nullptr;
        std::atomic<float>* sweep = nullptr;
        std::atomic<float>* decay = nullptr;
        std::atomic<float>* shell = nullptr;
        std::atomic<float>* snap  = nullptr;
        std::atomic<float>* noise = nullptr;
        std::atomic<float>* pan   = nullptr;
        std::atomic<float>* level = nullptr;
        std::atomic<float>* out   = nullptr;
    };

    tomboy::TomParams readTomParams (int tomIndex) const noexcept;
    void triggerVoice (int tomIndex, int midiNote, float velocity, float overrideFreqHz, bool fromMidi) noexcept;
    static int mapMidiNoteToKitTom (int midiNote, bool& isUpperVariant) noexcept;

    juce::AudioProcessorValueTreeState apvts;
    tomboy::PresetManager presetManager;

    std::array<TomParamPointers, kNumToms> tomParamPtrs;
    std::atomic<float>* playModePtr       = nullptr;
    std::atomic<float>* chromTomPtr       = nullptr;
    std::atomic<float>* masterPunchPtr    = nullptr;
    std::atomic<float>* masterDrivePtr    = nullptr;
    std::atomic<float>* masterHumanizePtr = nullptr;
    std::atomic<float>* masterLevelPtr    = nullptr;

    std::array<tomboy::TomVoice, kNumVoices> voices;
    tomboy::MasterBus masterBus;
    std::array<tomboy::StereoDirectOutBus, kNumAuxOuts> auxOutBuses;

    std::array<std::atomic<float>, kNumToms> uiTriggerVel;
    std::array<std::atomic<float>, kNumToms> tomMidiPeak;
    std::atomic<float> outputPeakL { 0.0f };
    std::atomic<float> outputPeakR { 0.0f };
    std::atomic<bool>  tooltipsEnabled { true };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TomBoyAudioProcessor)
};
