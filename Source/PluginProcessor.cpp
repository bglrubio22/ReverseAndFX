#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    std::vector<float> computePeaks(const juce::AudioBuffer<float>& buf, int numBins)
    {
        std::vector<float> peaks(static_cast<size_t>(numBins), 0.0f);
        const int n = buf.getNumSamples();
        const int chs = buf.getNumChannels();
        if (n <= 0 || chs <= 0 || numBins <= 0)
            return peaks;

        for (int b = 0; b < numBins; ++b)
        {
            const int start = (b * n) / numBins;
            const int end   = std::max(start + 1, ((b + 1) * n) / numBins);
            float p = 0.0f;
            for (int ch = 0; ch < chs; ++ch)
            {
                const float* ptr = buf.getReadPointer(ch);
                for (int i = start; i < end && i < n; ++i)
                    p = std::max(p, std::abs(ptr[i]));
            }
            peaks[static_cast<size_t>(b)] = juce::jlimit(0.0f, 1.0f, p);
        }
        return peaks;
    }
}

ReverseAndFXProcessor::ReverseAndFXProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMETERS", createParameterLayout())
{
    formatManager.registerBasicFormats();

    static const char* paramIds[] = {
        "mode",
        "revType", "revLength", "revSize", "revTone", "revWidth",
        "tremActive", "tremRate", "tremDepth", "revLowCut", "revOutput",
        "stRate", "stRepeats", "stBuild", "stGate", "stFadeIn", "stFilter",
        "stPhone", "stReverse", "stPan", "stPitch",
        "fxLowCut", "fxSwell", "fxOutput"
    };

    for (const auto* id : paramIds)
        apvts.addParameterListener(id, this);

    setLatencySamples(0);
    startTimerHz(30);
}

ReverseAndFXProcessor::~ReverseAndFXProcessor()
{
    stopTimer();
    renderPool.removeAllJobs(true, 3000);

    static const char* paramIds[] = {
        "mode",
        "revType", "revLength", "revSize", "revTone", "revWidth",
        "tremActive", "tremRate", "tremDepth", "revLowCut", "revOutput",
        "stRate", "stRepeats", "stBuild", "stGate", "stFadeIn", "stFilter",
        "stPhone", "stReverse", "stPan", "stPitch",
        "fxLowCut", "fxSwell", "fxOutput"
    };

    for (const auto* id : paramIds)
        apvts.removeParameterListener(id, this);
}

juce::AudioProcessorValueTreeState::ParameterLayout ReverseAndFXProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("mode", 1), "Mode",
        juce::StringArray { "REVERSE", "FX" }, 0));

    // REVERSE mode
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("revType", 1), "Reverb Type",
        juce::StringArray { "VOCAL", "INSTRUMENT" }, 0));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("revLength", 1), "Length",
        juce::StringArray { "1/4", "1/2", "1 BAR", "2 BARS", "4 BARS" }, 2));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("revSize", 1), "Size",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 70.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("revTone", 1), "Tone",
        juce::NormalisableRange<float>(-100.0f, 100.0f, 0.1f), 0.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("revWidth", 1), "Width",
        juce::NormalisableRange<float>(0.0f, 200.0f, 0.1f), 120.0f));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("tremActive", 1), "Tremolo Active", false));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("tremRate", 1), "Tremolo Rate",
        juce::StringArray { "1/4", "1/8", "1/16", "1/32" }, 2));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("tremDepth", 1), "Tremolo Depth",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 60.0f));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("revLowCut", 1), "Reverse Low Cut", false));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("revOutput", 1), "Reverse Output",
        juce::NormalisableRange<float>(-24.0f, 6.0f, 0.1f), 0.0f));

    // FX mode (Stutter)
    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("stRate", 1), "Stutter Rate",
        juce::StringArray { "1/4", "1/8", "1/16", "1/32", "1/8T" }, 1));

    params.push_back(std::make_unique<juce::AudioParameterInt>(
        juce::ParameterID("stRepeats", 1), "Repeats", 1, 16, 5));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("stBuild", 1), "Build",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("stGate", 1), "Gate",
        juce::NormalisableRange<float>(10.0f, 100.0f, 0.1f), 80.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("stFadeIn", 1), "Fade In",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 52.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("stFilter", 1), "Filter",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 51.0f));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("stPhone", 1), "Phone", false));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID("stReverse", 1), "Stutter Reverse",
        juce::StringArray { "OFF", "ALL", "ALTERNATE" }, 0));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("stPan", 1), "Pan",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 0.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("stPitch", 1), "Pitch",
        juce::NormalisableRange<float>(-12.0f, 12.0f, 0.1f), 0.0f));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID("fxLowCut", 1), "FX Low Cut", false));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("fxSwell", 1), "Swell",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.1f), 30.0f));

    params.push_back(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID("fxOutput", 1), "FX Output",
        juce::NormalisableRange<float>(-24.0f, 6.0f, 0.1f), 0.0f));

    return { params.begin(), params.end() };
}

const juce::String ReverseAndFXProcessor::getName() const { return JucePlugin_Name; }
bool ReverseAndFXProcessor::acceptsMidi() const { return false; }
bool ReverseAndFXProcessor::producesMidi() const { return false; }
bool ReverseAndFXProcessor::isMidiEffect() const { return false; }
double ReverseAndFXProcessor::getTailLengthSeconds() const { return 0.0; }

int ReverseAndFXProcessor::getNumPrograms() { return 1; }
int ReverseAndFXProcessor::getCurrentProgram() { return 0; }
void ReverseAndFXProcessor::setCurrentProgram(int) {}
const juce::String ReverseAndFXProcessor::getProgramName(int) { return {}; }
void ReverseAndFXProcessor::changeProgramName(int, const juce::String&) {}

void ReverseAndFXProcessor::prepareToPlay(double sampleRate, int)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;
    captureBuffer.prepare(currentSampleRate, 2);
}

void ReverseAndFXProcessor::releaseResources() {}

bool ReverseAndFXProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto& mainOut = layouts.getMainOutputChannelSet();
    const auto& mainIn  = layouts.getMainInputChannelSet();

    if (mainOut != juce::AudioChannelSet::stereo() && mainOut != juce::AudioChannelSet::mono())
        return false;

    return mainIn == mainOut;
}

void ReverseAndFXProcessor::updateHostTimingFromPlayHead(const juce::Optional<juce::AudioPlayHead::PositionInfo>& pos)
{
    if (!pos.hasValue())
        return;

    if (auto bpmVal = pos->getBpm())
    {
        if (*bpmVal >= 20.0 && *bpmVal <= 300.0)
            hostBpm.store(juce::jlimit(40.0, 240.0, *bpmVal), std::memory_order_relaxed);
    }

    if (auto ts = pos->getTimeSignature())
    {
        if (ts->numerator == 4 && ts->denominator == 4)
            hostTimeSigIndex.store(0, std::memory_order_relaxed);
        else if (ts->numerator == 3 && ts->denominator == 4)
            hostTimeSigIndex.store(1, std::memory_order_relaxed);
        else if (ts->numerator == 6 && ts->denominator == 8)
            hostTimeSigIndex.store(2, std::memory_order_relaxed);
    }
}

void ReverseAndFXProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    midiMessages.clear();

    // Update host tempo/time signature (lock-free, no allocation)
    if (auto* ph = getPlayHead())
        updateHostTimingFromPlayHead(ph->getPosition());

    // Capture incoming audio without altering output
    captureBuffer.processAudioThread(buffer);

    // Swap in latest background-rendered preview buffer if ready (wait-free triple buffer)
    if ((readySlotIdx.load(std::memory_order_relaxed) & 0x10) != 0)
    {
        const int swapped = readySlotIdx.exchange(consumerSlotIdx, std::memory_order_acq_rel);
        consumerSlotIdx = swapped & 0x0F;
        previewTotalSamples.store(renderSlots[static_cast<size_t>(consumerSlotIdx)].previewBuffer.getNumSamples(),
                                  std::memory_order_relaxed);
    }

    // If previewing, output rendered buffer; otherwise pass input through completely unmodified
    if (previewPlaying.load(std::memory_order_acquire))
    {
        const auto& src = renderSlots[static_cast<size_t>(consumerSlotIdx)].previewBuffer;
        const int total = src.getNumSamples();
        const int numSamples = buffer.getNumSamples();
        const int outCh = buffer.getNumChannels();
        int playhead = previewPlayhead.load(std::memory_order_relaxed);

        if (total <= 0 || playhead >= total)
        {
            buffer.clear();
            previewPlaying.store(false, std::memory_order_release);
            previewPlayhead.store(0, std::memory_order_relaxed);
            return;
        }

        const int toCopy = std::min(numSamples, total - playhead);
        for (int ch = 0; ch < outCh; ++ch)
        {
            const int srcCh = std::min(ch, src.getNumChannels() - 1);
            buffer.copyFrom(ch, 0, src, srcCh, playhead, toCopy);
            if (toCopy < numSamples)
                buffer.clear(ch, toCopy, numSamples - toCopy);
        }

        playhead += toCopy;
        if (playhead >= total)
        {
            previewPlaying.store(false, std::memory_order_release);
            previewPlayhead.store(0, std::memory_order_relaxed);
        }
        else
        {
            previewPlayhead.store(playhead, std::memory_order_relaxed);
        }
    }
}

void ReverseAndFXProcessor::parameterChanged(const juce::String&, float)
{
    if (hasCapturedAudio.load(std::memory_order_acquire))
        scheduleRenderDebounced();
}

void ReverseAndFXProcessor::timerCallback()
{
    if (captureBuffer.consumeCaptureReady())
    {
        auto trimmed = captureBuffer.extractTrimmedStereo();
        if (trimmed.getNumSamples() > 0)
        {
            const int onset = jeyb::OnsetDetector::detectOnset(trimmed, captureBuffer.getSampleRate());
            {
                const juce::ScopedLock sl(captureMutex);
                capturedStereo = std::move(trimmed);
                detectedOnsetSample = onset;
                manualChopSample = onset;
                manualChopActive.store(false, std::memory_order_relaxed);
                capturedDurationSec.store(
                    static_cast<double>(capturedStereo.getNumSamples()) / captureBuffer.getSampleRate(),
                    std::memory_order_relaxed);
            }
            hasCapturedAudio.store(true, std::memory_order_release);
            triggerRenderNow();
        }
    }

    if (pendingDebouncedRender.load(std::memory_order_acquire))
    {
        if (juce::Time::currentTimeMillis() >= debounceDeadlineMs)
        {
            pendingDebouncedRender.store(false, std::memory_order_release);
            triggerRenderNow();
        }
    }
}

void ReverseAndFXProcessor::toggleCapture()
{
    if (captureBuffer.isArmedOrRecording())
    {
        captureBuffer.stop();
        // Immediately check if audio was captured before the 30 Hz timer fires
        timerCallback();
    }
    else
    {
        stopPreview();
        captureBuffer.arm();
    }
}

void ReverseAndFXProcessor::clearCapture()
{
    stopPreview();
    captureBuffer.resetCaptureState();
    hasCapturedAudio.store(false, std::memory_order_release);
    capturedDurationSec.store(0.0, std::memory_order_relaxed);

    {
        const juce::ScopedLock sl(captureMutex);
        capturedStereo.setSize(0, 0);
        detectedOnsetSample = 0;
        manualChopSample = 0;
        manualChopActive.store(false, std::memory_order_relaxed);
    }

    {
        const juce::ScopedLock sl(exportMutex);
        latestEffectOnly.setSize(0, 0);
        latestWaveform = WaveformSnapshot {};
    }
}

void ReverseAndFXProcessor::togglePreview()
{
    if (!hasCapturedAudio.load(std::memory_order_acquire))
        return;

    if (previewPlaying.load(std::memory_order_acquire))
    {
        stopPreview();
    }
    else
    {
        previewPlayhead.store(0, std::memory_order_relaxed);
        previewPlaying.store(true, std::memory_order_release);
    }
}

void ReverseAndFXProcessor::stopPreview()
{
    previewPlaying.store(false, std::memory_order_release);
    previewPlayhead.store(0, std::memory_order_relaxed);
}

bool ReverseAndFXProcessor::loadAudioFile(const juce::File& file)
{
    std::unique_ptr<juce::AudioFormatReader> reader(formatManager.createReaderFor(file));
    if (reader == nullptr || reader->lengthInSamples <= 0)
        return false;

    const double srcRate = reader->sampleRate > 0.0 ? reader->sampleRate : 44100.0;
    const double dstRate = currentSampleRate > 0.0 ? currentSampleRate : 44100.0;
    const int maxSrcSamples = static_cast<int>(std::min<juce::int64>(
        reader->lengthInSamples,
        static_cast<juce::int64>(std::ceil(srcRate * jeyb::CaptureBuffer::maxCaptureSeconds))));

    if (maxSrcSamples <= 0)
        return false;

    juce::AudioBuffer<float> raw(2, maxSrcSamples);
    raw.clear();
    const bool readMono = (reader->numChannels == 1);
    reader->read(&raw, 0, maxSrcSamples, 0, true, !readMono);
    if (readMono)
        raw.copyFrom(1, 0, raw, 0, 0, maxSrcSamples);

    // Resample if file sample rate differs from host sample rate
    juce::AudioBuffer<float> resampled;
    if (std::abs(srcRate - dstRate) > 1.0)
    {
        const double ratio = srcRate / dstRate;
        const int dstLen = std::max(1, static_cast<int>(std::round(static_cast<double>(maxSrcSamples) / ratio)));
        resampled.setSize(2, dstLen);

        juce::AudioBuffer<float> padded(2, maxSrcSamples + 16);
        padded.clear();
        for (int ch = 0; ch < 2; ++ch)
            padded.copyFrom(ch, 0, raw, ch, 0, maxSrcSamples);

        for (int ch = 0; ch < 2; ++ch)
        {
            juce::LagrangeInterpolator interp;
            interp.reset();
            interp.process(ratio, padded.getReadPointer(ch), resampled.getWritePointer(ch), dstLen);
        }
    }
    else
    {
        resampled = std::move(raw);
    }

    // Trim silence
    const int len = resampled.getNumSamples();
    constexpr float thresh = 0.00316227766f;
    int first = 0;
    while (first < len && std::max(std::abs(resampled.getSample(0, first)),
                                   std::abs(resampled.getSample(1, first))) <= thresh)
        ++first;

    if (first >= len)
        first = 0;

    int last = len - 1;
    while (last > first && std::max(std::abs(resampled.getSample(0, last)),
                                    std::abs(resampled.getSample(1, last))) <= thresh)
        --last;

    const int preRoll = static_cast<int>(dstRate * 0.005);
    const int startIdx = std::max(0, first - preRoll);
    const int endIdx   = std::min(len - 1, last + preRoll);
    const int trimmedLen = endIdx - startIdx + 1;

    juce::AudioBuffer<float> trimmed(2, trimmedLen);
    for (int ch = 0; ch < 2; ++ch)
        trimmed.copyFrom(ch, 0, resampled, ch, startIdx, trimmedLen);

    const int onset = jeyb::OnsetDetector::detectOnset(trimmed, dstRate);

    stopPreview();
    captureBuffer.resetCaptureState();

    {
        const juce::ScopedLock sl(captureMutex);
        capturedStereo = std::move(trimmed);
        detectedOnsetSample = onset;
        manualChopSample = onset;
        manualChopActive.store(false, std::memory_order_relaxed);
        capturedDurationSec.store(static_cast<double>(capturedStereo.getNumSamples()) / dstRate,
                                  std::memory_order_relaxed);
    }

    hasCapturedAudio.store(true, std::memory_order_release);
    triggerRenderNow();
    return true;
}

void ReverseAndFXProcessor::setUseHostBpm(bool shouldUseHost)
{
    useHostBpm.store(shouldUseHost, std::memory_order_relaxed);
    if (hasCapturedAudio.load(std::memory_order_acquire))
        scheduleRenderDebounced();
}

double ReverseAndFXProcessor::getEffectiveBpm() const noexcept
{
    return useHostBpm.load(std::memory_order_relaxed)
               ? hostBpm.load(std::memory_order_relaxed)
               : manualBpm.load(std::memory_order_relaxed);
}

void ReverseAndFXProcessor::setManualBpm(double bpm)
{
    manualBpm.store(juce::jlimit(40.0, 240.0, bpm), std::memory_order_relaxed);
    useHostBpm.store(false, std::memory_order_relaxed);
    if (hasCapturedAudio.load(std::memory_order_acquire))
        scheduleRenderDebounced();
}

void ReverseAndFXProcessor::setUseHostTimeSig(bool shouldUseHost)
{
    useHostTimeSig.store(shouldUseHost, std::memory_order_relaxed);
    if (hasCapturedAudio.load(std::memory_order_acquire))
        scheduleRenderDebounced();
}

int ReverseAndFXProcessor::getEffectiveTimeSigIndex() const noexcept
{
    return useHostTimeSig.load(std::memory_order_relaxed)
               ? hostTimeSigIndex.load(std::memory_order_relaxed)
               : manualTimeSigIndex.load(std::memory_order_relaxed);
}

void ReverseAndFXProcessor::setManualTimeSigIndex(int idx)
{
    manualTimeSigIndex.store(juce::jlimit(0, 2, idx), std::memory_order_relaxed);
    useHostTimeSig.store(false, std::memory_order_relaxed);
    if (hasCapturedAudio.load(std::memory_order_acquire))
        scheduleRenderDebounced();
}

juce::String ReverseAndFXProcessor::getEffectiveTimeSigString() const
{
    switch (getEffectiveTimeSigIndex())
    {
        case 1: return "3/4";
        case 2: return "6/8";
        default: return "4/4";
    }
}

void ReverseAndFXProcessor::setManualChopNormalized(float normPosInDry)
{
    if (!hasCapturedAudio.load(std::memory_order_acquire))
        return;

    {
        const juce::ScopedLock sl(captureMutex);
        const int dryAvailable = std::max(1, capturedStereo.getNumSamples() - detectedOnsetSample);
        const int offset = static_cast<int>(std::round(juce::jlimit(0.0f, 0.98f, normPosInDry) * static_cast<float>(dryAvailable)));
        manualChopSample = juce::jlimit(0, std::max(0, capturedStereo.getNumSamples() - 1), detectedOnsetSample + offset);
        manualChopActive.store(true, std::memory_order_relaxed);
    }

    scheduleRenderDebounced();
}

void ReverseAndFXProcessor::resetChopToAuto()
{
    if (!hasCapturedAudio.load(std::memory_order_acquire))
        return;

    {
        const juce::ScopedLock sl(captureMutex);
        manualChopSample = detectedOnsetSample;
        manualChopActive.store(false, std::memory_order_relaxed);
    }

    scheduleRenderDebounced();
}

float ReverseAndFXProcessor::getChopNormalizedInDry() const noexcept
{
    const juce::ScopedLock sl(captureMutex);
    const int dryLen = std::max(1, capturedStereo.getNumSamples() - detectedOnsetSample);
    if (!manualChopActive.load(std::memory_order_relaxed))
        return 0.0f;
    return juce::jlimit(0.0f, 1.0f, static_cast<float>(manualChopSample - detectedOnsetSample) / static_cast<float>(dryLen));
}

float ReverseAndFXProcessor::getPreviewNormalizedPosition() const noexcept
{
    const int total = previewTotalSamples.load(std::memory_order_relaxed);
    if (!previewPlaying.load(std::memory_order_acquire) || total <= 0)
        return 0.0f;
    return juce::jlimit(0.0f, 1.0f, static_cast<float>(previewPlayhead.load(std::memory_order_relaxed)) / static_cast<float>(total));
}

bool ReverseAndFXProcessor::isFxModeActive() const noexcept
{
    return juce::roundToInt(apvts.getRawParameterValue("mode")->load()) == 1;
}

ReverseAndFXProcessor::WaveformSnapshot ReverseAndFXProcessor::getWaveformSnapshot() const
{
    const juce::ScopedLock sl(exportMutex);
    return latestWaveform;
}

void ReverseAndFXProcessor::scheduleRenderDebounced()
{
    debounceDeadlineMs = juce::Time::currentTimeMillis() + 150;
    pendingDebouncedRender.store(true, std::memory_order_release);
}

void ReverseAndFXProcessor::triggerRenderNow()
{
    const uint64_t jobId = ++latestJobId;
    renderingInProgress.store(true, std::memory_order_release);
    renderPool.addJob([this, jobId] { executeBackgroundRender(jobId); });
}

void ReverseAndFXProcessor::executeBackgroundRender(uint64_t jobId)
{
    if (jobId != latestJobId.load(std::memory_order_acquire))
        return;

    juce::AudioBuffer<float> sourceCopy;
    int onset = 0;
    int chopSample = 0;
    bool isManualChopFlag = false;

    {
        const juce::ScopedLock sl(captureMutex);
        if (capturedStereo.getNumSamples() <= 0)
        {
            renderingInProgress.store(false, std::memory_order_release);
            return;
        }
        sourceCopy = capturedStereo;
        onset = detectedOnsetSample;
        chopSample = manualChopActive.load(std::memory_order_relaxed) ? manualChopSample : detectedOnsetSample;
        isManualChopFlag = manualChopActive.load(std::memory_order_relaxed);
    }

    const double sr = currentSampleRate > 0.0 ? currentSampleRate : 44100.0;
    const double bpm = getEffectiveBpm();
    const int timeSigIdx = getEffectiveTimeSigIndex();
    const bool fxMode = isFxModeActive();

    juce::AudioBuffer<float> effectOnly;
    double stepSecForVis = 0.25;

    if (!fxMode)
    {
        jeyb::ReverseEngine::Params p;
        p.typeIndex     = juce::roundToInt(apvts.getRawParameterValue("revType")->load());
        p.lengthIndex   = juce::roundToInt(apvts.getRawParameterValue("revLength")->load());
        p.sizePercent   = apvts.getRawParameterValue("revSize")->load();
        p.tone          = apvts.getRawParameterValue("revTone")->load();
        p.widthPercent  = apvts.getRawParameterValue("revWidth")->load();
        p.tremActive    = apvts.getRawParameterValue("tremActive")->load() > 0.5f;
        p.tremRateIndex = juce::roundToInt(apvts.getRawParameterValue("tremRate")->load());
        p.tremDepth     = apvts.getRawParameterValue("tremDepth")->load();
        p.lowCut        = apvts.getRawParameterValue("revLowCut")->load() > 0.5f;
        p.outputDb      = apvts.getRawParameterValue("revOutput")->load();

        effectOnly = jeyb::ReverseEngine::renderSwell(sourceCopy, onset, sr, bpm, timeSigIdx, p);
    }
    else
    {
        jeyb::StutterEngine::Params p;
        p.rateIndex      = juce::roundToInt(apvts.getRawParameterValue("stRate")->load());
        p.repeats        = juce::roundToInt(apvts.getRawParameterValue("stRepeats")->load());
        p.buildPercent   = apvts.getRawParameterValue("stBuild")->load();
        p.gatePercent    = apvts.getRawParameterValue("stGate")->load();
        p.fadeInPercent  = apvts.getRawParameterValue("stFadeIn")->load();
        p.filterPercent  = apvts.getRawParameterValue("stFilter")->load();
        p.phone          = apvts.getRawParameterValue("stPhone")->load() > 0.5f;
        p.reverseMode    = juce::roundToInt(apvts.getRawParameterValue("stReverse")->load());
        p.panPercent     = apvts.getRawParameterValue("stPan")->load();
        p.pitchSemitones = apvts.getRawParameterValue("stPitch")->load();
        p.lowCut         = apvts.getRawParameterValue("fxLowCut")->load() > 0.5f;
        p.swellPercent   = apvts.getRawParameterValue("fxSwell")->load();
        p.outputDb       = apvts.getRawParameterValue("fxOutput")->load();

        stepSecForVis = jeyb::StutterEngine::getRateSeconds(p.rateIndex, bpm);
        effectOnly = jeyb::StutterEngine::renderStutter(sourceCopy, chopSample, onset, sr, bpm, p);
    }

    if (jobId != latestJobId.load(std::memory_order_acquire))
        return;

    // Build DRY portion starting from onset for seamless PREVIEW playback & right-hand display
    const int drySamples = std::max(1, sourceCopy.getNumSamples() - onset);
    juce::AudioBuffer<float> drySlice(2, drySamples);
    for (int ch = 0; ch < 2; ++ch)
        drySlice.copyFrom(ch, 0, sourceCopy, ch, onset, drySamples);

    const int effSamples = effectOnly.getNumSamples();
    juce::AudioBuffer<float> previewBuf(2, effSamples + drySamples);
    for (int ch = 0; ch < 2; ++ch)
    {
        previewBuf.copyFrom(ch, 0, effectOnly, ch, 0, effSamples);
        previewBuf.copyFrom(ch, effSamples, drySlice, ch, 0, drySamples);
    }

    // Compute waveform peaks on background thread
    WaveformSnapshot snap;
    snap.effectPeaks = computePeaks(effectOnly, 140);
    snap.dryPeaks    = computePeaks(drySlice, 140);
    snap.effectDurationSec = static_cast<float>(effSamples / sr);
    snap.dryDurationSec    = static_cast<float>(drySamples / sr);
    snap.chopStartNormInDry = juce::jlimit(0.0f, 0.98f,
                                           static_cast<float>(chopSample - onset) / static_cast<float>(drySamples));
    snap.chopWidthNormInDry = juce::jlimit(0.04f, 1.0f - snap.chopStartNormInDry,
                                           static_cast<float>((stepSecForVis * sr) / static_cast<double>(drySamples)));
    snap.manualChop = isManualChopFlag;
    snap.revision = jobId;

    // Update UI/export copy
    {
        const juce::ScopedLock sl(exportMutex);
        latestEffectOnly = effectOnly;
        latestEffectSampleRate = sr;
        latestWaveform = std::move(snap);
    }

    // Publish to triple buffer for audio thread
    auto& slot = renderSlots[static_cast<size_t>(producerSlotIdx)];
    slot.previewBuffer = std::move(previewBuf);
    slot.effectOnlyBuffer = std::move(effectOnly);
    slot.attackSampleInPreview = effSamples;
    slot.sampleRate = sr;

    const int prevReady = readySlotIdx.exchange(producerSlotIdx | 0x10, std::memory_order_acq_rel);
    producerSlotIdx = prevReady & 0x0F;

    if (jobId == latestJobId.load(std::memory_order_acquire))
        renderingInProgress.store(false, std::memory_order_release);
}

juce::String ReverseAndFXProcessor::getNextExportFilenamePreview() const
{
    const bool fxMode = isFxModeActive();
    const int revType = juce::roundToInt(apvts.getRawParameterValue("revType")->load());
    const int revLenIdx = juce::roundToInt(apvts.getRawParameterValue("revLength")->load());
    const int stRepeats = juce::roundToInt(apvts.getRawParameterValue("stRepeats")->load());
    const int stRateIdx = juce::roundToInt(apvts.getRawParameterValue("stRate")->load());

    static const char* revLenNames[] = { "1/4", "1/2", "1 BAR", "2 BARS", "4 BARS" };
    static const char* stRateNames[] = { "1/4", "1/8", "1/16", "1/32", "1/8T" };

    return jeyb::WavExporter::buildFilename(
        fxMode,
        revType,
        revLenNames[juce::jlimit(0, 4, revLenIdx)],
        stRepeats,
        stRateNames[juce::jlimit(0, 4, stRateIdx)],
        getEffectiveBpm(),
        exportCounter.load(std::memory_order_relaxed));
}

juce::File ReverseAndFXProcessor::exportTempWavForDrag()
{
    juce::AudioBuffer<float> bufCopy;
    double sr = 44100.0;
    {
        const juce::ScopedLock sl(exportMutex);
        if (latestEffectOnly.getNumSamples() <= 0)
            return {};
        bufCopy = latestEffectOnly;
        sr = latestEffectSampleRate;
    }

    const int idx = exportCounter.fetch_add(1, std::memory_order_relaxed);
    const bool fxMode = isFxModeActive();
    const int revType = juce::roundToInt(apvts.getRawParameterValue("revType")->load());
    const int revLenIdx = juce::roundToInt(apvts.getRawParameterValue("revLength")->load());
    const int stRepeats = juce::roundToInt(apvts.getRawParameterValue("stRepeats")->load());
    const int stRateIdx = juce::roundToInt(apvts.getRawParameterValue("stRate")->load());

    static const char* revLenNames[] = { "1/4", "1/2", "1 BAR", "2 BARS", "4 BARS" };
    static const char* stRateNames[] = { "1/4", "1/8", "1/16", "1/32", "1/8T" };

    const auto filename = jeyb::WavExporter::buildFilename(
        fxMode, revType, revLenNames[juce::jlimit(0, 4, revLenIdx)],
        stRepeats, stRateNames[juce::jlimit(0, 4, stRateIdx)],
        getEffectiveBpm(), idx);

    const auto tempDir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("JeyB_ReverseAndFX");
    tempDir.createDirectory();
    const auto outFile = tempDir.getChildFile(filename);

    if (jeyb::WavExporter::write24BitWav(outFile, bufCopy, sr))
        return outFile;

    return {};
}

bool ReverseAndFXProcessor::exportWavToFile(const juce::File& targetFile)
{
    juce::AudioBuffer<float> bufCopy;
    double sr = 44100.0;
    {
        const juce::ScopedLock sl(exportMutex);
        if (latestEffectOnly.getNumSamples() <= 0)
            return false;
        bufCopy = latestEffectOnly;
        sr = latestEffectSampleRate;
    }

    if (jeyb::WavExporter::write24BitWav(targetFile, bufCopy, sr))
    {
        exportCounter.fetch_add(1, std::memory_order_relaxed);
        return true;
    }
    return false;
}

void ReverseAndFXProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto stateTree = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(stateTree.createXml());
    if (xml == nullptr)
        return;

    // Remove any capture data left over from a previous load so a cleared capture stays cleared
    for (auto* staleAttr : { "capturedAudioFlac", "detectedOnsetSample", "manualChopSample" })
        xml->removeAttribute(staleAttr);

    xml->setAttribute("useHostBpm", useHostBpm.load(std::memory_order_relaxed));
    xml->setAttribute("manualBpm", manualBpm.load(std::memory_order_relaxed));
    xml->setAttribute("useHostTimeSig", useHostTimeSig.load(std::memory_order_relaxed));
    xml->setAttribute("manualTimeSigIndex", manualTimeSigIndex.load(std::memory_order_relaxed));
    xml->setAttribute("manualChopActive", manualChopActive.load(std::memory_order_relaxed));

    {
        const juce::ScopedLock sl(captureMutex);
        if (hasCapturedAudio.load(std::memory_order_acquire) && capturedStereo.getNumSamples() > 0)
        {
            xml->setAttribute("detectedOnsetSample", detectedOnsetSample);
            xml->setAttribute("manualChopSample", manualChopSample);

            juce::MemoryBlock flacData;
            {
                auto* out = new juce::MemoryOutputStream(flacData, false);
                juce::FlacAudioFormat flac;
                std::unique_ptr<juce::AudioFormatWriter> writer(
                    flac.createWriterFor(out,
                                         currentSampleRate > 0.0 ? currentSampleRate : 44100.0,
                                         static_cast<unsigned int>(capturedStereo.getNumChannels()),
                                         24,
                                         {},
                                         5));
                if (writer != nullptr)
                    writer->writeFromAudioSampleBuffer(capturedStereo, 0, capturedStereo.getNumSamples());
                else
                    delete out;
            }

            if (flacData.getSize() > 0)
                xml->setAttribute("capturedAudioFlac", flacData.toBase64Encoding());
        }
    }

    copyXmlToBinary(*xml, destData);
}

void ReverseAndFXProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml == nullptr)
        return;

    if (xml->hasTagName(apvts.state.getType()))
    {
        // Give the parameter tree only the parameters (not the big captured-audio blob)
        juce::XmlElement paramsOnly(*xml);
        for (auto* extraAttr : { "capturedAudioFlac", "detectedOnsetSample", "manualChopSample",
                                 "useHostBpm", "manualBpm", "useHostTimeSig", "manualTimeSigIndex",
                                 "manualChopActive" })
            paramsOnly.removeAttribute(extraAttr);

        apvts.replaceState(juce::ValueTree::fromXml(paramsOnly));
    }

    useHostBpm.store(xml->getBoolAttribute("useHostBpm", true), std::memory_order_relaxed);
    manualBpm.store(juce::jlimit(40.0, 240.0, xml->getDoubleAttribute("manualBpm", 97.0)), std::memory_order_relaxed);
    useHostTimeSig.store(xml->getBoolAttribute("useHostTimeSig", true), std::memory_order_relaxed);
    manualTimeSigIndex.store(juce::jlimit(0, 2, xml->getIntAttribute("manualTimeSigIndex", 0)), std::memory_order_relaxed);
    manualChopActive.store(xml->getBoolAttribute("manualChopActive", false), std::memory_order_relaxed);

    const auto flacBase64 = xml->getStringAttribute("capturedAudioFlac");
    if (flacBase64.isNotEmpty())
    {
        juce::MemoryBlock flacData;
        if (flacData.fromBase64Encoding(flacBase64) && flacData.getSize() > 0)
        {
            juce::FlacAudioFormat flac;
            std::unique_ptr<juce::AudioFormatReader> reader(
                flac.createReaderFor(new juce::MemoryInputStream(flacData.getData(), flacData.getSize(), false), true));

            if (reader != nullptr && reader->lengthInSamples > 0)
            {
                const int nSamples = static_cast<int>(reader->lengthInSamples);
                juce::AudioBuffer<float> loaded(2, nSamples);
                loaded.clear();
                const bool mono = (reader->numChannels == 1);
                reader->read(&loaded, 0, nSamples, 0, true, !mono);
                if (mono)
                    loaded.copyFrom(1, 0, loaded, 0, 0, nSamples);

                const double sr = currentSampleRate > 0.0 ? currentSampleRate : (reader->sampleRate > 0.0 ? reader->sampleRate : 44100.0);
                {
                    const juce::ScopedLock sl(captureMutex);
                    capturedStereo = std::move(loaded);
                    detectedOnsetSample = juce::jlimit(0, std::max(0, nSamples - 1), xml->getIntAttribute("detectedOnsetSample", 0));
                    manualChopSample    = juce::jlimit(0, std::max(0, nSamples - 1), xml->getIntAttribute("manualChopSample", detectedOnsetSample));
                    capturedDurationSec.store(static_cast<double>(nSamples) / sr, std::memory_order_relaxed);
                }

                hasCapturedAudio.store(true, std::memory_order_release);
                triggerRenderNow();
                return;
            }
        }
    }

    clearCapture();
}

bool ReverseAndFXProcessor::hasEditor() const { return true; }

juce::AudioProcessorEditor* ReverseAndFXProcessor::createEditor()
{
    return new ReverseAndFXEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new ReverseAndFXProcessor();
}