#pragma once

#include <JuceHeader.h>
#include <atomic>
#include <algorithm>
#include <cmath>

namespace jeyb
{
/*  Records the audio that passes through the plugin.

    Flow:  Idle --arm()--> Armed --(signal > -50 dBFS)--> Recording --(STOP / 1.5 s silence / 10 s)--> Ready
           Ready --extractTrimmedStereo()--> Idle

    Real-time rules: processAudioThread() never allocates or locks. All memory is allocated in prepare().
    A 50 ms pre-roll ring buffer keeps the soft start of a word that happens just before the trigger.
*/
class CaptureBuffer
{
public:
    enum class State : int
    {
        Idle = 0,
        Armed,
        Recording,
        Ready
    };

    static constexpr double maxCaptureSeconds      = 10.0;
    static constexpr double silenceAutoStopSeconds = 1.5;
    static constexpr double preRollSeconds         = 0.05;
    static constexpr float  thresholdGain          = 0.00316227766f; // -50 dBFS

    //==============================================================================
    // Called from prepareToPlay (never concurrently with processAudioThread)
    void prepare(double newSampleRate, int /*numChannels*/)
    {
        const juce::ScopedLock sl(storageLock);

        const double sr = newSampleRate > 0.0 ? newSampleRate : 44100.0;
        const int needed = static_cast<int>(std::ceil(sr * maxCaptureSeconds));
        const int preNeeded = std::max(1, static_cast<int>(std::ceil(sr * preRollSeconds)));

        const bool rateChanged = std::abs(sr - sampleRate.load()) > 0.5;

        if (rateChanged || storage.getNumSamples() != needed)
        {
            storage.setSize(2, needed, false, true, false);
            preRoll.setSize(2, preNeeded, false, true, false);
            storage.clear();
            preRoll.clear();
            capacity = needed;
            preRollCapacity = preNeeded;
            silenceLimitSamples = static_cast<int>(sr * silenceAutoStopSeconds);
            sampleRate.store(sr);

            // A new sample rate invalidates anything half-recorded
            resetCaptureState();
        }
    }

    //==============================================================================
    // AUDIO THREAD — lock-free, allocation-free
    void processAudioThread(const juce::AudioBuffer<float>& buffer) noexcept
    {
        const int n = buffer.getNumSamples();
        const int chs = buffer.getNumChannels();
        if (n <= 0 || chs <= 0 || capacity <= 0)
            return;

        float blockRms = 0.0f;
        float blockPeak = 0.0f;
        for (int ch = 0; ch < chs; ++ch)
        {
            blockRms  = std::max(blockRms,  buffer.getRMSLevel(ch, 0, n));
            blockPeak = std::max(blockPeak, buffer.getMagnitude(ch, 0, n));
        }
        currentRms.store(blockRms, std::memory_order_relaxed);

        auto st = static_cast<State>(state.load(std::memory_order_acquire));

        if (st == State::Armed)
        {
            if (preRollResetRequested.exchange(false, std::memory_order_acq_rel))
            {
                preRollWritePos = 0;
                preRollFilled = 0;
            }

            if (blockPeak < thresholdGain)
            {
                writeToPreRoll(buffer, n, chs);
                return;
            }

            int expected = static_cast<int>(State::Armed);
            if (! state.compare_exchange_strong(expected, static_cast<int>(State::Recording),
                                                std::memory_order_acq_rel))
                return; // user pressed STOP at the same moment

            // Start of the recording: pre-roll first (oldest -> newest)
            int w = 0;
            const int readStart = (preRollWritePos - preRollFilled + preRollCapacity) % preRollCapacity;
            for (int i = 0; i < preRollFilled && w < capacity; ++i, ++w)
            {
                const int idx = (readStart + i) % preRollCapacity;
                storage.setSample(0, w, preRoll.getSample(0, idx));
                storage.setSample(1, w, preRoll.getSample(1, idx));
            }

            writePos.store(w, std::memory_order_release);
            silentSamples = 0;
            st = State::Recording;
        }

        if (st == State::Recording)
        {
            int w = writePos.load(std::memory_order_relaxed);
            const int toWrite = std::min(n, capacity - w);

            if (toWrite > 0)
            {
                for (int ch = 0; ch < 2; ++ch)
                    storage.copyFrom(ch, w, buffer, std::min(ch, chs - 1), 0, toWrite);
                w += toWrite;
                writePos.store(w, std::memory_order_release);
            }

            if (blockPeak < thresholdGain)
                silentSamples += n;
            else
                silentSamples = 0;

            if (silentSamples >= silenceLimitSamples || w >= capacity)
                finish(w);
        }
    }

    //==============================================================================
    // MESSAGE THREAD
    void arm() noexcept
    {
        captureReady.store(false, std::memory_order_release);
        writePos.store(0, std::memory_order_release);
        recordedLength.store(0, std::memory_order_release);
        preRollResetRequested.store(true, std::memory_order_release);
        state.store(static_cast<int>(State::Armed), std::memory_order_release);
    }

    void stop() noexcept
    {
        int st = state.load(std::memory_order_acquire);

        if (st == static_cast<int>(State::Armed))
        {
            state.compare_exchange_strong(st, static_cast<int>(State::Idle), std::memory_order_acq_rel);
            return;
        }

        if (st == static_cast<int>(State::Recording))
            finish(writePos.load(std::memory_order_acquire));
    }

    void resetCaptureState() noexcept
    {
        state.store(static_cast<int>(State::Idle), std::memory_order_release);
        captureReady.store(false, std::memory_order_release);
        writePos.store(0, std::memory_order_release);
        recordedLength.store(0, std::memory_order_release);
    }

    // Returns true exactly once after a capture has finished
    bool consumeCaptureReady() noexcept
    {
        return captureReady.exchange(false, std::memory_order_acq_rel);
    }

    // Copies the finished capture, trims silence at both ends (-50 dBFS, 5 ms pre-roll, 50 ms tail)
    juce::AudioBuffer<float> extractTrimmedStereo()
    {
        const juce::ScopedLock sl(storageLock);
        juce::AudioBuffer<float> result;

        const int len = std::min(recordedLength.load(std::memory_order_acquire), storage.getNumSamples());
        state.store(static_cast<int>(State::Idle), std::memory_order_release);

        if (len <= 0)
            return result;

        auto peakAt = [this] (int i)
        {
            return std::max(std::abs(storage.getSample(0, i)), std::abs(storage.getSample(1, i)));
        };

        int first = 0;
        while (first < len && peakAt(first) < thresholdGain)
            ++first;

        if (first >= len)
            return result; // nothing above the threshold

        int last = len - 1;
        while (last > first && peakAt(last) < thresholdGain)
            --last;

        const double sr = sampleRate.load();
        const int start = std::max(0, first - static_cast<int>(sr * 0.005));
        const int end   = std::min(len - 1, last + static_cast<int>(sr * 0.050));
        const int trimmedLen = end - start + 1;

        result.setSize(2, trimmedLen);
        for (int ch = 0; ch < 2; ++ch)
            result.copyFrom(ch, 0, storage, ch, start, trimmedLen);

        return result;
    }

    //==============================================================================
    State getState() const noexcept { return static_cast<State>(state.load(std::memory_order_acquire)); }

    bool isArmedOrRecording() const noexcept
    {
        const auto st = getState();
        return st == State::Armed || st == State::Recording;
    }

    float getCurrentRms() const noexcept { return currentRms.load(std::memory_order_relaxed); }
    double getSampleRate() const noexcept { return sampleRate.load(); }

    double getRecordedSeconds() const noexcept
    {
        const double sr = sampleRate.load();
        switch (getState())
        {
            case State::Recording: return static_cast<double>(writePos.load(std::memory_order_relaxed)) / sr;
            case State::Ready:     return static_cast<double>(recordedLength.load(std::memory_order_relaxed)) / sr;
            case State::Idle:
            case State::Armed:
            default:               return 0.0;
        }
    }

private:
    void finish(int length) noexcept
    {
        recordedLength.store(length, std::memory_order_release);
        int expected = static_cast<int>(State::Recording);
        if (state.compare_exchange_strong(expected, static_cast<int>(State::Ready), std::memory_order_acq_rel))
            captureReady.store(true, std::memory_order_release);
    }

    void writeToPreRoll(const juce::AudioBuffer<float>& buffer, int n, int chs) noexcept
    {
        if (preRollCapacity <= 0)
            return;

        for (int i = 0; i < n; ++i)
        {
            preRoll.setSample(0, preRollWritePos, buffer.getSample(0, i));
            preRoll.setSample(1, preRollWritePos, buffer.getSample(std::min(1, chs - 1), i));
            preRollWritePos = (preRollWritePos + 1) % preRollCapacity;
        }
        preRollFilled = std::min(preRollCapacity, preRollFilled + n);
    }

    juce::CriticalSection storageLock; // prepare() vs extractTrimmedStereo() only (never the audio thread)
    juce::AudioBuffer<float> storage;
    juce::AudioBuffer<float> preRoll;

    int capacity = 0;
    int preRollCapacity = 0;
    int silenceLimitSamples = 66150;

    // audio-thread-only state
    int preRollWritePos = 0;
    int preRollFilled = 0;
    int silentSamples = 0;

    std::atomic<int>    state { static_cast<int>(State::Idle) };
    std::atomic<int>    writePos { 0 };
    std::atomic<int>    recordedLength { 0 };
    std::atomic<bool>   captureReady { false };
    std::atomic<bool>   preRollResetRequested { false };
    std::atomic<float>  currentRms { 0.0f };
    std::atomic<double> sampleRate { 44100.0 };
};
} // namespace jeyb
