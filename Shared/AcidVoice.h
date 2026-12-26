#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>

// Per-block snapshot of the values the voice needs.
struct AcidParams
{
    float wave = 1.0f, tune = 0.0f;
    float cutoff = 400.0f, resonance = 0.7f, envMod = 0.6f, decay = 0.4f, accent = 0.6f;
    float ampDecay = 4.0f, slideTime = 0.07f;
};

// Monophonic 303-style voice.
//  - Legato (a new key while another is held) = slide: pitch glides and the
//    envelopes are NOT retriggered, exactly like a 303 slide.
//  - Velocity >= 100 = accent: louder, shorter + stronger filter sweep, and
//    consecutive accents push the filter further ("accent sweep").
//  - 4-pole zero-delay-feedback ladder filter with saturation in the loop.
class AcidVoice
{
public:
    void prepare (double sampleRate);
    void reset();

    void noteOn (int note, int velocity);
    void noteOff (int note);
    void allNotesOff();

    // adds mono output to `out` for samples [start, end)
    void render (float* out, int start, int end, const AcidParams& p);

private:
    void retarget();

    double sampleRate = 44100.0;

    // held keys, most recent last
    std::array<int, 16> stack {};
    int stackSize = 0;
    bool gate = false, accentNote = false;

    float logFreq = 0.0f, targetLogFreq = 0.0f; // log2(Hz)
    float phase = 0.0f;

    float ampEnv = 0.0f, filterEnv = 0.0f, accentEnv = 0.0f, accentCharge = 0.0f;
    bool attacking = false;

    float s1 = 0.0f, s2 = 0.0f, s3 = 0.0f, s4 = 0.0f; // ladder stage states
};
