#pragma once

#include <JuceHeader.h>
#include <cmath>
#include <algorithm>

namespace jeyb
{
class ImpulseGenerator
{
public:
    enum class Type
    {
        Vocal = 0,
        Instrument = 1
    };

    static juce::AudioBuffer<float> generate(double sampleRate, float sizePercent, Type type)
    {
        const double sr = sampleRate > 0.0 ? sampleRate : 44100.0;
        const float normSize = juce::jlimit(0.0f, 100.0f, sizePercent) / 100.0f;

        // Decay from 0.8 s to 8.0 s according to SIZE
        const double decaySec = 0.8 + static_cast<double>(normSize) * 7.2;
        const double predelaySec = (type == Type::Vocal) ? 0.020 : 0.0;

        const int predelaySamples = static_cast<int>(std::round(predelaySec * sr));
        const int tailSamples = std::max(256, static_cast<int>(std::round(decaySec * sr)));
        const int totalSamples = predelaySamples + tailSamples;

        juce::AudioBuffer<float> ir(2, totalSamples);
        ir.clear();

        juce::Random rngL(0x52764678);
        juce::Random rngR(0x4A657942);

        // Exponential decay: -60 dB at decaySec => exp(-6.907755 * t / decaySec)
        const double decayRate = 6.90775527898 / decaySec;

        // Initial fade-in of 5 ms after predelay for smooth onset
        const int attackSamples = std::max(1, static_cast<int>(sr * 0.005));

        for (int i = 0; i < tailSamples; ++i)
        {
            const double t = static_cast<double>(i) / sr;
            const float env = static_cast<float>(std::exp(-decayRate * t));
            const float attack = (i < attackSamples)
                                     ? (static_cast<float>(i) / static_cast<float>(attackSamples))
                                     : 1.0f;

            const float nL = (rngL.nextFloat() * 2.0f - 1.0f) * env * attack;
            const float nR = (rngR.nextFloat() * 2.0f - 1.0f) * env * attack;

            ir.setSample(0, predelaySamples + i, nL);
            ir.setSample(1, predelaySamples + i, nR);
        }

        // Spectral shaping:
        // VOCAL -> brighter; INSTRUMENT -> warmer low-end
        juce::dsp::ProcessSpec spec;
        spec.sampleRate = sr;
        spec.maximumBlockSize = static_cast<juce::uint32>(totalSamples);
        spec.numChannels = 2;

        juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>,
                                       juce::dsp::IIR::Coefficients<float>> toneFilter;
        toneFilter.prepare(spec);

        if (type == Type::Vocal)
        {
            *toneFilter.state = *juce::dsp::IIR::Coefficients<float>::makeHighShelf(
                sr, 3200.0f, 0.707f, juce::Decibels::decibelsToGain(4.5f));
        }
        else
        {
            *toneFilter.state = *juce::dsp::IIR::Coefficients<float>::makeLowShelf(
                sr, 280.0f, 0.707f, juce::Decibels::decibelsToGain(4.0f));
        }

        juce::dsp::AudioBlock<float> block(ir);
        juce::dsp::ProcessContextReplacing<float> ctx(block);
        toneFilter.process(ctx);

        // Gentle high-pass damping at 55 Hz to prevent DC / sub rumble buildup
        juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>,
                                       juce::dsp::IIR::Coefficients<float>> dcFilter;
        dcFilter.prepare(spec);
        *dcFilter.state = *juce::dsp::IIR::Coefficients<float>::makeHighPass(sr, 55.0f);
        dcFilter.process(ctx);

        // Energy normalization so output volume stays consistent across SIZE values
        double sumSq = 0.0;
        for (int ch = 0; ch < 2; ++ch)
        {
            const float* p = ir.getReadPointer(ch);
            for (int i = 0; i < totalSamples; ++i)
                sumSq += static_cast<double>(p[i]) * static_cast<double>(p[i]);
        }

        const float rmsEnergy = static_cast<float>(std::sqrt(sumSq * 0.5));
        if (rmsEnergy > 1.0e-6f)
            ir.applyGain(0.55f / rmsEnergy);

        return ir;
    }
};
} // namespace jeyb
