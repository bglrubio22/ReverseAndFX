#pragma once

#include <JuceHeader.h>

namespace jeyb
{
class StutterEngine
{
public:
    struct Params
    {
        int rateIndex = 1;          // 0=1/4, 1=1/8, 2=1/16, 3=1/32, 4=1/8T
        int repeats = 5;            // 1..16
        float buildPercent = 0.0f;  // 0..100
        float gatePercent = 80.0f;  // 10..100
        float fadeInPercent = 52.0f;// 0..100
        float filterPercent = 51.0f;// 0..100
        bool phone = false;
        int reverseMode = 0;        // 0=OFF, 1=ALL, 2=ALTERNATE
        float panPercent = 0.0f;    // 0..100
        float pitchSemitones = 0.0f;// -12..+12
        bool lowCut = false;
        float swellPercent = 30.0f; // 0..100
        float outputDb = 0.0f;      // -24..+6
    };

    static double getRateSeconds(int rateIndex, double bpm);

    static juce::AudioBuffer<float> renderStutter(const juce::AudioBuffer<float>& capturedStereo,
                                                  int chopStartSample,
                                                  int onsetSample,
                                                  double sampleRate,
                                                  double bpm,
                                                  const Params& params);
};
} // namespace jeyb
