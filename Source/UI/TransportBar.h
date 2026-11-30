#pragma once

#include <JuceHeader.h>
#include "../PluginProcessor.h"
#include "Palette.h"
#include "JeyBLookAndFeel.h"

namespace jeyb
{
// Night-purple pill with CAPTURE / PREVIEW / DRAG TO DAW
class TransportBar : public juce::Component,
                     private juce::Timer
{
public:
    TransportBar(ReverseAndFXProcessor& proc, JeyBLookAndFeel& lnf);
    ~TransportBar() override;

    void paint(juce::Graphics& g) override;

    void mouseMove(const juce::MouseEvent& e) override;
    void mouseExit(const juce::MouseEvent& e) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDrag(const juce::MouseEvent& e) override;
    void mouseUp(const juce::MouseEvent& e) override;

private:
    enum Slot
    {
        noSlot = -1,
        captureSlot = 0,
        previewSlot = 1,
        dragSlot = 2
    };

    void timerCallback() override;
    juce::Rectangle<float> getSlotBounds(int slot) const;
    int slotAt(juce::Point<float> pos) const;
    void launchSaveDialog();

    static void drawMicIcon(juce::Graphics& g, juce::Rectangle<float> area, juce::Colour colour);
    static void drawStopIcon(juce::Graphics& g, juce::Rectangle<float> area, juce::Colour colour);
    static void drawPlayIcon(juce::Graphics& g, juce::Rectangle<float> area, juce::Colour colour);
    static void drawDownloadIcon(juce::Graphics& g, juce::Rectangle<float> area, juce::Colour colour);

    void drawSlotContent(juce::Graphics& g, juce::Rectangle<float> slot, const juce::String& text,
                         int iconType, juce::Colour colour);

    ReverseAndFXProcessor& processor;
    JeyBLookAndFeel& lookAndFeel;

    int hoverSlot = noSlot;
    int pressedSlot = noSlot;
    bool externalDragStarted = false;
    float pulsePhase = 0.0f;

    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TransportBar)
};
} // namespace jeyb
