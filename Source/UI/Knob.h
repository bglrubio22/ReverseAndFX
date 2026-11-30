#pragma once

#include <JuceHeader.h>
#include "Palette.h"
#include "JeyBLookAndFeel.h"

namespace jeyb
{
class Knob : public juce::Component
{
public:
    Knob(juce::AudioProcessorValueTreeState& apvts,
         const juce::String& paramId,
         const juce::String& labelText,
         JeyBLookAndFeel& lnf,
         const juce::String& unitSuffix = "",
         int decimals = 0,
         bool bipolar = false,
         bool alwaysShowPlus = false)
        : lookAndFeel(lnf),
          title(labelText.toUpperCase()),
          suffix(unitSuffix),
          numDecimals(decimals),
          isBipolar(bipolar),
          showPlus(alwaysShowPlus)
    {
        slider.setSliderStyle(juce::Slider::RotaryVerticalDrag);
        slider.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        slider.setRotaryParameters(juce::MathConstants<float>::pi * 1.25f,
                                   juce::MathConstants<float>::pi * 2.75f,
                                   true);
        slider.setScrollWheelEnabled(true);
        slider.setMouseDragSensitivity(140);
        slider.getProperties().set("bipolar", isBipolar);

        if (auto* param = apvts.getParameter(paramId))
        {
            const float defVal = param->convertFrom0to1(param->getDefaultValue());
            slider.setDoubleClickReturnValue(true, static_cast<double>(defVal));
        }

        slider.onValueChange = [this] { updateValueText(); };
        addAndMakeVisible(slider);

        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(apvts, paramId, slider);

        // Must be set AFTER the attachment (the attachment installs its own text function),
        // so the popup bubble shows "70 %", "+0.0 st", "0.0 dB" like the label below the knob.
        slider.textFromValueFunction = [this] (double v)
        {
            return formatValue(v);
        };

        updateValueText();
    }

    ~Knob() override
    {
        slider.setPopupDisplayEnabled(false, false, nullptr);
    }

    void parentHierarchyChanged() override
    {
        if (auto* editor = findParentComponentOfClass<juce::AudioProcessorEditor>())
            slider.setPopupDisplayEnabled(true, false, editor);
    }

    void enablementChanged() override
    {
        slider.setEnabled(isEnabled());
        repaint();
    }

    void resized() override
    {
        auto area = getLocalBounds();
        const int labelBlockH = 26;
        const int dialSize = std::min(area.getWidth(), std::max(28, area.getHeight() - labelBlockH));
        slider.setBounds((area.getWidth() - dialSize) / 2, 0, dialSize, dialSize);
    }

    void paint(juce::Graphics& g) override
    {
        const float alpha = isEnabled() ? 1.0f : Palette::disabledAlphaVal;
        const auto area = getLocalBounds().toFloat();
        const float valueY = area.getBottom() - 25.0f;
        const float titleY = area.getBottom() - 12.0f;

        g.setColour(Palette::darkPurple.withAlpha(alpha));
        g.setFont(lookAndFeel.makeFont(11.0f, false, 0.03f));
        g.drawText(formattedValue, juce::Rectangle<float>(0.0f, valueY, area.getWidth(), 13.0f),
                   juce::Justification::centred, false);

        g.setColour(Palette::darkPurple.withAlpha(0.75f * alpha));
        g.setFont(lookAndFeel.makeFont(9.0f, false, 0.14f));
        g.drawText(title, juce::Rectangle<float>(0.0f, titleY, area.getWidth(), 12.0f),
                   juce::Justification::centred, false);
    }

    juce::Slider& getSlider() noexcept { return slider; }

private:
    juce::String formatValue(double v) const
    {
        juce::String numStr = (numDecimals <= 0)
                                  ? juce::String(juce::roundToInt(v))
                                  : juce::String(v, numDecimals);

        if ((isBipolar || showPlus) && v >= 0.0)
        {
            if (numDecimals <= 0 && juce::roundToInt(v) == 0 && !showPlus)
                numStr = "0";
            else if (v > 0.0 || showPlus)
                numStr = "+" + numStr;
        }

        if (suffix.isNotEmpty())
            numStr += " " + suffix;

        return numStr;
    }

    void updateValueText()
    {
        formattedValue = formatValue(slider.getValue());
        repaint();
    }

    JeyBLookAndFeel& lookAndFeel;
    juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    juce::String title;
    juce::String suffix;
    juce::String formattedValue;
    int numDecimals = 0;
    bool isBipolar = false;
    bool showPlus = false;
};
} // namespace jeyb