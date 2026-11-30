#pragma once

#include <JuceHeader.h>
#include "PluginProcessor.h"
#include "UI/JeyBLookAndFeel.h"

class ReverseAndFXEditor : public juce::AudioProcessorEditor
{
public:
    explicit ReverseAndFXEditor(ReverseAndFXProcessor&);
    ~ReverseAndFXEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

    static constexpr int baseWidth  = 620;
    static constexpr int baseHeight = 800;

private:
    ReverseAndFXProcessor& processorRef;

    // Declared before `content` so it outlives every component that uses it
    jeyb::JeyBLookAndFeel lnf;

    // Everything is laid out at 620 x 800 inside this component and scaled with an AffineTransform
    std::unique_ptr<juce::Component> content;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ReverseAndFXEditor)
};
