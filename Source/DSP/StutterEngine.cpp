#include "StutterEngine.h"
#include "ReverseEngine.h"
#include <cmath>
#include <algorithm>
#include <vector>

namespace jeyb
{
double StutterEngine::getRateSeconds(int rateIndex, double bpm)
{
    const double safeBpm = juce::jlimit(40.0, 240.0, bpm);
    const double quarterSec = 60.0 / safeBpm;

    switch (rateIndex)
    {
        case 0: return quarterSec;         // 1/4
        case 1: return quarterSec * 0.5;   // 1/8
        case 2: return quarterSec * 0.25;  // 1/16
        case 3: return quarterSec * 0.125; // 1/32
        case 4: return quarterSec / 3.0;   // 1/8T
        default: return quarterSec * 0.5;
    }
}

juce::AudioBuffer<float> StutterEngine::renderStutter(const juce::AudioBuffer<float>& capturedStereo,
                                                      int chopStartSample,
                                                      int onsetSample,
                                                      double sampleRate,
                                                      double bpm,
                                                      const Params& params)
{
    const double sr = sampleRate > 0.0 ? sampleRate : 44100.0;
    const double stepSec = getRateSeconds(params.rateIndex, bpm);
    const int stepSamples = std::max(64, static_cast<int>(std::round(stepSec * sr)));
    const int repeats = juce::jlimit(1, 16, params.repeats);
    const int totalSamples = stepSamples * repeats;

    juce::AudioBuffer<float> out(2, totalSamples);
    out.clear();

    const int capLen = capturedStereo.getNumSamples();
    if (capLen <= 0)
        return out;

    const int safeChopStart = juce::jlimit(0, capLen - 1, chopStartSample);

    // 1. Extract & pitch-shift slice via LagrangeInterpolator, keeping exact stepSamples length
    const double pitchRatio = std::pow(2.0, static_cast<double>(juce::jlimit(-12.0f, 12.0f, params.pitchSemitones)) / 12.0);
    const int neededSrcSamples = static_cast<int>(std::ceil(static_cast<double>(stepSamples) * pitchRatio)) + 16;

    juce::AudioBuffer<float> rawSlice(2, neededSrcSamples);
    rawSlice.clear();

    const int availFromChop = capLen - safeChopStart;
    for (int ch = 0; ch < 2; ++ch)
    {
        const int srcCh = std::min(ch, capturedStereo.getNumChannels() - 1);
        const float* srcPtr = capturedStereo.getReadPointer(srcCh);
        float* dstPtr = rawSlice.getWritePointer(ch);

        for (int i = 0; i < neededSrcSamples; ++i)
        {
            if (i < availFromChop)
                dstPtr[i] = srcPtr[safeChopStart + i];
            else
                dstPtr[i] = 0.0f;
        }
    }

    juce::AudioBuffer<float> chopStep(2, stepSamples);
    if (std::abs(params.pitchSemitones) < 0.01f)
    {
        for (int ch = 0; ch < 2; ++ch)
            chopStep.copyFrom(ch, 0, rawSlice, ch, 0, stepSamples);
    }
    else
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            juce::LagrangeInterpolator interp;
            interp.reset();
            interp.process(pitchRatio,
                           rawSlice.getReadPointer(ch),
                           chopStep.getWritePointer(ch),
                           stepSamples);
        }
    }

    // Precompute reversed version of chopStep
    juce::AudioBuffer<float> chopStepRev(2, stepSamples);
    for (int ch = 0; ch < 2; ++ch)
    {
        const float* src = chopStep.getReadPointer(ch);
        float* dst = chopStepRev.getWritePointer(ch);
        for (int i = 0; i < stepSamples; ++i)
            dst[i] = src[(stepSamples - 1) - i];
    }

    // 2. Place REPEATS copies with REVERSE, GATE, BUILD, and PAN
    const float gateNorm  = juce::jlimit(10.0f, 100.0f, params.gatePercent) / 100.0f;
    const float buildNorm = juce::jlimit(0.0f, 100.0f, params.buildPercent) / 100.0f;
    const float panNorm   = juce::jlimit(0.0f, 100.0f, params.panPercent) / 100.0f;

    const int gateActiveSamples = std::max(8, static_cast<int>(std::round(static_cast<double>(stepSamples) * gateNorm)));
    const int microFadeSamples  = std::min(gateActiveSamples / 3, std::max(4, static_cast<int>(sr * 0.003))); // 3 ms

    for (int r = 0; r < repeats; ++r)
    {
        const int dstOffset = r * stepSamples;

        bool reverseThis = false;
        if (params.reverseMode == 1) // ALL
            reverseThis = true;
        else if (params.reverseMode == 2) // ALTERNATE (last copy ends forward into attack)
            reverseThis = (((repeats - 1 - r) % 2) == 1);

        const auto& srcStep = reverseThis ? chopStepRev : chopStep;

        // BUILD: ramp volume across copies (100% -> first copy near silence)
        float buildGain = 1.0f;
        if (repeats > 1 && buildNorm > 0.001f)
        {
            const float progress = static_cast<float>(r) / static_cast<float>(repeats - 1);
            const float minGain = 1.0f - buildNorm * 0.96f; // 100% -> 0.04 on first step
            buildGain = minGain + (1.0f - minGain) * progress;
        }

        // PAN: alternating L / R (balance law: centre = unity gain, never boosts above 1.0)
        // The last copy (the one that hits the attack) is always at the alternation's end point.
        const float panSign = (((repeats - 1 - r) % 2) == 0) ? 1.0f : -1.0f;
        const float panPos = panSign * panNorm; // -1..+1
        const float panGainL = juce::jmin(1.0f, 1.0f - panPos);
        const float panGainR = juce::jmin(1.0f, 1.0f + panPos);

        const float* srcL = srcStep.getReadPointer(0);
        const float* srcR = srcStep.getReadPointer(1);
        float* dstL = out.getWritePointer(0, dstOffset);
        float* dstR = out.getWritePointer(1, dstOffset);

        for (int i = 0; i < gateActiveSamples; ++i)
        {
            float gateEnv = 1.0f;
            if (i < microFadeSamples)
                gateEnv = static_cast<float>(i) / static_cast<float>(microFadeSamples);
            else if (i >= gateActiveSamples - microFadeSamples)
                gateEnv = static_cast<float>(gateActiveSamples - 1 - i) / static_cast<float>(microFadeSamples);

            const float g = gateEnv * buildGain;
            dstL[i] = srcL[i] * g * panGainL;
            dstR[i] = srcR[i] * g * panGainR;
        }
    }

    // 3. FILTER sweep (StateVariableTPTFilter lowpass, closed on first copy -> open on last)
    const float filterNorm = juce::jlimit(0.0f, 100.0f, params.filterPercent) / 100.0f;
    if (filterNorm > 0.005f)
    {
        const float startCutoff = 20000.0f * std::pow(220.0f / 20000.0f, filterNorm);
        const float endCutoff   = 20000.0f;

        juce::dsp::ProcessSpec spec { sr, 1, 2 };
        juce::dsp::StateVariableTPTFilter<float> lpf;
        lpf.prepare(spec);
        lpf.setType(juce::dsp::StateVariableTPTFilterType::lowpass);
        lpf.setResonance(0.95f);

        float* chL = out.getWritePointer(0);
        float* chR = out.getWritePointer(1);

        for (int i = 0; i < totalSamples; ++i)
        {
            const float t = static_cast<float>(i) / static_cast<float>(std::max(1, totalSamples - 1));
            const float cutoff = startCutoff * std::pow(endCutoff / startCutoff, t);
            lpf.setCutoffFrequency(juce::jlimit(40.0f, static_cast<float>(sr * 0.45), cutoff));

            chL[i] = lpf.processSample(0, chL[i]);
            chR[i] = lpf.processSample(1, chR[i]);
        }
    }

    // 4. PHONE (bandpass 300-3400 Hz + WaveShaper gentle saturation)
    if (params.phone)
    {
        juce::dsp::ProcessSpec spec { sr, static_cast<juce::uint32>(totalSamples), 2 };
        juce::dsp::StateVariableTPTFilter<float> hp, lp;
        hp.prepare(spec);
        lp.prepare(spec);
        hp.setType(juce::dsp::StateVariableTPTFilterType::highpass);
        lp.setType(juce::dsp::StateVariableTPTFilterType::lowpass);
        hp.setCutoffFrequency(300.0f);
        lp.setCutoffFrequency(3400.0f);
        hp.setResonance(0.70710678f);
        lp.setResonance(0.85f);

        juce::dsp::WaveShaper<float> shaper;
        shaper.functionToUse = [] (float x)
        {
            return std::tanh(x * 2.2f) / std::tanh(2.2f);
        };
        shaper.prepare(spec);

        auto rmsOf = [&out, totalSamples]
        {
            double sum = 0.0;
            for (int ch = 0; ch < out.getNumChannels(); ++ch)
            {
                const float* d = out.getReadPointer(ch);
                for (int i = 0; i < totalSamples; ++i)
                    sum += static_cast<double>(d[i]) * static_cast<double>(d[i]);
            }
            return std::sqrt(sum / static_cast<double>(std::max(1, totalSamples * out.getNumChannels())));
        };

        const double rmsBefore = rmsOf();

        juce::dsp::AudioBlock<float> block(out);
        juce::dsp::ProcessContextReplacing<float> ctx(block);
        hp.process(ctx);
        lp.process(ctx);
        shaper.process(ctx);

        // Loudness compensation: PHONE changes the colour, not the volume (max +12 dB / -12 dB)
        const double rmsAfter = rmsOf();
        if (rmsBefore > 1.0e-6 && rmsAfter > 1.0e-6)
            out.applyGain(static_cast<float>(juce::jlimit(0.25, 4.0, rmsBefore / rmsAfter)));
    }

    // 5. FADE IN (global fade-in across the stutter sequence)
    const float fadeNorm = juce::jlimit(0.0f, 100.0f, params.fadeInPercent) / 100.0f;
    if (fadeNorm > 0.005f)
    {
        const int fadeSamples = std::max(1, static_cast<int>(std::round(static_cast<double>(totalSamples) * fadeNorm)));
        float* chL = out.getWritePointer(0);
        float* chR = out.getWritePointer(1);
        for (int i = 0; i < fadeSamples; ++i)
        {
            const float t = static_cast<float>(i) / static_cast<float>(fadeSamples);
            const float env = t * t;
            chL[i] *= env;
            chR[i] *= env;
        }
    }

    // 6. SWELL (mix underlying reverse reverb of exact totalSamples duration)
    const float swellNorm = juce::jlimit(0.0f, 100.0f, params.swellPercent) / 100.0f;
    if (swellNorm > 0.005f)
    {
        auto swellBuf = ReverseEngine::renderUnderlyingSwell(capturedStereo, onsetSample, sr, totalSamples);
        for (int ch = 0; ch < 2; ++ch)
            out.addFrom(ch, 0, swellBuf, ch, 0, totalSamples, swellNorm * 0.85f);
    }

    // 7. LOW CUT (150 Hz, 12 dB/oct high-pass)
    if (params.lowCut)
    {
        juce::dsp::ProcessSpec spec { sr, static_cast<juce::uint32>(totalSamples), 2 };
        juce::dsp::StateVariableTPTFilter<float> hp;
        hp.prepare(spec);
        hp.setType(juce::dsp::StateVariableTPTFilterType::highpass);
        hp.setCutoffFrequency(150.0f);
        hp.setResonance(0.70710678f);

        juce::dsp::AudioBlock<float> block(out);
        juce::dsp::ProcessContextReplacing<float> ctx(block);
        hp.process(ctx);
    }

    // 8. OUTPUT gain
    const float outGain = juce::Decibels::decibelsToGain(juce::jlimit(-24.0f, 6.0f, params.outputDb));
    out.applyGain(outGain);

    return out;
}
} // namespace jeyb