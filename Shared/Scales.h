#pragma once

#include <juce_core/juce_core.h>
#include <array>

struct Scale
{
    const char* name;
    std::array<int, 12> steps; // semitones above the root
    int count;
};

inline const std::array<Scale, 12>& getScales()
{
    static const std::array<Scale, 12> scales {{
        { "Chromatic",         { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11 }, 12 },
        { "Minor",             { 0, 2, 3, 5, 7, 8, 10 }, 7 },
        { "Major",             { 0, 2, 4, 5, 7, 9, 11 }, 7 },
        { "Dorian",            { 0, 2, 3, 5, 7, 9, 10 }, 7 },
        { "Phrygian",          { 0, 1, 3, 5, 7, 8, 10 }, 7 },
        { "Phrygian Dominant", { 0, 1, 4, 5, 7, 8, 10 }, 7 },
        { "Harmonic Minor",    { 0, 2, 3, 5, 7, 8, 11 }, 7 },
        { "Minor Pentatonic",  { 0, 3, 5, 7, 10 }, 5 },
        { "Major Pentatonic",  { 0, 2, 4, 7, 9 }, 5 },
        { "Blues",             { 0, 3, 5, 6, 7, 10 }, 6 },
        { "Locrian",           { 0, 1, 3, 5, 6, 8, 10 }, 7 },
        { "Root + 5th",        { 0, 7 }, 2 },
    }};
    return scales;
}

inline juce::StringArray getScaleNames()
{
    juce::StringArray names;
    for (const auto& s : getScales())
        names.add (s.name);
    return names;
}

inline const juce::StringArray& getRootNames()
{
    static const juce::StringArray names { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return names;
}

// Snap a MIDI note down to the nearest note of the scale.
inline int quantizeToScale (int note, int rootPitchClass, const Scale& scale)
{
    const auto pc = ((note - rootPitchClass) % 12 + 12) % 12;
    int best = 0;
    for (int i = 0; i < scale.count; ++i)
        if (scale.steps[(size_t) i] <= pc)
            best = scale.steps[(size_t) i];
    return note - (pc - best);
}

// Scale degree (may exceed one octave) -> semitones above the root.
inline int degreeToSemitones (int degree, const Scale& scale)
{
    return scale.steps[(size_t) (degree % scale.count)] + 12 * (degree / scale.count);
}
