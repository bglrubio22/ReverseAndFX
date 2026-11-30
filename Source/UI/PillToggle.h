#pragma once

#include <JuceHeader.h>
#include "Palette.h"
#include "JeyBLookAndFeel.h"

namespace jeyb
{
class PillToggle : public juce::Component
{
public:
    PillToggle(juce::AudioProcessorValueTreeState& apvts,
               const juce::String& paramId,
               const juce::String& labelText,
               JeyBLookAndFeel& lnf)
        : lookAndFeel(lnf),
          title(labelText.toUpperCase())
    {
        button.setClickingTogglesState(true);
        addAndMakeVisible(button);
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(apvts, paramId, button);
    }

    void enablementChanged() override
    {
        button.setEnabled(isEnabled());
        repaint();
    }

    void resized() override
    {
        auto r = getLocalBounds();
        const int pillW = 46;
        const int pillH = 24;
        button.setBounds((r.getWidth() - pillW) / 2, 2, pillW, pillH);
    }

    void paint(juce::Graphics& g) override
    {
        const float alpha = isEnabled() ? 1.0f : Palette::disabledAlphaVal;
        const auto r = getLocalBounds().toFloat();
        g.setColour(Palette::darkPurple.withAlpha(0.75f * alpha));
        g.setFont(lookAndFeel.makeFont(9.0f, false, 0.14f));
        g.drawText(title, juce::Rectangle<float>(0.0f, r.getBottom() - 13.0f, r.getWidth(), 12.0f),
                   juce::Justification::centred, false);
    }

    juce::ToggleButton& getButton() noexcept { return button; }

private:
    JeyBLookAndFeel& lookAndFeel;
    juce::ToggleButton button;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
    juce::String title;
};
} // namespace jeyb
