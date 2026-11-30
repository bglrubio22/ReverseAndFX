#pragma once

#include <JuceHeader.h>

namespace jeyb
{
class WavExporter
{
public:
    static juce::String sanitizeToken(const juce::String& text)
    {
        return text.replaceCharacter('/', '-')
                   .replace(" ", "")
                   .trim();
    }

    static juce::String buildFilename(bool isFxMode,
                                      int revTypeIndex,
                                      const juce::String& revLengthText,
                                      int stRepeats,
                                      const juce::String& stRateText,
                                      double bpm,
                                      int exportIndex)
    {
        const int roundedBpm = juce::roundToInt(bpm);
        const juce::String numStr = juce::String(exportIndex).paddedLeft('0', 2);

        if (!isFxMode)
        {
            const juce::String typeStr = (revTypeIndex == 0) ? "Vocal" : "Instrument";
            juce::String lenStr = revLengthText.toLowerCase().replace(" ", "");
            lenStr = lenStr.replaceCharacter('/', '-');
            return "JeyB_Reverse_" + typeStr + "_" + lenStr + "_"
                   + juce::String(roundedBpm) + "bpm_" + numStr + ".wav";
        }
        else
        {
            const juce::String rateStr = stRateText.replaceCharacter('/', '-');
            return "JeyB_FX_Stutter_" + juce::String(stRepeats) + "x" + rateStr + "_"
                   + juce::String(roundedBpm) + "bpm_" + numStr + ".wav";
        }
    }

    static bool write24BitWav(const juce::File& targetFile,
                              const juce::AudioBuffer<float>& buffer,
                              double sampleRate)
    {
        if (buffer.getNumSamples() <= 0 || buffer.getNumChannels() <= 0 || sampleRate <= 0.0)
            return false;

        if (targetFile.existsAsFile())
            targetFile.deleteFile();

        targetFile.getParentDirectory().createDirectory();

        auto fileStream = std::make_unique<juce::FileOutputStream>(targetFile);
        if (!fileStream->openedOk())
            return false;

        juce::WavAudioFormat wavFormat;
        std::unique_ptr<juce::AudioFormatWriter> writer(
            wavFormat.createWriterFor(fileStream.get(),
                                      sampleRate,
                                      static_cast<unsigned int>(buffer.getNumChannels()),
                                      24,
                                      {},
                                      0));
        if (writer == nullptr)
            return false;

        fileStream.release(); // writer now owns the stream
        return writer->writeFromAudioSampleBuffer(buffer, 0, buffer.getNumSamples());
    }
};
} // namespace jeyb
