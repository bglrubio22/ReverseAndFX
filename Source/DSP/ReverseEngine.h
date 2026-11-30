#pragma once

#include <JuceHeader.h>
#include "ImpulseGenerator.h"

namespace jeyb
{
class ReverseEngine
{
public:
    struct Params
    {
        int typeIndex = 0;          // 0 = VOCAL, 1 = INSTRUMENT
        int lengthIndex = 2;        // 0=1/4, 1=1/2, 2=1 BAR, 3=2 BARS, 4=4 BARS
        float sizePercent = 70.0f;  // 0..100
        float tone = 0.0f;          // -100..+100
        float widthPercent = 120.0f;// 0..200
        bool tremActive = false;
        int tremRateIndex = 2;      // 0=1/4, 1=1/8, 2=1/16, 3=1/32
        float tremDepth = 60.0f;    // 0..100
        bool lowCut = false;
        float outputDb = 0.0f;      // -24..+6
    };

    static double getLengthSeconds(int lengthIndex, double bpm, int timeSigIndex);
    static double getTremoloRateSeconds(int rateIndex, double bpm);

    // Renders ONLY the reverse swell effect of exact duration lengthSeconds,
    // ending exactly at the attack point.
    static juce::AudioBuffer<float> renderSwell(const juce::AudioBuffer<float>& capturedStereo,
                                                int onsetSample,
                                                double sampleRate,
                                                double bpm,
                                                int timeSigIndex,
                                                const Params& params);

    // Builds an underlying swell buffer of custom duration for Stutter mode's SWELL knob.
    static juce::AudioBuffer<float> renderUnderlyingSwell(const juce::AudioBuffer<float>& capturedStereo,
                                                          int onsetSample,
                                                          double sampleRate,
                                                          int exactNumSamples);
};
} // namespace jeyb
