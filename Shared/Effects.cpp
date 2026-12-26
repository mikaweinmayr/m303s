#include "Effects.h"

namespace
{
    constexpr float twoPi = juce::MathConstants<float>::twoPi;

    inline float onePoleCoeff (float cutoffHz, double sampleRate)
    {
        return 1.0f - std::exp (-twoPi * cutoffHz / (float) sampleRate);
    }
}

//==============================================================================
void Tape::prepare (double sr)
{
    sampleRate = sr;
    lineL.prepare ((int) (0.05 * sr));
    lineR.prepare ((int) (0.05 * sr));
    reset();
}

void Tape::reset()
{
    lineL.clear(); lineR.clear();
    wowPhase = flutterPhase = 0.0f;
    lpL = lpR = 0.0f;
}

void Tape::process (juce::AudioBuffer<float>& buffer, float wobble, float warmth)
{
    auto* l = buffer.getWritePointer (0);
    auto* r = buffer.getWritePointer (1);
    const auto sr = (float) sampleRate;
    const auto wowInc = 0.55f / sr, flutterInc = 6.3f / sr;
    const auto drive = 1.0f + 3.0f * warmth;
    const auto norm = 1.0f / std::sqrt (drive);
    const auto lpCoeff = onePoleCoeff (18000.0f * std::exp2 (-2.0f * warmth), sampleRate);

    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        lineL.push (l[i]);
        lineR.push (r[i]);

        const auto mod = wobble * (0.0045f * std::sin (twoPi * wowPhase) + 0.0004f * std::sin (twoPi * flutterPhase));
        const auto delay = (0.012f + mod) * sr;
        wowPhase += wowInc;         wowPhase -= std::floor (wowPhase);
        flutterPhase += flutterInc; flutterPhase -= std::floor (flutterPhase);

        auto xl = std::tanh (lineL.read (delay) * drive) * norm;
        auto xr = std::tanh (lineR.read (delay * 1.01f) * drive) * norm;
        lpL += lpCoeff * (xl - lpL);
        lpR += lpCoeff * (xr - lpR);
        l[i] = lpL;
        r[i] = lpR;
    }
}

//==============================================================================
void PingPongDelay::prepare (double sr)
{
    sampleRate = sr;
    lineL.prepare ((int) (6.0 * sr));
    lineR.prepare ((int) (6.0 * sr));
    reset();
}

void PingPongDelay::reset()
{
    lineL.clear(); lineR.clear();
    smoothedDelay = -1.0f;
    lpL = lpR = hpL = hpR = 0.0f;
}

void PingPongDelay::process (juce::AudioBuffer<float>& buffer, float delaySeconds, float feedback, float mix)
{
    auto* l = buffer.getWritePointer (0);
    auto* r = buffer.getWritePointer (1);
    const auto target = juce::jlimit (1.0f, (float) (5.9 * sampleRate), delaySeconds * (float) sampleRate);
    if (smoothedDelay < 0.0f)
        smoothedDelay = target;

    const auto lpCoeff = onePoleCoeff (3500.0f, sampleRate);
    const auto hpCoeff = onePoleCoeff (150.0f, sampleRate);

    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        // glide to new delay times like a tape echo instead of jumping
        smoothedDelay += 0.0002f * (target - smoothedDelay);

        const auto wetL = lineL.read (smoothedDelay);
        const auto wetR = lineR.read (smoothedDelay);

        // filter the feedback: lowpass, then remove lows
        lpL += lpCoeff * (wetL - lpL);  hpL += hpCoeff * (lpL - hpL);
        lpR += lpCoeff * (wetR - lpR);  hpR += hpCoeff * (lpR - hpR);
        const auto fbL = (lpL - hpL) * feedback;
        const auto fbR = (lpR - hpR) * feedback;

        const auto in = 0.5f * (l[i] + r[i]);
        lineL.push (in + fbR); // ping...
        lineR.push (fbL);      // ...pong

        l[i] += wetL * mix;
        r[i] += wetR * mix;
    }
}

//==============================================================================
void OctaveShifter::prepare (int windowSamples)
{
    window = (float) windowSamples;
    line.prepare (windowSamples + 4);
    reset();
}

void OctaveShifter::reset()
{
    line.clear();
    phase = 0.0f;
}

float OctaveShifter::process (float x)
{
    line.push (x);

    // each head's delay shrinks by one sample per sample -> read speed x2
    phase += 1.0f / window;
    phase -= std::floor (phase);
    const auto phase2 = phase + 0.5f - std::floor (phase + 0.5f);

    const auto w1 = std::sin (juce::MathConstants<float>::pi * phase);
    const auto w2 = std::sin (juce::MathConstants<float>::pi * phase2);
    return line.read ((1.0f - phase) * window) * w1 * w1
         + line.read ((1.0f - phase2) * window) * w2 * w2;
}

//==============================================================================
namespace
{
    constexpr float lineMs[] { 29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 59.9f, 67.1f, 73.3f };
    constexpr float diffuserMs[] { 3.2f, 2.4f, 8.6f, 6.3f };
    constexpr float maxSizeFactor = 3.0f;

    // in-place 8-point fast Walsh-Hadamard transform, orthonormal
    inline void hadamard8 (float* x)
    {
        for (int h = 1; h < 8; h *= 2)
            for (int i = 0; i < 8; i += h * 2)
                for (int j = i; j < i + h; ++j)
                {
                    const auto a = x[j], b = x[j + h];
                    x[j] = a + b;
                    x[j + h] = a - b;
                }
        for (int i = 0; i < 8; ++i)
            x[i] *= 0.35355339f; // 1/sqrt(8)
    }
}

void ShimmerReverb::prepare (double sr)
{
    sampleRate = sr;
    for (int i = 0; i < numLines; ++i)
        lines[(size_t) i].prepare ((int) (lineMs[i] * 0.001f * maxSizeFactor * 1.01f * (float) sr) + 8);
    for (int i = 0; i < numDiffusers; ++i)
    {
        diffuserDelays[(size_t) i] = juce::jmax (1, (int) (diffuserMs[i] * 0.001f * (float) sr));
        diffusers[(size_t) i].prepare (diffuserDelays[(size_t) i] + 2);
    }
    shifter.prepare ((int) (0.05 * sr));
    reset();
}

void ShimmerReverb::reset()
{
    for (auto& l : lines) l.clear();
    for (auto& d : diffusers) d.clear();
    damp.fill (0.0f);
    shifter.reset();
    smoothedSize = -1.0f;
    modPhase = 0.0f;
}

void ShimmerReverb::process (juce::AudioBuffer<float>& buffer, float mix, float size, float decaySeconds, float damping, float shimmer)
{
    auto* l = buffer.getWritePointer (0);
    auto* r = buffer.getWritePointer (1);
    const auto sr = (float) sampleRate;

    const auto sizeTarget = 0.4f + (maxSizeFactor - 0.4f) * size;
    if (smoothedSize < 0.0f)
        smoothedSize = sizeTarget;

    // feedback gain per line for the requested RT60
    float gains[numLines];
    for (int i = 0; i < numLines; ++i)
    {
        const auto lenSamples = lineMs[i] * 0.001f * sizeTarget * sr;
        gains[i] = std::pow (10.0f, -3.0f * lenSamples / (juce::jmax (0.1f, decaySeconds) * sr));
    }

    const auto dampK = 0.85f * damping;
    const auto modInc = 0.37f / sr;
    const auto dryGain = std::cos (mix * juce::MathConstants<float>::halfPi);
    const auto wetGain = std::sin (mix * juce::MathConstants<float>::halfPi);

    float out[numLines], fb[numLines];

    for (int n = 0; n < buffer.getNumSamples(); ++n)
    {
        smoothedSize += 0.0001f * (sizeTarget - smoothedSize);
        modPhase += modInc;
        modPhase -= std::floor (modPhase);

        // input diffusion (allpass chain)
        auto x = 0.5f * (l[n] + r[n]);
        for (int d = 0; d < numDiffusers; ++d)
        {
            auto& ap = diffusers[(size_t) d];
            const auto delayed = ap.read ((float) diffuserDelays[(size_t) d]);
            const auto v = x + 0.6f * delayed;
            ap.push (v);
            x = delayed - 0.6f * v;
        }

        // read lines (slowly modulated lengths avoid metallic ringing)
        for (int i = 0; i < numLines; ++i)
        {
            const auto mod = 1.0f + 0.0025f * std::sin (twoPi * (modPhase + 0.13f * (float) i));
            out[i] = lines[(size_t) i].read (lineMs[i] * 0.001f * smoothedSize * sr * mod);
            damp[(size_t) i] = out[i] + dampK * (damp[(size_t) i] - out[i]);
            fb[i] = damp[(size_t) i];
        }

        hadamard8 (fb);

        // shimmer: replace part of the loop's common component with an
        // octave-up copy. Energy stays below the feedback gain, so it is stable.
        float common = 0.0f;
        for (int i = 0; i < numLines; ++i)
        {
            fb[i] *= gains[i];
            common += fb[i];
        }
        common *= 0.35355339f;
        const auto shifted = shifter.process (common);
        const auto shimmerDelta = shimmer * (shifted - common) * 0.35355339f;

        for (int i = 0; i < numLines; ++i)
        {
            const auto in = x * ((i & 1) ? -0.35f : 0.35f);
            lines[(size_t) i].push (juce::jlimit (-4.0f, 4.0f, in + fb[i] + shimmerDelta));
        }

        const auto wetL = 0.6f * (out[0] + out[2] + out[4] + out[6]);
        const auto wetR = 0.6f * (out[1] + out[3] + out[5] + out[7]);

        l[n] = l[n] * dryGain + wetL * wetGain;
        r[n] = r[n] * dryGain + wetR * wetGain;
    }
}
