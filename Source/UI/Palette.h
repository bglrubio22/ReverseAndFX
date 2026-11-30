#pragma once

#include <JuceHeader.h>

namespace jeyb::Palette
{
    inline const juce::Colour nightPurple    { 0xFF1A0B2E };
    inline const juce::Colour darkPurple     { 0xFF2D1457 };
    inline const juce::Colour mainPurple     { 0xFF7C3AED };
    inline const juce::Colour neonPurple     { 0xFFA855F7 };
    inline const juce::Colour lavenderTop    { 0xFFEDE4FF };
    inline const juce::Colour lavenderBottom { 0xFFD8C8FF };
    inline const juce::Colour white          { 0xFFFFFFFF };

    inline juce::Colour cardFill()      { return white.withAlpha(0.45f); }
    inline juce::Colour cardBorder()    { return white.withAlpha(0.60f); }
    inline juce::Colour cardShadow()    { return darkPurple.withAlpha(0.25f); }
    inline juce::Colour disabledAlpha(juce::Colour c) { return c.withMultipliedAlpha(0.35f); }

    constexpr float cardCornerRadius = 20.0f;
    constexpr float disabledAlphaVal = 0.35f;
}

namespace jeyb
{
    // UI text with accents (á, ñ, …, ×). Source files are compiled as UTF-8 (/utf-8 on MSVC).
    inline juce::String utf8(const char* text) { return juce::String::fromUTF8(text); }
}
