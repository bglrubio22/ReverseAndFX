#pragma once

#include <JuceHeader.h>
#include "DSP/CaptureBuffer.h"
#include "DSP/OnsetDetector.h"
#include "DSP/ReverseEngine.h"
#include "DSP/StutterEngine.h"
#include "DSP/WavExporter.h"

#include <array>
#include <atomic>
#include <vector>

class ReverseAndFXProcessor : public juce::AudioProcessor,
                              private juce::AudioProcessorValueTreeState::Listener,
                              private juce::Timer
{
public:
    ReverseAndFXProcessor();
    ~ReverseAndFXProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String& newName) override;

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    // Transport / Capture controls (called from message thread)
    void toggleCapture();
    void clearCapture();
    void togglePreview();
    void stopPreview();

    bool loadAudioFile(const juce::File& file);

    // Tempo & Time Signature state
    bool isUsingHostBpm() const noexcept { return useHostBpm.load(std::memory_order_relaxed); }
    void setUseHostBpm(bool shouldUseHost);
    double getEffectiveBpm() const noexcept;
    void setManualBpm(double bpm);

    bool isUsingHostTimeSig() const noexcept { return useHostTimeSig.load(std::memory_order_relaxed); }
    void setUseHostTimeSig(bool shouldUseHost);
    int getEffectiveTimeSigIndex() const noexcept; // 0=4/4, 1=3/4, 2=6/8
    void setManualTimeSigIndex(int idx);
    juce::String getEffectiveTimeSigString() const;

    // Chop controls for FX mode
    bool isManualChop() const noexcept { return manualChopActive.load(std::memory_order_relaxed); }
    void setManualChopNormalized(float normPosInDry);
    void resetChopToAuto();
    float getChopNormalizedInDry() const noexcept;

    // UI Status queries
    jeyb::CaptureBuffer::State getCaptureState() const noexcept { return captureBuffer.getState(); }
    float getInputRms() const noexcept { return captureBuffer.getCurrentRms(); }
    double getRecordingSeconds() const noexcept { return captureBuffer.getRecordedSeconds(); }
    bool hasCapture() const noexcept { return hasCapturedAudio.load(std::memory_order_acquire); }
    double getCapturedDurationSeconds() const noexcept { return capturedDurationSec.load(std::memory_order_relaxed); }

    bool isPreviewPlaying() const noexcept { return previewPlaying.load(std::memory_order_acquire); }
    float getPreviewNormalizedPosition() const noexcept;

    bool isFxModeActive() const noexcept;
    bool isRendering() const noexcept { return renderingInProgress.load(std::memory_order_acquire); }

    struct WaveformSnapshot
    {
        std::vector<float> effectPeaks;
        std::vector<float> dryPeaks;
        float effectDurationSec = 0.0f;
        float dryDurationSec = 0.0f;
        float chopStartNormInDry = 0.0f;
        float chopWidthNormInDry = 0.1f;
        bool manualChop = false;
        uint64_t revision = 0;
    };

    WaveformSnapshot getWaveformSnapshot() const;

    juce::File exportTempWavForDrag();
    bool exportWavToFile(const juce::File& targetFile);
    juce::String getNextExportFilenamePreview() const;

private:
    struct RenderSlot
    {
        juce::AudioBuffer<float> previewBuffer;
        juce::AudioBuffer<float> effectOnlyBuffer;
        int attackSampleInPreview = 0;
        double sampleRate = 44100.0;
    };

    void parameterChanged(const juce::String& parameterID, float newValue) override;
    void timerCallback() override;

    void scheduleRenderDebounced();
    void triggerRenderNow();
    void executeBackgroundRender(uint64_t jobId);

    void updateHostTimingFromPlayHead(const juce::Optional<juce::AudioPlayHead::PositionInfo>& pos);

    juce::AudioProcessorValueTreeState apvts;
    jeyb::CaptureBuffer captureBuffer;
    juce::AudioFormatManager formatManager;

    double currentSampleRate = 44100.0;

    // Captured source audio (protected by captureMutex for UI/render threads only, never locked in processBlock)
    mutable juce::CriticalSection captureMutex;
    juce::AudioBuffer<float> capturedStereo;
    int detectedOnsetSample = 0;
    int manualChopSample = 0;
    std::atomic<bool> manualChopActive { false };
    std::atomic<bool> hasCapturedAudio { false };
    std::atomic<double> capturedDurationSec { 0.0 };

    // Wait-free triple buffer for real-time preview playback in processBlock
    std::array<RenderSlot, 3> renderSlots;
    int producerSlotIdx = 0;
    std::atomic<int> readySlotIdx { 1 };
    int consumerSlotIdx = 2;

    std::atomic<bool> previewPlaying { false };
    std::atomic<int> previewPlayhead { 0 };
    std::atomic<int> previewTotalSamples { 0 };

    // Latest exportable effect-only buffer & waveform snapshot (UI/background threads only)
    mutable juce::CriticalSection exportMutex;
    juce::AudioBuffer<float> latestEffectOnly;
    double latestEffectSampleRate = 44100.0;
    WaveformSnapshot latestWaveform;
    std::atomic<int> exportCounter { 1 };

    // Tempo & time signature
    std::atomic<bool> useHostBpm { true };
    std::atomic<double> hostBpm { 97.0 };
    std::atomic<double> manualBpm { 97.0 };

    std::atomic<bool> useHostTimeSig { true };
    std::atomic<int> hostTimeSigIndex { 0 };   // 0=4/4, 1=3/4, 2=6/8
    std::atomic<int> manualTimeSigIndex { 0 };

    // Background render worker (1 thread so renders serialize cleanly)
    juce::ThreadPool renderPool { 1 };
    std::atomic<uint64_t> latestJobId { 0 };
    std::atomic<bool> pendingDebouncedRender { false };
    std::atomic<juce::int64> debounceDeadlineMs { 0 }; // written from any thread (automation)
    std::atomic<bool> renderingInProgress { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ReverseAndFXProcessor)
};