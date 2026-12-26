#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <optional>
#include <vector>

// Tempo-synced arpeggiator. Consumes note on/off from the incoming MIDI and
// replaces them with arpeggiated notes; all other MIDI passes through.
// When the host is playing it locks steps to the host's PPQ grid, otherwise
// it free-runs from the first held key.
class Arpeggiator
{
public:
    enum class Mode { up, down, upDown, random };

    struct Settings
    {
        bool enabled = false;
        Mode mode = Mode::up;
        double stepBeats = 0.25; // length of one step in quarter notes
        int octaves = 1;
        float gate = 0.5f;       // fraction of the step the note is held
    };

    struct Transport
    {
        double bpm = 120.0;
        std::optional<double> ppq; // only set when the host is playing
    };

    void prepare (double sampleRate);
    void reset();
    void process (juce::MidiBuffer& midi, int numSamples, const Settings& settings, const Transport& transport);

    static const juce::StringArray rateNames;
    static double rateToBeats (int rateIndex);

private:
    struct HeldNote { int note; juce::uint8 velocity; int channel; };

    void handleNoteEvent (const juce::MidiMessage& m);
    void advance (int from, int to, juce::MidiBuffer& out);
    void triggerStep (int samplePos, juce::MidiBuffer& out);
    void releaseCurrent (int samplePos, juce::MidiBuffer& out);

    double sampleRate = 44100.0;
    Settings settings;
    double stepSamples = 0.0;
    bool wasEnabled = false;
    bool syncedToHost = false;

    std::vector<HeldNote> held;      // sorted by note number
    double samplesToNextStep = 0.0;
    int samplesToNoteOff = -1;       // -1 when no arp note is sounding
    int currentNote = -1, currentChannel = 1;
    int stepIndex = 0;
    juce::Random rng;
};
