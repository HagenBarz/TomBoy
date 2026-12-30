/*
  ==============================================================================

    TomBoy - PluginEditor.h

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include <array>
#include <functional>
#include <memory>
#include "PluginProcessor.h"
#include "TomBoyLookAndFeel.h"
#include "UI/BrandSignature.h"

//==============================================================================
// Rotary knob with Boomulator-style on-demand Title <-> Value hover/drag swap
class LabeledKnob : public juce::Component
{
public:
    LabeledKnob (juce::AudioProcessorValueTreeState& apvts,
                 const juce::String& paramId,
                 const juce::String& titleText,
                 juce::Colour accentColour,
                 bool bipolar = false,
                 bool heroStyle = false,
                 bool pointerOnly = false);
    ~LabeledKnob() override;

    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void setKnobTooltip (const juce::String& text) { slider.setTooltip (text); }

private:
    void updateHeaderLabel();

    juce::String title;
    bool isHero   = false;
    bool hovered  = false;
    bool dragging = false;

    juce::Slider slider;
    juce::Label nameLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LabeledKnob)
};

//==============================================================================
// Clickable audition trigger pad with subtle MIDI indicator LED
class TriggerPad : public juce::Component,
                   public juce::SettableTooltipClient
{
public:
    TriggerPad (int tomIdx,
                const juce::String& nameText,
                const juce::String& midiNoteText,
                juce::Colour accentColour);

    std::function<void (int, float)> onTrigger;

    void setMidiLedLevel (float level) noexcept;
    void setChromaticState (bool chromaticActive, bool isSelectedSource) noexcept;

    void paint (juce::Graphics& g) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseUp (const juce::MouseEvent& e) override;
    void mouseEnter (const juce::MouseEvent&) override { hovered = true; repaint(); }
    void mouseExit  (const juce::MouseEvent&) override { hovered = false; pressed = false; repaint(); }

private:
    int tomIndex = 0;
    juce::String name;
    juce::String midiNoteLabel;
    juce::Colour accent;
    juce::Rectangle<float> ledRect;

    float midiLedLevel  = 0.0f;
    bool chromaticMode  = false;
    bool selectedSource = false;
    bool hovered        = false;
    bool pressed        = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TriggerPad)
};

//==============================================================================
// Minimalist horizontal stereo peak meter for the Master strip
class StereoPeakMeter : public juce::Component
{
public:
    void setLevels (float left, float right) noexcept;
    void paint (juce::Graphics& g) override;

private:
    float levelL = 0.0f;
    float levelR = 0.0f;
};

//==============================================================================
class TomBoyAudioProcessorEditor : public juce::AudioProcessorEditor,
                                   private juce::Timer
{
public:
    static constexpr int kBaseWidth  = 840;
    static constexpr int kBaseHeight = 616;

    explicit TomBoyAudioProcessorEditor (TomBoyAudioProcessor&);
    ~TomBoyAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct ScaledContentView : public juce::Component
    {
        explicit ScaledContentView (TomBoyAudioProcessorEditor& ownerRef) : owner (ownerRef) {}
        void paint (juce::Graphics& g) override { owner.paintContent (g); }
        void resized() override                 { owner.layoutContent(); }

        TomBoyAudioProcessorEditor& owner;
    };

    void paintContent (juce::Graphics& g);
    void layoutContent();
    void timerCallback() override;
    void updateModeUI();
    void updatePresetLabel();
    void selectPreset (int index);
    void showPresetMenu();
    void showSavePresetDialog();
    void openPresetFolder();

    struct TomStrip
    {
        std::unique_ptr<TriggerPad> pad;
        juce::ComboBox outBox;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> outAtt;
        std::array<std::unique_ptr<LabeledKnob>, 8> knobs;
        juce::Rectangle<int> cardBounds;
    };

    TomBoyAudioProcessor& audioProcessor;
    tomboy::TomBoyLookAndFeel lookAndFeel;
    ScaledContentView content { *this };
    std::unique_ptr<juce::TooltipWindow> tooltipWindow;

    // Header: External XML Preset Bar (< [Preset Menu] > [SAVE]) + Mode toggle
    juce::TextButton             prevPresetBtn { "<" };
    tomboy::PresetSelectorButton presetMenuBtn;
    juce::TextButton             nextPresetBtn { ">" };
    juce::TextButton             savePresetBtn { "SAVE" };
    std::unique_ptr<juce::FileChooser> presetFileChooser;

    juce::TextButton kitModeBtn   { "KIT" };
    juce::TextButton chromModeBtn { "CHROM" };
    juce::TextButton tooltipsBtn  { "?" };

    // 4 Tom columns (High, Mid, Low, Floor)
    std::array<TomStrip, TomBoyAudioProcessor::kNumToms> strips;
    std::array<float, TomBoyAudioProcessor::kNumToms> padMidiLed {};

    // Master footer controls (Punch, Drive, Humanize, Output — no Reverb)
    std::unique_ptr<LabeledKnob> punchKnob;
    std::unique_ptr<LabeledKnob> driveKnob;
    std::unique_ptr<LabeledKnob> humanizeKnob;
    std::unique_ptr<LabeledKnob> levelKnob;
    StereoPeakMeter stereoMeter;

    juce::Rectangle<int> headerBounds;
    juce::Rectangle<int> brandBounds;
    juce::Rectangle<int> masterBounds;

    float meterSmoothL      = 0.0f;
    float meterSmoothR      = 0.0f;
    bool  lastChromaticMode = false;
    int   lastChromTom      = 0;
    uint32_t lastPresetGen  = 0;
    std::atomic<float>* playModeParamPtr = nullptr;
    std::atomic<float>* chromTomParamPtr = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TomBoyAudioProcessorEditor)
};
