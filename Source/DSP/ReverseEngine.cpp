#include "ReverseEngine.h"
#include <cmath>
#include <algorithm>

namespace jeyb
{
double ReverseEngine::getLengthSeconds(int lengthIndex, double bpm, int timeSigIndex)
{
    const double safeBpm = juce::jlimit(40.0, 240.0, bpm);
    const double quarterSec = 60.0 / safeBpm;

    // 0 = 4/4 (4 quarters), 1 = 3/4 (3 quarters), 2 = 6/8 (3 quarters)
    const double beatsPerBar = (timeSigIndex == 0) ? 4.0 : 3.0;
    const double barSec = quarterSec * beatsPerBar;

    switch (lengthIndex)
    {
        case 0: return quarterSec * 1.0; // 1/4
        case 1: return quarterSec * 2.0; // 1/2
        case 2: return barSec;           // 1 BAR
        case 3: return barSec * 2.0;     // 2 BARS
        case 4: return barSec * 4.0;     // 4 BARS
        default: return barSec;
    }
}

double ReverseEngine::getTremoloRateSeconds(int rateIndex, double bpm)
{
    const double safeBpm = juce::jlimit(40.0, 240.0, bpm);
    const double quarterSec = 60.0 / safeBpm;

    switch (rateIndex)
    {
        case 0: return quarterSec;          // 1/4
        case 1: return quarterSec * 0.5;    // 1/8
        case 2: return quarterSec * 0.25;   // 1/16
        case 3: return quarterSec * 0.125;  // 1/32
        default: return quarterSec * 0.25;
    }
}

static juce::AudioBuffer<float> convolveAndReverse(const juce::AudioBuffer<float>& capturedStereo,
                                                   int onsetSample,
                                                   double sampleRate,
                                                   float sizePercent,
                                                   ImpulseGenerator::Type irType,
                                                   int targetSamples)
{
    // Classic reverse-reverb technique (JeyB):
    //   1. reverse the dry audio (from the attack onwards)
    //   2. run it through a 100% wet reverb
    //   3. reverse the result back
    // The reverb tail then becomes a swell that builds up INTO the attack, and the last sample
    // of the swell lands exactly on the attack sample of the dry audio.
    juce::AudioBuffer<float> out(2, targetSamples);
    out.clear();

    if (capturedStereo.getNumSamples() <= 0 || capturedStereo.getNumChannels() <= 0 || targetSamples <= 0)
        return out;

    const double sr = sampleRate > 0.0 ? sampleRate : 44100.0;
    const int srcTotal = capturedStereo.getNumSamples();
    const int clampedOnset = juce::jlimit(0, std::max(0, srcTotal - 1), onsetSample);
    const int useStart = (srcTotal - clampedOnset >= static_cast<int>(sr * 0.05)) ? clampedOnset : 0;
    const int dryLen = srcTotal - useStart;

    auto ir = ImpulseGenerator::generate(sr, sizePercent, irType);
    const int irLen = ir.getNumSamples();
    const int convLen = dryLen + irLen;

    // 1. Reversed dry (from the attack) followed by silence for the reverb tail
    juce::AudioBuffer<float> wetBuf(2, convLen);
    wetBuf.clear();
    for (int ch = 0; ch < 2; ++ch)
    {
        const int srcCh = std::min(ch, capturedStereo.getNumChannels() - 1);
        const float* src = capturedStereo.getReadPointer(srcCh, useStart);
        float* dst = wetBuf.getWritePointer(ch);
        for (int i = 0; i < dryLen; ++i)
            dst[i] = src[(dryLen - 1) - i];
    }

    // 2. Non-realtime convolution (zero latency). Loading the IR BEFORE prepare() makes it
    //    active synchronously (see juce::dsp::Convolution::prepare documentation).
    constexpr int blockSize = 1024;
    juce::dsp::Convolution convolution;
    convolution.loadImpulseResponse(std::move(ir),
                                    sr,
                                    juce::dsp::Convolution::Stereo::yes,
                                    juce::dsp::Convolution::Trim::no,
                                    juce::dsp::Convolution::Normalise::no);

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sr;
    spec.maximumBlockSize = blockSize;
    spec.numChannels = 2;
    convolution.prepare(spec);

    juce::dsp::AudioBlock<float> fullBlock(wetBuf);
    for (int pos = 0; pos < convLen; pos += blockSize)
    {
        const int len = std::min(blockSize, convLen - pos);
        auto sub = fullBlock.getSubBlock(static_cast<size_t>(pos), static_cast<size_t>(len));
        juce::dsp::ProcessContextReplacing<float> ctx(sub);
        convolution.process(ctx);
    }

    // 3. Reverse back. Now indices [0, irLen) hold the swell and index irLen lines up with the attack.
    for (int ch = 0; ch < 2; ++ch)
    {
        float* data = wetBuf.getWritePointer(ch);
        std::reverse(data, data + convLen);
    }

    // Keep only the swell (it ends exactly at the attack), right-aligned in the output.
    const int copyLen = std::min(targetSamples, irLen);
    const int srcStart = irLen - copyLen;
    const int dstStart = targetSamples - copyLen;

    for (int ch = 0; ch < 2; ++ch)
        out.copyFrom(ch, dstStart, wetBuf, ch, srcStart, copyLen);

    return out;
}

juce::AudioBuffer<float> ReverseEngine::renderSwell(const juce::AudioBuffer<float>& capturedStereo,
                                                    int onsetSample,
                                                    double sampleRate,
                                                    double bpm,
                                                    int timeSigIndex,
                                                    const Params& params)
{
    const double sr = sampleRate > 0.0 ? sampleRate : 44100.0;
    const double lengthSec = getLengthSeconds(params.lengthIndex, bpm, timeSigIndex);
    const int targetSamples = std::max(64, static_cast<int>(std::round(lengthSec * sr)));

    const auto irType = (params.typeIndex == 0) ? ImpulseGenerator::Type::Vocal
                                                : ImpulseGenerator::Type::Instrument;

    auto buffer = convolveAndReverse(capturedStereo, onsetSample, sr,
                                     params.sizePercent, irType, targetSamples);

    // 1. TONE (tilt shelving filters)
    if (std::abs(params.tone) > 0.1f)
    {
        const float normTone = juce::jlimit(-100.0f, 100.0f, params.tone) / 100.0f;
        const float lowGainDb  = -normTone * 9.0f;
        const float highGainDb =  normTone * 9.0f;

        juce::dsp::ProcessSpec spec { sr, static_cast<juce::uint32>(targetSamples), 2 };
        juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>,
                                       juce::dsp::IIR::Coefficients<float>> lowShelf, highShelf;
        lowShelf.prepare(spec);
        highShelf.prepare(spec);
        *lowShelf.state  = *juce::dsp::IIR::Coefficients<float>::makeLowShelf(
            sr, 650.0f, 0.707f, juce::Decibels::decibelsToGain(lowGainDb));
        *highShelf.state = *juce::dsp::IIR::Coefficients<float>::makeHighShelf(
            sr, 650.0f, 0.707f, juce::Decibels::decibelsToGain(highGainDb));

        juce::dsp::AudioBlock<float> block(buffer);
        juce::dsp::ProcessContextReplacing<float> ctx(block);
        lowShelf.process(ctx);
        highShelf.process(ctx);
    }

    // 2. WIDTH (Mid/Side)
    {
        const float width = juce::jlimit(0.0f, 200.0f, params.widthPercent) / 100.0f;
        float* L = buffer.getWritePointer(0);
        float* R = buffer.getWritePointer(1);
        for (int i = 0; i < targetSamples; ++i)
        {
            const float mid  = 0.5f * (L[i] + R[i]);
            const float side = 0.5f * (L[i] - R[i]) * width;
            L[i] = mid + side;
            R[i] = mid - side;
        }
    }

    // 3. TREMOLO (LFO synced to tremRate, phase-aligned to peak at attack)
    if (params.tremActive && params.tremDepth > 0.01f)
    {
        const double periodSec = getTremoloRateSeconds(params.tremRateIndex, bpm);
        const double periodSamples = std::max(1.0, periodSec * sr);
        const float depth = juce::jlimit(0.0f, 100.0f, params.tremDepth) / 100.0f;

        float* L = buffer.getWritePointer(0);
        float* R = buffer.getWritePointer(1);
        for (int i = 0; i < targetSamples; ++i)
        {
            const double samplesToAttack = static_cast<double>((targetSamples - 1) - i);
            const double phase = (samplesToAttack / periodSamples) * juce::MathConstants<double>::twoPi;
            const float lfo = 1.0f - depth * 0.5f * (1.0f - static_cast<float>(std::cos(phase)));
            L[i] *= lfo;
            R[i] *= lfo;
        }
    }

    // 4. LOW CUT (150 Hz, 12 dB/oct high-pass)
    if (params.lowCut)
    {
        juce::dsp::ProcessSpec spec { sr, static_cast<juce::uint32>(targetSamples), 2 };
        juce::dsp::StateVariableTPTFilter<float> hp;
        hp.prepare(spec);
        hp.setType(juce::dsp::StateVariableTPTFilterType::highpass);
        hp.setCutoffFrequency(150.0f);
        hp.setResonance(0.70710678f);

        juce::dsp::AudioBlock<float> block(buffer);
        juce::dsp::ProcessContextReplacing<float> ctx(block);
        hp.process(ctx);
    }

    // 5. Exponential fade-in + micro de-click at the exact end + normalization/OUTPUT gain
    const float outGain = juce::Decibels::decibelsToGain(juce::jlimit(-24.0f, 6.0f, params.outputDb));

    // Peak normalize before applying user output gain so swell is always usable and musical
    const float peak = buffer.getMagnitude(0, targetSamples);
    const float normScale = (peak > 1.0e-5f) ? (0.85f / peak) : 1.0f;
    const float totalGain = normScale * outGain;

    const int tailMicroFade = std::min(targetSamples / 8, std::max(8, static_cast<int>(sr * 0.002)));
    const double expK = 3.5;
    const double expDenom = std::exp(expK) - 1.0;

    float* L = buffer.getWritePointer(0);
    float* R = buffer.getWritePointer(1);

    for (int i = 0; i < targetSamples; ++i)
    {
        const double normT = static_cast<double>(i) / static_cast<double>(std::max(1, targetSamples - 1));
        float env = static_cast<float>((std::exp(expK * normT) - 1.0) / expDenom);

        if (i >= targetSamples - tailMicroFade)
        {
            const int rem = (targetSamples - 1) - i;
            env *= static_cast<float>(rem) / static_cast<float>(tailMicroFade);
        }

        const float g = env * totalGain;
        L[i] *= g;
        R[i] *= g;
    }

    return buffer;
}

juce::AudioBuffer<float> ReverseEngine::renderUnderlyingSwell(const juce::AudioBuffer<float>& capturedStereo,
                                                              int onsetSample,
                                                              double sampleRate,
                                                              int exactNumSamples)
{
    const double sr = sampleRate > 0.0 ? sampleRate : 44100.0;
    const int targetSamples = std::max(64, exactNumSamples);

    auto buffer = convolveAndReverse(capturedStereo, onsetSample, sr,
                                     65.0f, ImpulseGenerator::Type::Vocal, targetSamples);

    const float peak = buffer.getMagnitude(0, targetSamples);
    const float normScale = (peak > 1.0e-5f) ? (0.70f / peak) : 1.0f;

    const double expK = 3.2;
    const double expDenom = std::exp(expK) - 1.0;
    const int tailMicroFade = std::min(targetSamples / 8, std::max(8, static_cast<int>(sr * 0.002)));

    float* L = buffer.getWritePointer(0);
    float* R = buffer.getWritePointer(1);

    for (int i = 0; i < targetSamples; ++i)
    {
        const double normT = static_cast<double>(i) / static_cast<double>(std::max(1, targetSamples - 1));
        float env = static_cast<float>((std::exp(expK * normT) - 1.0) / expDenom);
        if (i >= targetSamples - tailMicroFade)
        {
            const int rem = (targetSamples - 1) - i;
            env *= static_cast<float>(rem) / static_cast<float>(tailMicroFade);
        }
        const float g = env * normScale;
        L[i] *= g;
        R[i] *= g;
    }

    return buffer;
}
} // namespace jeyb