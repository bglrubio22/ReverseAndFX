#pragma once

#include <JuceHeader.h>
#include "../PluginProcessor.h"
#include "Palette.h"
#include "JeyBLookAndFeel.h"

namespace jeyb
{
// Night-purple screen: glowing ring (empty / armed / recording) or the swell / stutter waveform
class WaveformDisplay : public juce::Component,
                        public juce::FileDragAndDropTarget,
                        private juce::Timer
{
public:
    WaveformDisplay(ReverseAndFXProcessor& proc, JeyBLookAndFeel& lnf);
    ~WaveformDisplay() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

    void mouseMove(const juce::MouseEvent& e) override;
    void mouseDown(const juce::MouseEvent& e) override;
    void mouseDoubleClick(const juce::MouseEvent& e) override;

    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void fileDragEnter(const juce::StringArray& files, int x, int y) override;
    void fileDragExit(const juce::StringArray& files) override;
    void filesDropped(const juce::StringArray& files, int x, int y) override;

private:
    void timerCallback() override;

    juce::Rectangle<float> getWaveArea() const;
    juce::Rectangle<float> getEffectRegionBounds() const;
    juce::Rectangle<float> getDryRegionBounds() const;
    float getDryFraction() const;

    float drawChip(juce::Graphics& g, float x, float y, const juce::String& text,
                   bool dotFilled, float dotAlpha) const;
    void drawGlowRing(juce::Graphics& g, juce::Point<float> centre, float baseRadius,
                      float wobble, float glowStrength) const;
    void drawPeaks(juce::Graphics& g, const std::vector<float>& peaks, juce::Rectangle<float> area,
                   juce::Colour colour, bool withGlow, int maxBinsToDraw) const;
    void drawCapturedState(juce::Graphics& g);
    void drawEmptyOrRecordingState(juce::Graphics& g, bool armed, bool recording);

    static bool isAudioFile(const juce::String& path);

    ReverseAndFXProcessor& processor;
    JeyBLookAndFeel& lookAndFeel;

    ReverseAndFXProcessor::WaveformSnapshot snapshot;
    uint64_t lastRevision = 0;
    float revealProgress = 1.0f;
    bool pendingReveal = true;
    bool wasCapturing = false;
    float breathPhase = 0.0f;
    float smoothedRms = 0.0f;
    bool fileDragHover = false;
    juce::Rectangle<float> clearButtonArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(WaveformDisplay)
};
} // namespace jeyb
