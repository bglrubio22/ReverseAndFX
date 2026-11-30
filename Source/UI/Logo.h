#pragma once

#include <JuceHeader.h>
#include "Palette.h"
#include "JeyBLookAndFeel.h"

namespace jeyb
{
class Logo : public juce::Component
{
public:
    explicit Logo(JeyBLookAndFeel& lnf) : lookAndFeel(lnf) {}

    void paint(juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        const float iconSize = std::min(bounds.getHeight() - 4.0f, 36.0f);
        const auto iconRect = juce::Rectangle<float>(bounds.getX() + 2.0f,
                                                     bounds.getCentreY() - iconSize * 0.5f,
                                                     iconSize, iconSize);

        // Soft purple shadow behind circle
        juce::Path circlePath;
        circlePath.addEllipse(iconRect);
        juce::DropShadow shadow(Palette::darkPurple.withAlpha(0.28f), 6, { 0, 2 });
        shadow.drawForPath(g, circlePath);

        // mainPurple circle
        g.setColour(Palette::mainPurple);
        g.fillPath(circlePath);

        // White waveform growing toward the right inside circle (pure juce::Path)
        juce::Path wave;
        const float cx = iconRect.getCentreX();
        const float cy = iconRect.getCentreY();
        const float r  = iconSize * 0.5f;

        const float heights[] = { 0.12f, 0.20f, 0.30f, 0.44f, 0.62f, 0.82f };
        const int numBars = 6;
        const float startX = cx - r * 0.54f;
        const float stepX  = (r * 1.08f) / static_cast<float>(numBars - 1);

        for (int i = 0; i < numBars; ++i)
        {
            const float bx = startX + static_cast<float>(i) * stepX;
            const float halfH = (iconSize * 0.34f) * heights[i];
            wave.addRoundedRectangle(bx - 1.15f, cy - halfH, 2.3f, halfH * 2.0f, 1.15f);
        }

        g.setColour(Palette::white);
        g.fillPath(wave);

        // Typography to the right of icon
        const auto textArea = bounds.withTrimmedLeft(iconRect.getRight() + 8.0f);
        const float topY = textArea.getY() + 1.0f;

        g.setColour(Palette::darkPurple.withAlpha(0.75f));
        g.setFont(lookAndFeel.makeFont(8.5f, false, 0.14f));
        g.drawText("by JeyB", juce::Rectangle<float>(textArea.getX(), topY, textArea.getWidth(), 10.0f),
                   juce::Justification::centredLeft, false);

        g.setColour(Palette::darkPurple);
        g.setFont(lookAndFeel.makeFont(18.0f, true, 0.02f));
        g.drawText("REVERSE", juce::Rectangle<float>(textArea.getX(), topY + 8.0f, textArea.getWidth(), 18.0f),
                   juce::Justification::centredLeft, false);

        g.setFont(lookAndFeel.makeFont(13.0f, true, 0.06f));
        g.drawText("& FX", juce::Rectangle<float>(textArea.getX() + 1.0f, topY + 24.0f, textArea.getWidth(), 14.0f),
                   juce::Justification::centredLeft, false);
    }

private:
    JeyBLookAndFeel& lookAndFeel;
};
} // namespace jeyb
