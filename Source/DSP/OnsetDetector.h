#pragma once

#include <JuceHeader.h>
#include <vector>
#include <cmath>
#include <algorithm>

namespace jeyb
{
class OnsetDetector
{
public:
    // Detects attack sample using RMS energy in 5 ms windows
    static int detectOnset(const juce::AudioBuffer<float>& buffer, double sampleRate)
    {
        const int numSamples = buffer.getNumSamples();
        const int numChannels = buffer.getNumChannels();
        if (numSamples <= 0 || numChannels <= 0 || sampleRate <= 0.0)
            return 0;

        const int windowSamples = std::max(16, static_cast<int>(std::round(sampleRate * 0.005))); // 5 ms
        const int hopSamples = std::max(8, windowSamples / 4); // 1.25 ms hop

        std::vector<float> rmsEnv;
        std::vector<int> windowStartIndices;
        rmsEnv.reserve(static_cast<size_t>(numSamples / hopSamples + 1));
        windowStartIndices.reserve(static_cast<size_t>(numSamples / hopSamples + 1));

        float maxRms = 0.0f;

        for (int start = 0; start < numSamples; start += hopSamples)
        {
            const int len = std::min(windowSamples, numSamples - start);
            double sumSq = 0.0;
            for (int ch = 0; ch < numChannels; ++ch)
            {
                const float* data = buffer.getReadPointer(ch);
                for (int i = 0; i < len; ++i)
                {
                    const float s = data[start + i];
                    sumSq += static_cast<double>(s) * static_cast<double>(s);
                }
            }

            const float rms = static_cast<float>(std::sqrt(sumSq / static_cast<double>(len * numChannels)));
            rmsEnv.push_back(rms);
            windowStartIndices.push_back(start);
            if (rms > maxRms)
                maxRms = rms;
        }

        if (rmsEnv.empty() || maxRms < 1.0e-5f)
            return 0;

        // Threshold at 5% of peak RMS (and at least -45 dBFS) so soft consonants (s, f, ch)
        // still count as the start of the word
        constexpr float floorThreshold = 0.00562341325f;
        const float threshold = std::max(maxRms * 0.05f, floorThreshold);

        // Small safety pre-roll so the transient is never cut
        const int preRollSamples = static_cast<int>(sampleRate * 0.002); // 2 ms

        for (size_t i = 0; i < rmsEnv.size(); ++i)
        {
            if (rmsEnv[i] >= threshold)
            {
                // Refine to the first sample that exceeds half the threshold
                const int winStart = windowStartIndices[i];
                const int winEnd = std::min(numSamples, winStart + windowSamples);
                const float refineThresh = threshold * 0.5f;

                for (int s = winStart; s < winEnd; ++s)
                {
                    float peak = 0.0f;
                    for (int ch = 0; ch < numChannels; ++ch)
                        peak = std::max(peak, std::abs(buffer.getSample(ch, s)));
                    if (peak >= refineThresh)
                        return std::max(0, s - preRollSamples);
                }
                return std::max(0, winStart - preRollSamples);
            }
        }

        return 0;
    }
};
} // namespace jeyb
