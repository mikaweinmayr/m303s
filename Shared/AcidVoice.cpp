#include "AcidVoice.h"

namespace
{
    constexpr float twoPi = juce::MathConstants<float>::twoPi;

    inline float polyBlep (float t, float dt)
    {
        if (t < dt)        { t /= dt; return t + t - t * t - 1.0f; }
        if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
        return 0.0f;
    }

    inline float noteToLogFreq (int note) { return std::log2 (440.0f) + ((float) note - 69.0f) / 12.0f; }
}

void AcidVoice::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    reset();
}

void AcidVoice::reset()
{
    stackSize = 0;
    gate = attacking = accentNote = false;
    ampEnv = filterEnv = accentEnv = accentCharge = 0.0f;
    s1 = s2 = s3 = s4 = 0.0f;
    phase = 0.0f;
    logFreq = targetLogFreq = noteToLogFreq (36);
}

void AcidVoice::noteOn (int note, int velocity)
{
    // remove duplicates, then push on top
    for (int i = 0; i < stackSize; ++i)
        if (stack[(size_t) i] == note)
        {
            for (int j = i; j < stackSize - 1; ++j)
                stack[(size_t) j] = stack[(size_t) j + 1];
            --stackSize;
            break;
        }
    if (stackSize == (int) stack.size())
    {
        for (int j = 0; j < stackSize - 1; ++j)
            stack[(size_t) j] = stack[(size_t) j + 1];
        --stackSize;
    }
    stack[(size_t) stackSize++] = note;

    accentNote = velocity >= 100;
    targetLogFreq = noteToLogFreq (note);

    if (gate)
        return; // legato -> slide, no retrigger

    // fresh note: jump to pitch and retrigger the envelopes
    gate = true;
    logFreq = targetLogFreq;
    attacking = true;
    filterEnv = 1.0f;
    if (accentNote)
        accentEnv = 1.0f;
}

void AcidVoice::noteOff (int note)
{
    for (int i = 0; i < stackSize; ++i)
        if (stack[(size_t) i] == note)
        {
            for (int j = i; j < stackSize - 1; ++j)
                stack[(size_t) j] = stack[(size_t) j + 1];
            --stackSize;
            break;
        }
    retarget();
}

void AcidVoice::allNotesOff()
{
    stackSize = 0;
    retarget();
}

void AcidVoice::retarget()
{
    if (stackSize == 0)
        gate = false;
    else
        targetLogFreq = noteToLogFreq (stack[(size_t) stackSize - 1]); // slide back to the previous key
}

void AcidVoice::render (float* out, int start, int end, const AcidParams& p)
{
    const auto sr = (float) sampleRate;

    const auto slideCoeff  = 1.0f - std::exp (-1.0f / (juce::jmax (0.001f, p.slideTime * 0.35f) * sr));
    const auto attackInc   = 1.0f / (0.003f * sr);
    const auto releaseCoef = std::exp (-1.0f / (0.008f * sr));
    const auto ampDecayCoef = p.ampDecay >= 9.9f ? 1.0f : std::exp (-4.6f / (p.ampDecay * sr));
    // accented notes get a short, punchy filter decay like the 303
    const auto decaySeconds = accentNote ? juce::jmin (p.decay, 0.2f) : p.decay;
    const auto filterDecayCoef = std::exp (-4.6f / (decaySeconds * sr));
    const auto accentDecayCoef = std::exp (-4.6f / (0.25f * sr));
    const auto chargeCoef = 1.0f - std::exp (-1.0f / (0.12f * sr));
    const auto k = p.resonance * 4.1f;
    const auto tuneOct = p.tune / 12.0f;
    const auto w = juce::jlimit (0.0f, 2.0f, p.wave);
    const auto accentAmt = p.accent;

    for (int i = start; i < end; ++i)
    {
        // --- envelopes
        if (gate)
        {
            if (attacking)
            {
                ampEnv += attackInc;
                if (ampEnv >= 1.0f) { ampEnv = 1.0f; attacking = false; }
            }
            else
            {
                ampEnv *= ampDecayCoef;
            }
        }
        else
        {
            attacking = false;
            ampEnv *= releaseCoef;
        }
        filterEnv *= filterDecayCoef;
        accentEnv *= accentDecayCoef;
        accentCharge += chargeCoef * (accentEnv - accentCharge);

        if (ampEnv < 1.0e-5f && ! gate)
        {
            ampEnv = 0.0f;
            continue;
        }

        // --- pitch with slide
        logFreq += slideCoeff * (targetLogFreq - logFreq);
        const auto freq = std::exp2 (logFreq + tuneOct);
        const auto dt = juce::jmin (0.45f, freq / sr);

        // --- oscillator: sine -> saw -> square morph
        const auto saw = 2.0f * phase - 1.0f - polyBlep (phase, dt);
        float osc;
        if (w <= 1.0f)
        {
            osc = std::sin (twoPi * phase) * (1.0f - w) + saw * w;
        }
        else
        {
            auto p2 = phase + 0.5f;
            if (p2 >= 1.0f) p2 -= 1.0f;
            const auto square = (phase < 0.5f ? 1.0f : -1.0f) + polyBlep (phase, dt) - polyBlep (p2, dt);
            osc = saw * (2.0f - w) + square * (w - 1.0f) * 0.8f;
        }
        phase += dt;
        if (phase >= 1.0f) phase -= 1.0f;

        // --- cutoff: base + env mod + accent (with build-up on consecutive accents)
        const auto accentOct = accentNote ? accentAmt * (accentEnv * 1.5f + accentCharge * 2.0f) : 0.0f;
        const auto cutoffHz = juce::jlimit (30.0f, sr * 0.42f,
                                            p.cutoff * std::exp2 (p.envMod * filterEnv * 5.0f + accentOct));

        // --- ZDF 4-pole ladder with tanh saturation on the feedback path
        const auto g = std::tan (juce::MathConstants<float>::pi * cutoffHz / sr);
        const auto G = g / (1.0f + g);
        const auto G2 = G * G, G3 = G2 * G, G4 = G3 * G;
        const auto inv = 1.0f / (1.0f + g);
        const auto S = G3 * s1 * inv + G2 * s2 * inv + G * s3 * inv + s4 * inv;

        const auto input = osc * (1.0f + 0.5f * p.resonance); // offset some bass loss at high res
        auto u = (input - k * std::tanh (S)) / (1.0f + k * G4);
        u = std::tanh (u * 1.4f);

        auto v = (u - s1) * G;  const auto y1 = v + s1;  s1 = y1 + v;
        v = (y1 - s2) * G;      const auto y2 = v + s2;  s2 = y2 + v;
        v = (y2 - s3) * G;      const auto y3 = v + s3;  s3 = y3 + v;
        v = (y3 - s4) * G;      const auto y4 = v + s4;  s4 = y4 + v;

        const auto accentGain = accentNote ? 1.0f + accentAmt * 0.7f * accentEnv : 1.0f;
        out[i] += y4 * ampEnv * accentGain * 0.55f;
    }
}
