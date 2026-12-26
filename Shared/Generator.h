#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include "Arpeggiator.h"
#include "Scales.h"

// 303-style pattern generator driven by a single "Melody" number. The number
// seeds everything: the notes and also the riff's style (how busy it is, how
// many slides/accents, loop length, range). Patterns lean on root, octave and
// fifth, and the second half of the loop answers the first, so riffs sound
// written rather than random. mutate() varies the current riff a little.
//
// Incoming notes are consumed: the lowest held key is the root. In "always"
// mode it also plays with no key held, from the default root.
class Generator
{
public:
    struct Settings
    {
        bool enabled = false;
        bool always = false;
        bool transportRunning = true; // for "always": false when the host is stopped
        double stepBeats = 0.25;
        float gate = 0.5f;
        int seed = 1;
        int defaultRoot = 45;
        const Scale* scale = nullptr;
        float densityOverride = -1.0f; // >= 0: use this instead of the seed's density
        bool allowSlides = true;
    };

    void prepare (double sampleRate);
    void reset();
    void process (juce::MidiBuffer& midi, int numSamples, const Settings& settings, const Arpeggiator::Transport& transport);

    // vary the current riff (re-rolls about a quarter of the steps)
    void mutate();

    // for tests
    int getLength() const { return length; }

private:
    struct Step { float note, pitch, octave, accent, slide; };
    static constexpr int maxSteps = 32;

    void regenerate (int seed);
    static void rollStep (Step& s, juce::Random& rng);
    void advance (int from, int to, juce::MidiBuffer& out);
    void triggerStep (int samplePos, juce::MidiBuffer& out);
    void release (int samplePos, juce::MidiBuffer& out);
    int lowestHeld() const;
    int stepToNote (const Step& step, int root, const Scale& scale) const;

    double sampleRate = 44100.0;
    Settings settings;

    std::array<Step, maxSteps> steps {};
    int currentSeed = -1;
    float density = 0.75f, slideAmount = 0.25f, accentAmount = 0.3f;
    int length = 16, range = 1;
    juce::Random mutateRng;

    std::array<bool, 128> held {};
    bool wasEnabled = false;

    double stepSamples = 1.0, samplesToNextStep = 0.0;
    std::optional<double> blockPpq;
    double samplesPerBeat = 1.0;
    juce::int64 freeStep = 0;

    int soundingNote = -1, samplesToNoteOff = -1;
    bool tieToNext = false;
};
