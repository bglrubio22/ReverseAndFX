#pragma once

#include <JuceHeader.h>
#include "Palette.h"
#include "JeyBLookAndFeel.h"

namespace jeyb
{
// Pill-shaped segmented selector ("REVERSE | FX", "VOCAL | INSTRUMENT") bound to a choice parameter.
class SegmentedSelector : public juce::Component
{
public:
    SegmentedSelector(juce::AudioProcessorValueTreeState& apvts,
                      const juce::String& paramId,
                      juce::StringArray labels,
                      JeyBLookAndFeel& lnf,
                      float fontHeight = 10.5f)
        : lookAndFeel(lnf),
          options(std::move(labels)),
          textHeight(fontHeight)
    {
        if (auto* param = apvts.getParameter(paramId))
        {
            attachment = std::make_unique<juce::ParameterAttachment>(
                *param,
                [this] (float newValue)
                {
                    selected = juce::roundToInt(newValue);
                    repaint();
                },
                nullptr);
            attachment->sendInitialUpdate();
        }

        setMouseCursor(juce::MouseCursor::PointingHandCursor);
    }

    void paint(juce::Graphics& g) override
    {
        const auto bounds = getLocalBounds().toFloat();
        g.setColour(Palette::nightPurple);
        g.fillRoundedRectangle(bounds, bounds.getHeight() * 0.5f);

        const int n = options.size();
        if (n == 0)
            return;

        const auto inner = bounds.reduced(3.5f);
        const float segW = inner.getWidth() / static_cast<float>(n);

        for (int i = 0; i < n; ++i)
        {
            const juce::Rectangle<float> seg(inner.getX() + segW * static_cast<float>(i), inner.getY(),
                                             segW, inner.getHeight());
            const bool isSel = (i == selected);
            const bool isHover = (i == hoverIndex) && ! isSel;

            if (isSel)
            {
                g.setColour(Palette::mainPurple);
                g.fillRoundedRectangle(seg, seg.getHeight() * 0.5f);
            }
            else if (isHover)
            {
                g.setColour(Palette::white.withAlpha(0.08f));
                g.fillRoundedRectangle(seg, seg.getHeight() * 0.5f);
            }

            g.setColour(Palette::white.withAlpha(isSel ? 1.0f : 0.7f));
            g.setFont(lookAndFeel.makeFont(textHeight, false, 0.16f));
            g.drawText(options[i], seg, juce::Justification::centred, false);
        }
    }

    void mouseMove(const juce::MouseEvent& e) override
    {
        const int idx = indexAt(e.position.x);
        if (idx != hoverIndex)
        {
            hoverIndex = idx;
            repaint();
        }
    }

    void mouseExit(const juce::MouseEvent&) override
    {
        hoverIndex = -1;
        repaint();
    }

    void mouseUp(const juce::MouseEvent& e) override
    {
        if (attachment == nullptr || ! getLocalBounds().contains(e.getPosition()))
            return;

        const int idx = indexAt(e.position.x);
        if (idx >= 0 && idx != selected)
            attachment->setValueAsCompleteGesture(static_cast<float>(idx));
    }

private:
    int indexAt(float x) const
    {
        const int n = options.size();
        if (n == 0 || getWidth() <= 0)
            return -1;
        return juce::jlimit(0, n - 1, static_cast<int>(x / static_cast<float>(getWidth()) * static_cast<float>(n)));
    }

    JeyBLookAndFeel& lookAndFeel;
    juce::StringArray options;
    float textHeight = 10.5f;
    int selected = 0;
    int hoverIndex = -1;
    std::unique_ptr<juce::ParameterAttachment> attachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SegmentedSelector)
};
} // namespace jeyb
