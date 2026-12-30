/*
  ==============================================================================

    TomBoy - TomBoyLookAndFeel.h

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include <array>
#include <cmath>

namespace tomboy
{

namespace Palette
{
    inline const juce::Colour bg        { 0xFF101318 };
    inline const juce::Colour surface   { 0xFF181D25 };
    inline const juce::Colour surfaceDeep { 0xFF12161D };
    inline const juce::Colour surfaceHi { 0xFF202734 };
    inline const juce::Colour border    { 0xFF283140 };
    inline const juce::Colour trackBg   { 0xFF2B3445 };
    inline const juce::Colour textMain  { 0xFFEEF2F8 };
    inline const juce::Colour textMuted { 0xFF8E9AB0 };
    inline const juce::Colour textDim   { 0xFF5A6578 };

    inline const std::array<juce::Colour, 4> tomAccents {{
        juce::Colour { 0xFFE59B38 }, // HIGH  - House Warm Studio Amber
        juce::Colour { 0xFFD9B44A }, // MID   - Gold/Ochre
        juce::Colour { 0xFF26C6DA }, // LOW   - Studio Cyan/Teal
        juce::Colour { 0xFF60A5FA }  // FLOOR - Steel Blue
    }};

    inline const juce::Colour masterAccent { 0xFFF2545B };
}

class TomBoyLookAndFeel : public juce::LookAndFeel_V4
{
public:
    TomBoyLookAndFeel()
    {
        setColour (juce::ResizableWindow::backgroundColourId, Palette::bg);
        setColour (juce::ComboBox::backgroundColourId,        Palette::surfaceHi);
        setColour (juce::ComboBox::textColourId,              Palette::textMain);
        setColour (juce::ComboBox::outlineColourId,           Palette::border);
        setColour (juce::ComboBox::arrowColourId,             Palette::textMuted);
        setColour (juce::PopupMenu::backgroundColourId,       Palette::surface);
        setColour (juce::PopupMenu::textColourId,             Palette::textMain);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, Palette::tomAccents[0].withAlpha (0.28f));
        setColour (juce::PopupMenu::highlightedTextColourId,  Palette::textMain);
        setColour (juce::TextButton::buttonColourId,          Palette::surfaceHi);
        setColour (juce::TextButton::buttonOnColourId,        Palette::tomAccents[0]);
        setColour (juce::TextButton::textColourOffId,         Palette::textMain);
        setColour (juce::TextButton::textColourOnId,          Palette::bg);
        setColour (juce::Label::textColourId,                 Palette::textMain);
        setColour (juce::TooltipWindow::backgroundColourId,   Palette::surfaceDeep);
        setColour (juce::TooltipWindow::textColourId,         Palette::textMain);
        setColour (juce::TooltipWindow::outlineColourId,      Palette::tomAccents[0].withAlpha (0.65f));
    }

    void drawRotarySlider (juce::Graphics& g,
                           int x, int y, int width, int height,
                           float sliderPosProportional,
                           float rotaryStartAngle,
                           float rotaryEndAngle,
                           juce::Slider& slider) override
    {
        const bool isHero      = static_cast<bool> (slider.getProperties().getWithDefault ("heroKnob", false));
        const bool isBipolar   = static_cast<bool> (slider.getProperties().getWithDefault ("bipolar", false));
        const bool pointerOnly = static_cast<bool> (slider.getProperties().getWithDefault ("pointerOnly", false));
        const float pad = isHero ? 4.0f : 3.0f;

        const auto bounds = juce::Rectangle<float> (
            static_cast<float> (x), static_cast<float> (y),
            static_cast<float> (width), static_cast<float> (height)).reduced (pad);

        const float diameter  = juce::jmin (bounds.getWidth(), bounds.getHeight());
        const float radius    = diameter * 0.5f;
        const auto centre     = bounds.getCentre();
        const float strokeW   = isHero ? 3.2f : 2.8f;
        const float tickInset = isHero ? 4.0f : 2.0f;
        const float arcR      = juce::jmax (8.0f, radius - tickInset);

        const juce::Colour accent = slider.findColour (juce::Slider::rotarySliderFillColourId);
        const bool isInteractive  = slider.isMouseOverOrDragging();
        const float angle         = rotaryStartAngle + sliderPosProportional * (rotaryEndAngle - rotaryStartAngle);

        // Subtle outer dial ticks on Hero/Master knobs
        if (isHero && radius > 20.0f)
        {
            constexpr int numTicks = 11;
            const float rInner = radius - 1.5f;
            const float rOuter = radius + 1.5f;
            for (int i = 0; i < numTicks; ++i)
            {
                const float norm = static_cast<float> (i) / static_cast<float> (numTicks - 1);
                const float a    = rotaryStartAngle + norm * (rotaryEndAngle - rotaryStartAngle);
                const float s    = std::sin (a);
                const float c    = -std::cos (a);
                const bool major = (i == 0 || i == numTicks - 1 || i == numTicks / 2);
                g.setColour (major ? Palette::textDim.brighter (0.25f) : Palette::border.brighter (0.15f));
                g.drawLine (centre.x + s * rInner, centre.y + c * rInner,
                            centre.x + s * rOuter, centre.y + c * rOuter,
                            major ? 1.3f : 0.9f);
            }
        }

        // Background arc track
        juce::Path trackPath;
        trackPath.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, rotaryStartAngle, rotaryEndAngle, true);
        g.setColour (Palette::border.brighter (0.16f));
        g.strokePath (trackPath, juce::PathStrokeType (strokeW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Active value indicator: PointerOnly (for Frequency/Tune) vs filled arc
        if (pointerOnly)
        {
            // Clean position marker dot on outer dial ring (no filled colored ring)
            const float dotX = centre.x + std::sin (angle) * arcR;
            const float dotY = centre.y - std::cos (angle) * arcR;
            const float dotR = isHero ? 3.2f : 2.7f;

            g.setColour (accent.withAlpha (isInteractive ? 0.38f : 0.28f));
            g.fillEllipse (dotX - dotR * 1.9f, dotY - dotR * 1.9f, dotR * 3.8f, dotR * 3.8f);
            g.setColour (accent.brighter (0.15f));
            g.fillEllipse (dotX - dotR, dotY - dotR, dotR * 2.0f, dotR * 2.0f);
        }
        else
        {
            float arcStart = rotaryStartAngle;
            float arcEnd   = angle;

            if (isBipolar)
            {
                const float midAngle = 0.5f * (rotaryStartAngle + rotaryEndAngle);
                arcStart = juce::jmin (midAngle, angle);
                arcEnd   = juce::jmax (midAngle, angle);
            }

            if (arcEnd - arcStart > 0.006f)
            {
                juce::Path valuePath;
                valuePath.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, arcStart, arcEnd, true);

                g.setColour (accent.withAlpha (isInteractive ? 0.30f : 0.20f));
                g.strokePath (valuePath, juce::PathStrokeType (strokeW + 3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

                g.setColour (isInteractive ? accent.brighter (0.14f) : accent);
                g.strokePath (valuePath, juce::PathStrokeType (strokeW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
        }

        // Inner metallic dial cap with subtle drop shadow
        const float capGap = isHero ? 5.6f : 4.8f;
        const float capR   = juce::jmax (6.0f, arcR - capGap);

        g.setColour (juce::Colours::black.withAlpha (0.42f));
        g.fillEllipse (centre.x - capR, centre.y - capR + 1.8f, capR * 2.0f, capR * 2.0f);

        const juce::Colour topCol = isInteractive ? juce::Colour (0xFF343D4F) : juce::Colour (0xFF2D3545);
        const juce::Colour botCol = juce::Colour (0xFF151921);
        juce::ColourGradient capGrad (topCol, centre.x, centre.y - capR,
                                      botCol, centre.x, centre.y + capR, false);
        g.setGradientFill (capGrad);
        g.fillEllipse (centre.x - capR, centre.y - capR, capR * 2.0f, capR * 2.0f);

        g.setColour (Palette::border.brighter (isInteractive ? 0.38f : 0.20f));
        g.drawEllipse (centre.x - capR, centre.y - capR, capR * 2.0f, capR * 2.0f, 1.0f);

        // Pointer tick
        const float innerR = capR * 0.26f;
        const float outerR = capR * 0.84f;
        const float sinA   = std::sin (angle);
        const float cosA   = -std::cos (angle);

        g.setColour (accent.brighter (0.30f));
        g.drawLine (centre.x + sinA * innerR, centre.y + cosA * innerR,
                    centre.x + sinA * outerR, centre.y + cosA * outerR,
                    isHero ? 2.4f : 2.1f);
    }

    void drawButtonBackground (juce::Graphics& g,
                               juce::Button& button,
                               const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted,
                               bool shouldDrawButtonAsDown) override
    {
        auto bounds = button.getLocalBounds().toFloat().reduced (0.5f);
        const bool toggled = button.getToggleState();

        auto base = toggled ? button.findColour (juce::TextButton::buttonOnColourId) : backgroundColour;
        if (shouldDrawButtonAsDown)
            base = base.darker (0.14f);
        else if (shouldDrawButtonAsHighlighted)
            base = base.brighter (0.10f);

        g.setColour (base);
        g.fillRoundedRectangle (bounds, 4.5f);

        g.setColour (toggled ? base.brighter (0.25f) : Palette::border.brighter (0.14f));
        g.drawRoundedRectangle (bounds, 4.5f, 1.0f);
    }

    void drawComboBox (juce::Graphics& g, int width, int height, bool /*isButtonDown*/,
                       int /*buttonX*/, int /*buttonY*/, int /*buttonW*/, int /*buttonH*/,
                       juce::ComboBox& box) override
    {
        const auto bounds = juce::Rectangle<float> (0.5f, 0.5f,
                                                    static_cast<float> (width) - 1.0f,
                                                    static_cast<float> (height) - 1.0f);
        auto fill = box.findColour (juce::ComboBox::backgroundColourId);
        if (box.isMouseOver())
            fill = fill.brighter (0.08f);

        g.setColour (fill);
        g.fillRoundedRectangle (bounds, 4.0f);

        g.setColour (box.findColour (juce::ComboBox::outlineColourId));
        g.drawRoundedRectangle (bounds, 4.0f, 1.0f);

        const float cx = static_cast<float> (width) - 9.5f;
        const float cy = static_cast<float> (height) * 0.5f;
        juce::Path arrow;
        arrow.startNewSubPath (cx - 2.8f, cy - 1.3f);
        arrow.lineTo (cx, cy + 1.8f);
        arrow.lineTo (cx + 2.8f, cy - 1.3f);
        g.setColour (box.findColour (juce::ComboBox::arrowColourId));
        g.strokePath (arrow, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    juce::Font getComboBoxFont (juce::ComboBox&) override
    {
        return juce::Font (juce::FontOptions (10.6f, juce::Font::bold));
    }

    void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
    {
        label.setBounds (5, 1, box.getWidth() - 18, box.getHeight() - 2);
        label.setFont (getComboBoxFont (box));
    }

    juce::Font getTextButtonFont (juce::TextButton&, int /*buttonHeight*/) override
    {
        return juce::Font (juce::FontOptions (11.5f, juce::Font::bold));
    }
};

/** Preset dropdown button styled to match Boomulator / Haba the Jut studio plugins. */
class PresetSelectorButton : public juce::Button
{
public:
    PresetSelectorButton() : juce::Button ("PresetSelector") {}

    void paintButton (juce::Graphics& g, bool shouldDrawButtonAsHighlighted,
                      bool shouldDrawButtonAsDown) override
    {
        const auto area = getLocalBounds().toFloat().reduced (0.5f);
        auto fill = Palette::surfaceDeep;
        if (shouldDrawButtonAsDown)
            fill = fill.brighter (0.12f);
        else if (shouldDrawButtonAsHighlighted)
            fill = fill.brighter (0.06f);

        g.setColour (fill);
        g.fillRoundedRectangle (area, 5.0f);

        g.setColour (shouldDrawButtonAsHighlighted ? Palette::tomAccents[0].withAlpha (0.72f)
                                                   : Palette::border.brighter (0.12f));
        g.drawRoundedRectangle (area, 5.0f, 1.0f);

        auto textArea = area.withTrimmedLeft (10.0f).withTrimmedRight (22.0f);
        g.setColour (Palette::textMain);
        g.setFont (juce::Font (juce::FontOptions (12.8f, juce::Font::bold)));
        g.drawFittedText (getButtonText(), textArea.toNearestInt(), juce::Justification::centredLeft, 1);

        const float cx = area.getRight() - 12.0f;
        const float cy = area.getCentreY();
        juce::Path arrow;
        arrow.startNewSubPath (cx - 3.6f, cy - 1.8f);
        arrow.lineTo (cx, cy + 2.4f);
        arrow.lineTo (cx + 3.6f, cy - 1.8f);
        g.setColour (Palette::tomAccents[0]);
        g.strokePath (arrow, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
};

} // namespace tomboy
