#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
constexpr int kEditorWidth  = 840;
constexpr int kEditorHeight = 616;
} // namespace

//==============================================================================
// LabeledKnob (Boomulator-style Title <-> Value swap on hover/drag)
//==============================================================================
LabeledKnob::LabeledKnob (juce::AudioProcessorValueTreeState& apvts,
                          const juce::String& paramId,
                          const juce::String& titleText,
                          juce::Colour accentColour,
                          bool bipolar,
                          bool heroStyle,
                          bool pointerOnly)
    : title (titleText),
      isHero (heroStyle)
{
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accentColour);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f,
                                juce::MathConstants<float>::pi * 2.75f, true);
    slider.getProperties().set ("bipolar", bipolar);
    slider.getProperties().set ("heroKnob", heroStyle);
    slider.getProperties().set ("pointerOnly", pointerOnly);
    slider.setMouseDragSensitivity (heroStyle ? 150 : 135);
    slider.onValueChange = [this] { updateHeaderLabel(); };
    slider.onDragStart   = [this] { dragging = true;  updateHeaderLabel(); };
    slider.onDragEnd     = [this] { dragging = false; updateHeaderLabel(); };
    slider.addMouseListener (this, false);
    addAndMakeVisible (slider);

    nameLabel.setText (title, juce::dontSendNotification);
    nameLabel.setJustificationType (juce::Justification::centred);
    nameLabel.setFont (juce::Font (juce::FontOptions (heroStyle ? 11.8f : 11.0f, juce::Font::bold)));
    nameLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (nameLabel);

    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, paramId, slider);
    if (auto* param = apvts.getParameter (paramId))
        slider.setDoubleClickReturnValue (true, static_cast<double> (param->convertFrom0to1 (param->getDefaultValue())));

    updateHeaderLabel();
}

LabeledKnob::~LabeledKnob()
{
    slider.removeMouseListener (this);
}

void LabeledKnob::mouseEnter (const juce::MouseEvent&)
{
    if (! hovered)
    {
        hovered = true;
        updateHeaderLabel();
    }
}

void LabeledKnob::mouseExit (const juce::MouseEvent&)
{
    if (hovered && ! isMouseOver (true))
    {
        hovered = false;
        updateHeaderLabel();
    }
}

void LabeledKnob::resized()
{
    auto area = getLocalBounds();
    const int labelH = isHero ? 18 : 16;
    nameLabel.setBounds (area.removeFromTop (labelH));

    const int maxDiam = isHero ? 74 : 68;
    const int diam = juce::jmin (area.getWidth(), area.getHeight(), maxDiam);
    slider.setBounds (area.withSizeKeepingCentre (diam, diam));
}

void LabeledKnob::updateHeaderLabel()
{
    const bool showValue = hovered || dragging;
    if (showValue)
    {
        nameLabel.setColour (juce::Label::textColourId, tomboy::Palette::textMain);
        nameLabel.setText (slider.getTextFromValue (slider.getValue()), juce::dontSendNotification);
    }
    else
    {
        nameLabel.setColour (juce::Label::textColourId,
                             isHero ? tomboy::Palette::textMain.withAlpha (0.86f)
                                    : tomboy::Palette::textMuted);
        nameLabel.setText (title, juce::dontSendNotification);
    }
}

//==============================================================================
// TriggerPad
//==============================================================================
TriggerPad::TriggerPad (int tomIdx,
                        const juce::String& nameText,
                        const juce::String& midiNoteText,
                        juce::Colour accentColour)
    : tomIndex (tomIdx),
      name (nameText),
      midiNoteLabel (midiNoteText),
      accent (accentColour)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void TriggerPad::setFlashLevel (float level) noexcept
{
    const float clamped = juce::jlimit (0.0f, 1.0f, level);
    if (std::abs (clamped - flashLevel) > 0.005f)
    {
        flashLevel = clamped;
        repaint();
    }
}

void TriggerPad::setChromaticState (bool chromaticActive, bool isSelectedSource) noexcept
{
    if (chromaticMode != chromaticActive || selectedSource != isSelectedSource)
    {
        chromaticMode  = chromaticActive;
        selectedSource = isSelectedSource;
        repaint();
    }
}

void TriggerPad::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat().reduced (0.5f);

    auto bg = tomboy::Palette::surfaceHi;
    if (hovered)
        bg = bg.brighter (0.07f);
    if (pressed)
        bg = bg.interpolatedWith (accent, 0.28f);

    const float glow = juce::jmax (flashLevel, pressed ? 0.45f : 0.0f);
    if (glow > 0.01f)
        bg = bg.interpolatedWith (accent, glow * 0.42f);

    g.setColour (bg);
    g.fillRoundedRectangle (bounds, 6.0f);

    // Top accent strip
    const auto barRect = juce::Rectangle<float> (bounds.getX() + 1.0f, bounds.getY() + 1.0f, bounds.getWidth() - 2.0f, 3.0f);
    g.setColour (accent.withAlpha (chromaticMode && ! selectedSource ? 0.32f : 0.95f));
    g.fillRoundedRectangle (barRect, 2.0f);

    // Border highlight
    const juce::Colour borderCol = (glow > 0.05f)
        ? accent.withAlpha (0.55f + 0.45f * glow)
        : ((chromaticMode && selectedSource) ? accent.withAlpha (0.75f) : tomboy::Palette::border);
    g.setColour (borderCol);
    g.drawRoundedRectangle (bounds, 6.0f, (chromaticMode && selectedSource) ? 1.5f : 1.0f);

    // Concentric hit ripple
    if (glow > 0.04f)
    {
        const float r = 8.0f + (1.0f - glow) * 22.0f;
        g.setColour (accent.withAlpha (glow * 0.35f));
        g.drawEllipse (bounds.getCentreX() - r, bounds.getCentreY() - r, r * 2.0f, r * 2.0f, 1.5f);
    }

    auto content = bounds.reduced (11.0f, 7.0f);
    g.setColour (tomboy::Palette::textMain.withAlpha (chromaticMode && ! selectedSource ? 0.55f : 1.0f));
    g.setFont (juce::Font (juce::FontOptions (14.5f, juce::Font::bold)));
    g.drawText (name, content.removeFromTop (20.0f), juce::Justification::centredLeft, false);

    const juce::String badge = chromaticMode
        ? (selectedSource ? "CHROM SRC" : "CLICK TO SELECT")
        : ("MIDI " + midiNoteLabel);

    g.setColour (chromaticMode && selectedSource ? accent : tomboy::Palette::textMuted);
    g.setFont (juce::Font (juce::FontOptions (10.2f, chromaticMode && selectedSource ? juce::Font::bold : juce::Font::plain)));
    g.drawText (badge, content, juce::Justification::centredLeft, false);

    // Trigger LED
    const float ledSize = 7.5f;
    const auto ledRect = juce::Rectangle<float> (bounds.getRight() - 19.0f, bounds.getCentreY() - ledSize * 0.5f, ledSize, ledSize);
    g.setColour (accent.withAlpha (0.22f + 0.78f * glow));
    g.fillEllipse (ledRect);
}

void TriggerPad::mouseDown (const juce::MouseEvent& e)
{
    pressed = true;
    const float normY = juce::jlimit (0.0f, 1.0f, e.position.y / juce::jmax (1.0f, static_cast<float> (getHeight())));
    const float velocity = 0.68f + 0.32f * normY;
    flashLevel = 1.0f;
    repaint();

    if (onTrigger)
        onTrigger (tomIndex, velocity);
}

void TriggerPad::mouseUp (const juce::MouseEvent&)
{
    pressed = false;
    repaint();
}

//==============================================================================
// StereoPeakMeter
//==============================================================================
void StereoPeakMeter::setLevels (float left, float right) noexcept
{
    const float cl = juce::jlimit (0.0f, 1.0f, left);
    const float cr = juce::jlimit (0.0f, 1.0f, right);
    if (std::abs (cl - levelL) > 0.004f || std::abs (cr - levelR) > 0.004f)
    {
        levelL = cl;
        levelR = cr;
        repaint();
    }
}

void StereoPeakMeter::paint (juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    const float gap = 5.0f;
    const float barH = (area.getHeight() - gap) * 0.5f;

    auto drawBar = [&] (juce::Rectangle<float> r, float lvl)
    {
        g.setColour (tomboy::Palette::trackBg);
        g.fillRoundedRectangle (r, 3.0f);

        if (lvl > 0.005f)
        {
            auto fill = r.withWidth (r.getWidth() * lvl);
            const juce::Colour col = (lvl > 0.92f)
                ? tomboy::Palette::masterAccent
                : (lvl > 0.72f ? tomboy::Palette::tomAccents[1] : tomboy::Palette::tomAccents[2]);
            g.setColour (col);
            g.fillRoundedRectangle (fill, 3.0f);
        }
    };

    drawBar (area.removeFromTop (barH), levelL);
    area.removeFromTop (gap);
    drawBar (area.removeFromTop (barH), levelR);
}

//==============================================================================
// TomBoyAudioProcessorEditor
//==============================================================================
TomBoyAudioProcessorEditor::TomBoyAudioProcessorEditor (TomBoyAudioProcessor& p)
    : AudioProcessorEditor (&p), audioProcessor (p)
{
    setLookAndFeel (&lookAndFeel);

    // External XML Preset Bar (< [Preset Menu] > [SAVE])
    prevPresetBtn.onClick = [this]
    {
        const auto& pm = audioProcessor.getPresetManager();
        const int n = pm.getNumPresets();
        if (n <= 0)
            return;
        const int cur = pm.getCurrentPresetIndex();
        const int next = (cur <= 0) ? (n - 1) : (cur - 1);
        selectPreset (next);
    };
    addAndMakeVisible (prevPresetBtn);

    presetMenuBtn.onClick = [this] { showPresetMenu(); };
    addAndMakeVisible (presetMenuBtn);

    nextPresetBtn.onClick = [this]
    {
        const auto& pm = audioProcessor.getPresetManager();
        const int n = pm.getNumPresets();
        if (n <= 0)
            return;
        const int cur = pm.getCurrentPresetIndex();
        const int next = (cur < 0) ? 0 : ((cur + 1) % n);
        selectPreset (next);
    };
    addAndMakeVisible (nextPresetBtn);

    savePresetBtn.onClick = [this] { showSavePresetDialog(); };
    addAndMakeVisible (savePresetBtn);

    updatePresetLabel();

    // Mode toggle buttons (KIT / CHROM)
    auto setPlayMode = [this] (int modeIdx)
    {
        if (auto* param = audioProcessor.getAPVTS().getParameter ("play_mode"))
            param->setValueNotifyingHost (param->convertTo0to1 (static_cast<float> (modeIdx)));
        updateModeUI();
    };

    kitModeBtn.setClickingTogglesState (false);
    chromModeBtn.setClickingTogglesState (false);
    kitModeBtn.onClick   = [setPlayMode] { setPlayMode (0); };
    chromModeBtn.onClick = [setPlayMode] { setPlayMode (1); };
    addAndMakeVisible (kitModeBtn);
    addAndMakeVisible (chromModeBtn);

    // 4 Tom columns
    static constexpr const char* kKnobSuffixes[8] = { "tune", "sweep", "decay", "shell", "snap", "noise", "pan", "level" };
    static constexpr const char* kKnobTitles[8]   = { "TUNE", "SWEEP", "DECAY", "SHELL", "SNAP", "NOISE", "PAN", "LEVEL" };

    auto& apvts = audioProcessor.getAPVTS();
    for (int t = 0; t < TomBoyAudioProcessor::kNumToms; ++t)
    {
        auto& strip = strips[static_cast<size_t> (t)];
        const auto accent = tomboy::Palette::tomAccents[static_cast<size_t> (t)];

        strip.pad = std::make_unique<TriggerPad> (
            t,
            TomBoyAudioProcessor::getTomName (t),
            TomBoyAudioProcessor::getTomMidiLabel (t),
            accent);

        strip.pad->onTrigger = [this] (int tomIdx, float vel)
        {
            const bool isChrom = audioProcessor.getAPVTS().getRawParameterValue ("play_mode")->load() >= 0.5f;
            if (isChrom)
            {
                if (auto* param = audioProcessor.getAPVTS().getParameter ("chrom_tom"))
                    param->setValueNotifyingHost (param->convertTo0to1 (static_cast<float> (tomIdx)));
                updateModeUI();
            }
            audioProcessor.triggerTomFromUI (tomIdx, vel);
        };
        addAndMakeVisible (*strip.pad);

        for (int k = 0; k < 8; ++k)
        {
            const bool isTune = (k == 0); // Frequency knob without colored ring (PointerOnly)
            const bool isPan  = (k == 6);
            strip.knobs[static_cast<size_t> (k)] = std::make_unique<LabeledKnob> (
                apvts,
                TomBoyAudioProcessor::makeTomParamId (t, kKnobSuffixes[k]),
                kKnobTitles[k],
                accent,
                isPan,
                false,
                isTune);
            addAndMakeVisible (*strip.knobs[static_cast<size_t> (k)]);
        }
    }

    // Master footer controls (Punch, Drive, Output — Hero knobs, no Reverb)
    punchKnob = std::make_unique<LabeledKnob> (apvts, "master_punch", "PUNCH",  tomboy::Palette::masterAccent, false, true, false);
    driveKnob = std::make_unique<LabeledKnob> (apvts, "master_drive", "DRIVE",  tomboy::Palette::masterAccent, false, true, false);
    levelKnob = std::make_unique<LabeledKnob> (apvts, "master_level", "OUTPUT", tomboy::Palette::textMain,     false, true, false);

    addAndMakeVisible (*punchKnob);
    addAndMakeVisible (*driveKnob);
    addAndMakeVisible (*levelKnob);
    addAndMakeVisible (stereoMeter);

    updateModeUI();

    setSize (kEditorWidth, kEditorHeight);
    startTimerHz (30);
}

TomBoyAudioProcessorEditor::~TomBoyAudioProcessorEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

//==============================================================================
void TomBoyAudioProcessorEditor::updatePresetLabel()
{
    const auto name = audioProcessor.getPresetManager().getCurrentPresetName();
    lastPresetName = name;
    presetMenuBtn.setButtonText (name);
}

void TomBoyAudioProcessorEditor::selectPreset (int index)
{
    audioProcessor.loadPresetByIndex (index);
    updatePresetLabel();
}

void TomBoyAudioProcessorEditor::openPresetFolder()
{
    const auto dir = tomboy::PresetManager::getPresetsRootDirectory();
    dir.createDirectory();
   #if JUCE_LINUX
    dir.startAsProcess();
   #else
    dir.revealToUser();
   #endif
}

void TomBoyAudioProcessorEditor::showSavePresetDialog()
{
    auto& pm = audioProcessor.getPresetManager();
    const auto defaultDir  = pm.getSuggestedSaveDirectory();
    const auto currentName = pm.getCurrentPresetName();
    const auto suggestedFile = defaultDir.getChildFile (
        (currentName.isNotEmpty() ? currentName : juce::String ("New Tom Kit")) + ".xml");

    presetFileChooser = std::make_unique<juce::FileChooser> (
        "Save TomBoy Preset",
        suggestedFile,
        "*.xml");

    constexpr int chooserFlags = juce::FileBrowserComponent::saveMode
                               | juce::FileBrowserComponent::canSelectFiles
                               | juce::FileBrowserComponent::warnAboutOverwriting;

    juce::Component::SafePointer<TomBoyAudioProcessorEditor> safeThis (this);
    presetFileChooser->launchAsync (chooserFlags, [safeThis] (const juce::FileChooser& fc)
    {
        if (safeThis == nullptr)
            return;

        const auto chosen = fc.getResult();
        if (chosen != juce::File())
        {
            safeThis->audioProcessor.saveCurrentPresetToFile (chosen);
            safeThis->updatePresetLabel();
        }
    });
}

void TomBoyAudioProcessorEditor::showPresetMenu()
{
    auto& pm = audioProcessor.getPresetManager();
    pm.rescan();

    static constexpr int kActionSaveAs         = 1;
    static constexpr int kActionOpenFolder     = 2;
    static constexpr int kActionRescan         = 3;
    static constexpr int kActionRestoreFactory = 4;
    static constexpr int kPresetIdBase         = 100;

    juce::PopupMenu menu;
    pm.populatePopupMenu (menu, kPresetIdBase);

    if (pm.getNumPresets() == 0)
        menu.addItem (-1, "(No XML presets found)", false, false);

    menu.addSeparator();
    menu.addItem (kActionSaveAs,         "Save Preset As...");
    menu.addItem (kActionOpenFolder,     "Open Preset Folder");
    menu.addItem (kActionRescan,         "Rescan Presets");
    menu.addItem (kActionRestoreFactory, "Restore Factory Presets");

    juce::Component::SafePointer<TomBoyAudioProcessorEditor> safeThis (this);
    auto options = juce::PopupMenu::Options()
        .withTargetComponent (&presetMenuBtn)
        .withMinimumWidth (juce::jmax (210, presetMenuBtn.getWidth()));

    menu.showMenuAsync (options, [safeThis] (int result)
    {
        if (safeThis == nullptr || result <= 0)
            return;

        if (result >= kPresetIdBase)
        {
            safeThis->selectPreset (result - kPresetIdBase);
        }
        else if (result == kActionSaveAs)
        {
            safeThis->showSavePresetDialog();
        }
        else if (result == kActionOpenFolder)
        {
            safeThis->openPresetFolder();
        }
        else if (result == kActionRescan)
        {
            safeThis->audioProcessor.getPresetManager().rescan();
            safeThis->updatePresetLabel();
        }
        else if (result == kActionRestoreFactory)
        {
            safeThis->audioProcessor.getPresetManager().restoreFactoryPresets();
            safeThis->updatePresetLabel();
        }
    });
}

void TomBoyAudioProcessorEditor::updateModeUI()
{
    const bool chrom = audioProcessor.getAPVTS().getRawParameterValue ("play_mode")->load() >= 0.5f;
    const int srcTom = juce::jlimit (0, TomBoyAudioProcessor::kNumToms - 1,
                                     juce::roundToInt (audioProcessor.getAPVTS().getRawParameterValue ("chrom_tom")->load()));

    lastChromaticMode = chrom;
    lastChromTom      = srcTom;

    kitModeBtn.setToggleState (! chrom, juce::dontSendNotification);
    chromModeBtn.setToggleState (chrom, juce::dontSendNotification);

    kitModeBtn.setColour (juce::TextButton::buttonOnColourId, tomboy::Palette::tomAccents[2]);
    chromModeBtn.setColour (juce::TextButton::buttonOnColourId, tomboy::Palette::tomAccents[0]);

    for (int t = 0; t < TomBoyAudioProcessor::kNumToms; ++t)
        strips[static_cast<size_t> (t)].pad->setChromaticState (chrom, t == srcTom);

    repaint();
}

void TomBoyAudioProcessorEditor::timerCallback()
{
    const auto pName = audioProcessor.getPresetManager().getCurrentPresetName();
    if (pName != lastPresetName)
        updatePresetLabel();

    const bool chrom = audioProcessor.getAPVTS().getRawParameterValue ("play_mode")->load() >= 0.5f;
    const int srcTom = juce::jlimit (0, TomBoyAudioProcessor::kNumToms - 1,
                                     juce::roundToInt (audioProcessor.getAPVTS().getRawParameterValue ("chrom_tom")->load()));
    if (chrom != lastChromaticMode || srcTom != lastChromTom)
        updateModeUI();

    for (int t = 0; t < TomBoyAudioProcessor::kNumToms; ++t)
    {
        const float trig = audioProcessor.consumeTomTriggerVisual (t);
        auto& glow = padGlow[static_cast<size_t> (t)];
        if (trig > glow)
            glow = trig;
        else
            glow *= 0.80f;

        if (glow < 0.005f)
            glow = 0.0f;

        strips[static_cast<size_t> (t)].pad->setFlashLevel (glow);
    }

    const float pkL = audioProcessor.consumeOutputPeakL();
    const float pkR = audioProcessor.consumeOutputPeakR();
    meterSmoothL = juce::jmax (pkL, meterSmoothL * 0.84f);
    meterSmoothR = juce::jmax (pkR, meterSmoothR * 0.84f);
    stereoMeter.setLevels (meterSmoothL, meterSmoothR);
}

//==============================================================================
void TomBoyAudioProcessorEditor::paint (juce::Graphics& g)
{
    juce::ColourGradient bgGrad (tomboy::Palette::bg.brighter (0.03f), 0.0f, 0.0f,
                                 tomboy::Palette::bg.darker (0.20f),   0.0f, static_cast<float> (getHeight()),
                                 false);
    g.setGradientFill (bgGrad);
    g.fillAll();

    // Header bar background
    g.setColour (tomboy::Palette::surface);
    g.fillRect (headerBounds);
    g.setColour (tomboy::Palette::border);
    g.drawHorizontalLine (headerBounds.getBottom() - 1, 0.0f, static_cast<float> (getWidth()));

    // Header Branding: Boomulator layout (plain colored text beside title, no pill box)
    // using official _template BrandColours::dark() palette (#E59B38 Warm Studio Amber)
    {
        const auto brandCol = haba::ui::BrandColours::dark();

        g.setColour (brandCol.accent);
        g.fillRoundedRectangle (14.0f, 12.0f, 3.5f, 30.0f, 1.75f);

        const auto titleFont = juce::Font (juce::FontOptions (20.5f, juce::Font::bold)).withExtraKerningFactor (0.08f);
        g.setFont (titleFont);
        const juce::String titleStr ("TOMBOY");
        const int titleW = juce::roundToInt (juce::GlyphArrangement::getStringWidth (titleFont, titleStr)) + 4;

        g.setColour (brandCol.inkTitle);
        g.drawText (titleStr, 26, 8, titleW, 23, juce::Justification::centredLeft, false);

        g.setColour (brandCol.accent.withAlpha (0.94f));
        g.setFont (juce::Font (juce::FontOptions (11.2f, juce::Font::bold)).withExtraKerningFactor (0.04f));
        g.drawText ("TOM-TOM SYNTHESIZER", 26 + titleW + 6, 12, 190, 18, juce::Justification::centredLeft, false);

        g.setColour (brandCol.inkBrand);
        g.setFont (juce::Font (juce::FontOptions (9.8f, juce::Font::bold)).withExtraKerningFactor (0.14f));
        g.drawText ("HABA THE JUT", 26, 31, 160, 13, juce::Justification::centredLeft, false);
    }

    // 4 Tom strip cards
    for (int t = 0; t < TomBoyAudioProcessor::kNumToms; ++t)
    {
        const auto card = strips[static_cast<size_t> (t)].cardBounds.toFloat();
        const bool isActiveChrom = lastChromaticMode && (t == lastChromTom);

        g.setColour (tomboy::Palette::surface);
        g.fillRoundedRectangle (card, 8.0f);

        g.setColour (isActiveChrom
            ? tomboy::Palette::tomAccents[static_cast<size_t> (t)].withAlpha (0.75f)
            : tomboy::Palette::border);
        g.drawRoundedRectangle (card.reduced (0.5f), 8.0f, isActiveChrom ? 1.5f : 1.0f);
    }

    // Master footer card
    const auto mCard = masterBounds.toFloat();
    g.setColour (tomboy::Palette::surface);
    g.fillRoundedRectangle (mCard, 8.0f);
    g.setColour (tomboy::Palette::masterAccent.withAlpha (0.85f));
    g.fillRoundedRectangle (mCard.getX() + 12.0f, mCard.getY() + 1.0f, 38.0f, 2.5f, 1.25f);
    g.setColour (tomboy::Palette::border);
    g.drawRoundedRectangle (mCard.reduced (0.5f), 8.0f, 1.0f);

    // Master section label
    auto mLabelArea = masterBounds.reduced (14, 14).withWidth (108);
    g.setColour (tomboy::Palette::masterAccent.withAlpha (0.95f));
    g.setFont (juce::Font (juce::FontOptions (12.0f, juce::Font::bold)));
    g.drawText ("MASTER", mLabelArea.removeFromTop (18), juce::Justification::centredLeft, false);

    g.setColour (tomboy::Palette::textMuted);
    g.setFont (juce::Font (juce::FontOptions (10.0f, juce::Font::plain)));
    g.drawText (lastChromaticMode ? "CHROMATIC" : "4-TOM KIT", mLabelArea.removeFromTop (16), juce::Justification::centredLeft, false);

    // Output meter label
    auto meterLabelRect = stereoMeter.getBounds().withY (masterBounds.getY() + 20).withHeight (15);
    g.setColour (tomboy::Palette::textMuted);
    g.setFont (juce::Font (juce::FontOptions (10.2f, juce::Font::bold)));
    g.drawText ("OUT L / R", meterLabelRect, juce::Justification::centredLeft, false);
}

void TomBoyAudioProcessorEditor::resized()
{
    auto area = getLocalBounds();

    // 1. Header bar (54 px)
    headerBounds = area.removeFromTop (54);
    {
        auto h = headerBounds.reduced (14, 11);
        brandBounds = juce::Rectangle<int> (headerBounds.getX() + 14,
                                            headerBounds.getY() + 5,
                                            276,
                                            headerBounds.getHeight() - 10);
        h.removeFromLeft (282);

        auto modeArea = h.removeFromRight (126);
        kitModeBtn.setBounds (modeArea.removeFromLeft (58));
        modeArea.removeFromLeft (4);
        chromModeBtn.setBounds (modeArea);

        // Centered Boomulator-style XML preset bar: < [PresetSelectorButton] > [SAVE]
        const int presetBarW = juce::jmin (356, h.getWidth() - 16);
        auto presetArea = h.withSizeKeepingCentre (presetBarW, h.getHeight());
        prevPresetBtn.setBounds (presetArea.removeFromLeft (28));
        presetArea.removeFromLeft (4);
        savePresetBtn.setBounds (presetArea.removeFromRight (50));
        presetArea.removeFromRight (6);
        nextPresetBtn.setBounds (presetArea.removeFromRight (28));
        presetArea.removeFromRight (4);
        presetMenuBtn.setBounds (presetArea);
    }

    const int pad = 12;
    area.reduce (pad, pad);

    // 2. Master footer strip (104 px — roomy for 74 px Hero knobs)
    masterBounds = area.removeFromBottom (104);
    area.removeFromBottom (pad);

    {
        auto m = masterBounds.reduced (14, 8);
        m.removeFromLeft (112); // MASTER label area

        const int knobW = 94;
        const int knobGap = 16;
        punchKnob->setBounds (m.removeFromLeft (knobW));
        m.removeFromLeft (knobGap);
        driveKnob->setBounds (m.removeFromLeft (knobW));
        m.removeFromLeft (knobGap);
        levelKnob->setBounds (m.removeFromLeft (knobW));

        m.removeFromLeft (26);
        auto meterArea = m.reduced (0, 14);
        meterArea.removeFromTop (18); // space for "OUT L / R" label
        stereoMeter.setBounds (meterArea.withHeight (22));
    }

    // 3. 4-Column Tom Grid
    const int colGap = 10;
    const int colW   = (area.getWidth() - colGap * (TomBoyAudioProcessor::kNumToms - 1)) / TomBoyAudioProcessor::kNumToms;

    for (int t = 0; t < TomBoyAudioProcessor::kNumToms; ++t)
    {
        auto& strip = strips[static_cast<size_t> (t)];
        auto col = (t < TomBoyAudioProcessor::kNumToms - 1)
            ? area.removeFromLeft (colW)
            : area;

        if (t < TomBoyAudioProcessor::kNumToms - 1)
            area.removeFromLeft (colGap);

        strip.cardBounds = col;

        auto inner = col.reduced (8, 8);
        strip.pad->setBounds (inner.removeFromTop (50));
        inner.removeFromTop (8);

        const int rows = 4;
        const int cols = 2;
        const int cellW = inner.getWidth() / cols;
        const int cellH = inner.getHeight() / rows;

        for (int idx = 0; idx < 8; ++idx)
        {
            const int r = idx / cols;
            const int c = idx % cols;
            auto cell = juce::Rectangle<int> (inner.getX() + c * cellW,
                                              inner.getY() + r * cellH,
                                              cellW,
                                              cellH).reduced (2, 2);
            strip.knobs[static_cast<size_t> (idx)]->setBounds (cell);
        }
    }
}
