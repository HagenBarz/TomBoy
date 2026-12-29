/*
  ==============================================================================
    BrandSignature.h
    Unified Haba the Jut Corporate Design Header Lockup (Header-Only)

    Standardized across all Haba the Jut JUCE audio plugins:
    - Always left-aligned, always 2 lines, always ALL CAPS, always Bold
    - Left vertical accent bar aligned from Line 1 cap-height to Line 2 baseline
    - Line 1: Plugin Title (single-color OR two-part Series + Model at identical size)
    - Line 2: HABA THE JUT (wide tracking +0.14..+0.15)
    - Optional extra info (either/or, never both):
        * Short topology micro-badge beside title (e.g. VARI-MU, VCA, DIODE, FFT)
        * Device category on Line 2 after accent bullet: HABA THE JUT  •  PAD SYNTH
    - Two fixed tiers:
        * Tier::Compact  (S) - 44..54 px top bars & compact pedals (17.5 / 9.5 px, 1.84:1)
        * Tier::Standard (M) - >= 64 px studio headers             (21.0 / 10.5 px, 2.00:1)
  ==============================================================================
*/

#pragma once

#if ! defined (JUCE_GUI_BASICS_H_INCLUDED) && ! defined (JUCE_GRAPHICS_H_INCLUDED)
 #if __has_include(<JuceHeader.h>)
  #include <JuceHeader.h>
 #else
  #include <juce_gui_basics/juce_gui_basics.h>
 #endif
#endif

#include <algorithm>
#include <cmath>

namespace haba::ui
{

enum class BrandTier
{
    Compact,   // S: 44-54 px top bars & compact pedals (17.5 / 9.5 px)
    Standard   // M: >= 64 px studio headers             (21.0 / 10.5 px)
};

struct BrandColours
{
    juce::Colour accent      { 0xFFE59B38 }; // House Warm Studio Amber
    juce::Colour inkTitle    { 0xFFECEAE2 }; // Single-part title
    juce::Colour inkPrefix   { 0xFF9AA2B1 }; // Two-part series prefix (e.g. COMPLAB, EQLAB, BBD)
    juce::Colour inkModel    { 0xFFE59B38 }; // Two-part model name (defaults to accent on dark)
    juce::Colour inkBrand    { 0xFF9CA3AF }; // HABA THE JUT (> 6:1 contrast on dark graphite)
    juce::Colour inkCategory { 0xFF7A828F }; // Optional Line 2 category
    juce::Colour divider     { 0x22ECEAE2 }; // Optional right hairline divider (~13% inkTitle)

    /** Standard palette for dark hardware / rack / studio faceplates (#101318 - #262A30). */
    static BrandColours dark (juce::Colour accentColour = juce::Colour (0xFFE59B38)) noexcept
    {
        BrandColours c;
        c.accent      = accentColour;
        c.inkTitle    = juce::Colour (0xFFECEAE2);
        c.inkPrefix   = juce::Colour (0xFF9AA2B1);
        c.inkModel    = accentColour;
        c.inkBrand    = juce::Colour (0xFF9CA3AF);
        c.inkCategory = juce::Colour (0xFF7A828F);
        c.divider     = c.inkTitle.withAlpha (0.13f);
        return c;
    }

    /**
     * Standard palette for light or saturated colored metal faceplates
     * (e.g. brushed silver, turquoise, coral/red stompboxes).
     * If accentColour is transparent, defaults to inkTitle @ 55%.
     */
    static BrandColours light (juce::Colour inkTitleColour = juce::Colour (0xFF15171C),
                               juce::Colour accentColour   = juce::Colour()) noexcept
    {
        const juce::Colour resolvedAccent = accentColour.isTransparent()
                                                ? inkTitleColour.withAlpha (0.55f)
                                                : accentColour;
        BrandColours c;
        c.accent      = resolvedAccent;
        c.inkTitle    = inkTitleColour;
        c.inkPrefix   = inkTitleColour.withAlpha (0.68f);
        c.inkModel    = inkTitleColour;
        c.inkBrand    = inkTitleColour.withAlpha (0.76f);
        c.inkCategory = inkTitleColour.withAlpha (0.55f);
        c.divider     = inkTitleColour.withAlpha (0.16f);
        return c;
    }
};

struct BrandSpec
{
    juce::String titlePrefix;               // Optional series prefix (e.g. "COMPLAB", "EQLAB", "BBD")
    juce::String titleMain;                 // Main plugin/model title (required)
    juce::String companyName   { "HABA THE JUT" };
    juce::String topologyBadge;             // Optional short badge right of title (e.g. "VARI-MU")
    juce::String category;                  // Optional Line 2 category after bullet (e.g. "PAD SYNTH")
    BrandTier    tier          { BrandTier::Compact };
    BrandColours colours       { BrandColours::dark() };
    float        scale         { 1.0f };    // Proportional scale for non-AffineTransform editors
    bool         drawDivider   { false };   // Draw 1 px vertical hairline divider on the right
    float        dividerX      { -1.0f };   // Explicit divider X (< 0 uses bounds.getRight())
    float        dividerInsetY { -1.0f };   // Vertical inset for divider (< 0 uses 14% of bounds height)
};

struct BrandLayoutResult
{
    juce::Rectangle<float> barBounds;
    float                  contentRightX { 0.0f };
};

namespace detail
{
    /** Measures exact visual pixel width including kerning and bold glyph overhang. */
    inline float measureGlyphWidth (const juce::Font& font, const juce::String& text)
    {
        if (text.isEmpty())
            return 0.0f;

        juce::GlyphArrangement ga;
        ga.addLineOfText (font, text, 0.0f, 0.0f);
        const float bboxRight = ga.getBoundingBox (0, -1, true).getRight();
        const float advWidth  = juce::GlyphArrangement::getStringWidth (font, text);
        return std::ceil (std::max (bboxRight, advWidth));
    }
} // namespace detail

/**
 * Draws the unified Haba the Jut 2-line left-aligned brand signature inside `bounds`.
 * Vertically centers the lockup inside `bounds` and auto-fits long titles within `bounds.getWidth()`
 * without ever clipping glyphs.
 */
inline BrandLayoutResult drawBrandHeader (juce::Graphics& g,
                                          juce::Rectangle<float> bounds,
                                          const BrandSpec& spec)
{
    BrandLayoutResult result;
    if (bounds.isEmpty())
        return result;

    const float s     = std::max (0.5f, spec.scale);
    const bool  isStd = (spec.tier == BrandTier::Standard);

    // Base typography & geometry per tier
    const float baseTitleSz = (isStd ? 21.0f : 17.5f) * s;
    const float absMinTitle = 9.5f * s;
    float       titleSize   = baseTitleSz;
    float       titleKern   = isStd ? 0.11f : 0.08f;

    const float baseBrandSz = (isStd ? 10.5f : 9.5f) * s;
    const float minBrandSz  = 8.5f * s;
    float       brandSize   = baseBrandSz;
    float       brandKern   = isStd ? 0.15f : 0.14f;

    const float barW        = (isStd ? 3.5f : 3.0f) * s;
    const float barRadius   = barW * 0.5f;
    const float barGap      = (isStd ? 10.0f : 8.0f) * s;
    const float spaceWBase  = (isStd ? 5.5f : 4.5f) * s;

    const juce::String prefixStr = spec.titlePrefix.trim().toUpperCase();
    const juce::String mainStr   = spec.titleMain.trim().toUpperCase();
    const juce::String brandStr  = spec.companyName.trim().toUpperCase();
    const juce::String badgeStr  = spec.topologyBadge.trim().toUpperCase();
    // Spec: either topologyBadge OR category, never both
    const juce::String catStr    = badgeStr.isEmpty() ? spec.category.trim().toUpperCase() : juce::String();

    const bool hasPrefix = prefixStr.isNotEmpty();
    const bool hasBadge  = badgeStr.isNotEmpty();
    const bool hasCat    = catStr.isNotEmpty();

    const float textX    = bounds.getX() + barW + barGap;
    const float rightPad = (spec.drawDivider ? 8.0f : 2.0f) * s;
    const float maxTextW = std::max (24.0f * s, bounds.getWidth() - (barW + barGap) - rightPad);

    auto makeTitleFont = [] (float sz, float kern)
    {
        return juce::Font (juce::FontOptions (sz, juce::Font::bold)).withExtraKerningFactor (kern);
    };
    auto makeBrandFont = [] (float sz, float kern)
    {
        return juce::Font (juce::FontOptions (sz, juce::Font::bold)).withExtraKerningFactor (kern);
    };

    float badgePadX = 5.5f * s;
    float badgeGapX = 7.0f * s;

    struct Line1Metrics
    {
        float prefixW { 0.0f };
        float gapW    { 0.0f };
        float mainW   { 0.0f };
        float badgeW  { 0.0f };
        float totalW  { 0.0f };
    };

    auto measureLine1 = [&] (float tSz, float tKern, float bSz, float bGap, float bPad) -> Line1Metrics
    {
        Line1Metrics m;
        const auto tf = makeTitleFont (tSz, tKern);
        if (hasPrefix)
        {
            m.prefixW = detail::measureGlyphWidth (tf, prefixStr);
            m.gapW    = std::max (3.5f * s, spaceWBase * (tSz / baseTitleSz));
        }
        m.mainW = detail::measureGlyphWidth (tf, mainStr);
        if (hasBadge)
        {
            const auto bf = juce::Font (juce::FontOptions (bSz, juce::Font::bold)).withExtraKerningFactor (0.05f);
            m.badgeW = detail::measureGlyphWidth (bf, badgeStr) + bPad * 2.0f;
        }
        m.totalW = m.prefixW + m.gapW + m.mainW + (hasBadge ? (bGap + m.badgeW) : 0.0f);
        return m;
    };

    // Phase 1: Tighten kerning & badge padding first (preserves full title font height!)
    Line1Metrics l1 = measureLine1 (titleSize, titleKern, brandSize, badgeGapX, badgePadX);
    if (l1.totalW > maxTextW)
    {
        const float minKern = 0.01f;
        const Line1Metrics tight = measureLine1 (titleSize, minKern, brandSize, 4.5f * s, 4.0f * s);
        if (tight.totalW <= maxTextW)
        {
            const float denom = std::max (0.5f, l1.totalW - tight.totalW);
            const float t     = std::clamp ((l1.totalW - maxTextW) / denom, 0.0f, 1.0f);
            titleKern = titleKern + t * (minKern - titleKern);
            badgeGapX = badgeGapX + t * (4.5f * s - badgeGapX);
            badgePadX = badgePadX + t * (4.0f * s - badgePadX);
            l1 = measureLine1 (titleSize, titleKern, brandSize, badgeGapX, badgePadX);
        }
        else
        {
            titleKern = minKern;
            badgeGapX = 4.5f * s;
            badgePadX = 4.0f * s;
            l1 = tight;
        }
    }

    // Phase 2: Iterative proportional font scaling until Line 1 fits 100% without clipping
    for (int iter = 0; iter < 8 && l1.totalW > maxTextW && titleSize > absMinTitle; ++iter)
    {
        const float factor = (maxTextW / l1.totalW) * 0.985f;
        titleSize = std::max (absMinTitle, titleSize * factor);
        brandSize = std::max (minBrandSz, std::min (baseBrandSz, titleSize / 1.68f));
        l1 = measureLine1 (titleSize, titleKern, brandSize, badgeGapX, badgePadX);
    }

    const auto titleFont = makeTitleFont (titleSize, titleKern);
    const auto badgeFont = juce::Font (juce::FontOptions (brandSize, juce::Font::bold)).withExtraKerningFactor (0.05f);

    // Phase 3: Ensure Line 2 ("HABA THE JUT") never clips either
    auto brandFont = makeBrandFont (brandSize, brandKern);
    float brandW   = detail::measureGlyphWidth (brandFont, brandStr);
    if (brandW > maxTextW)
    {
        brandKern = 0.03f;
        brandFont = makeBrandFont (brandSize, brandKern);
        brandW    = detail::measureGlyphWidth (brandFont, brandStr);
        if (brandW > maxTextW && brandW > 1.0f)
        {
            brandSize = std::max (7.5f * s, brandSize * (maxTextW / brandW) * 0.98f);
            brandFont = makeBrandFont (brandSize, brandKern);
            brandW    = detail::measureGlyphWidth (brandFont, brandStr);
        }
    }

    const float dotPadX = (isStd ? 6.5f : 5.5f) * s;
    const float dotDiam = (isStd ? 3.2f : 2.8f) * s;
    const float catW    = hasCat ? detail::measureGlyphWidth (brandFont, catStr) : 0.0f;
    const bool  drawCat = hasCat && (brandW + dotPadX * 2.0f + dotDiam + catW <= maxTextW);

    // Vertical layout (centered cleanly inside bounds)
    const float titleBoxH = titleSize * 1.14f;
    const float brandBoxH = brandSize * 1.32f;
    const float rowGap    = (isStd ? 2.5f : 0.8f) * s;
    const float blockH    = titleBoxH + rowGap + brandBoxH;
    const float blockTop  = bounds.getCentreY() - blockH * 0.5f;

    const juce::Rectangle<float> titleRow (textX, blockTop, maxTextW, titleBoxH);
    const juce::Rectangle<float> brandRow (textX, titleRow.getBottom() + rowGap, maxTextW, brandBoxH);

    // Optical cap-top (Line 1) to baseline (Line 2) alignment for vertical accent bar
    const float capTopY  = titleRow.getCentreY() - titleSize * 0.42f;
    const float baseBotY = brandRow.getCentreY() + brandSize * 0.34f;
    const float barTopY  = std::max (bounds.getY() + 1.0f * s, capTopY);
    const float barBotY  = std::min (bounds.getBottom() - 1.0f * s, baseBotY);
    const float barH     = std::max (12.0f * s, barBotY - barTopY);

    result.barBounds = juce::Rectangle<float> (bounds.getX(), barTopY, barW, barH);

    // 1. Vertical signature accent bar
    g.setColour (spec.colours.accent);
    g.fillRoundedRectangle (result.barBounds, barRadius);

    // 2. Line 1: Title (drawn with generous draw-box overhang so JUCE never clips the last glyph)
    const float drawSlack = 6.0f * s;
    g.setFont (titleFont);
    float cursorX = textX;
    if (hasPrefix)
    {
        g.setColour (spec.colours.inkPrefix);
        g.drawText (prefixStr,
                    juce::Rectangle<float> (cursorX, titleRow.getY(), l1.prefixW + drawSlack, titleRow.getHeight()),
                    juce::Justification::centredLeft, false);
        cursorX += l1.prefixW + l1.gapW;

        g.setColour (spec.colours.inkModel);
        g.drawText (mainStr,
                    juce::Rectangle<float> (cursorX, titleRow.getY(), l1.mainW + drawSlack, titleRow.getHeight()),
                    juce::Justification::centredLeft, false);
        cursorX += l1.mainW;
    }
    else
    {
        g.setColour (spec.colours.inkTitle);
        g.drawText (mainStr,
                    juce::Rectangle<float> (cursorX, titleRow.getY(), l1.mainW + drawSlack, titleRow.getHeight()),
                    juce::Justification::centredLeft, false);
        cursorX += l1.mainW;
    }

    // 3. Optional topology micro-badge beside title
    if (hasBadge)
    {
        const float bx = cursorX + badgeGapX;
        const float bh = (isStd ? 16.0f : 14.5f) * s;
        const float by = titleRow.getCentreY() - bh * 0.5f - 0.5f * s;
        const juce::Rectangle<float> badgeRect (bx, by, l1.badgeW, bh);
        g.setColour (spec.colours.accent.withAlpha (0.14f));
        g.fillRoundedRectangle (badgeRect, 3.0f * s);
        g.setColour (spec.colours.accent.withAlpha (0.50f));
        g.drawRoundedRectangle (badgeRect, 3.0f * s, 1.0f);
        g.setColour (spec.colours.accent);
        g.setFont (badgeFont);
        g.drawText (badgeStr, badgeRect, juce::Justification::centred, false);
        cursorX = bx + l1.badgeW;
    }

    // 4. Line 2: HABA THE JUT (+ optional bullet & category)
    g.setFont (brandFont);
    g.setColour (spec.colours.inkBrand);
    g.drawText (brandStr,
                juce::Rectangle<float> (textX, brandRow.getY(), brandW + drawSlack, brandRow.getHeight()),
                juce::Justification::centredLeft, false);

    float line2RightX = textX + brandW;
    if (drawCat)
    {
        const float dotCX = textX + brandW + dotPadX + dotDiam * 0.5f;
        const float dotCY = brandRow.getCentreY() - 0.3f * s;
        g.setColour (spec.colours.accent);
        g.fillEllipse (dotCX - dotDiam * 0.5f, dotCY - dotDiam * 0.5f, dotDiam, dotDiam);

        const float catX = dotCX + dotDiam * 0.5f + dotPadX;
        g.setColour (spec.colours.inkCategory);
        g.drawText (catStr,
                    juce::Rectangle<float> (catX, brandRow.getY(), catW + drawSlack, brandRow.getHeight()),
                    juce::Justification::centredLeft, false);
        line2RightX = catX + catW;
    }

    result.contentRightX = std::max (cursorX, line2RightX);

    // 5. Optional right hairline divider
    if (spec.drawDivider)
    {
        const float divX   = (spec.dividerX >= 0.0f) ? spec.dividerX : bounds.getRight();
        const float insetY = (spec.dividerInsetY >= 0.0f) ? spec.dividerInsetY : (bounds.getHeight() * 0.14f);
        g.setColour (spec.colours.divider);
        g.drawLine (divX, bounds.getY() + insetY, divX, bounds.getBottom() - insetY, 1.0f);
    }

    return result;
}

} // namespace haba::ui
