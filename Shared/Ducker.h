#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

// MIDI-triggered sidechain ducking ("kickstart" style). Notes on the trigger
// channel are removed from the MIDI stream (they never play) and each note-on
// dips the output volume, then lets it swell back.
class Ducker
{
public:
    void prepare (double newSampleRate)
    {
        sampleRate = newSampleRate;
        samplesSinceTrigger = 1 << 30;
        currentDuck = 0.0f;
    }

    void extractTriggers (juce::MidiBuffer& midi, int triggerChannel)
    {
        numTriggers = 0;
        juce::MidiBuffer keep;
        for (const auto meta : midi)
        {
            const auto m = meta.getMessage();
            if (m.isNoteOnOrOff() && m.getChannel() == triggerChannel)
            {
                if (m.isNoteOn() && numTriggers < maxTriggers)
                    triggers[numTriggers++] = meta.samplePosition;
                continue;
            }
            keep.addEvent (m, meta.samplePosition);
        }
        midi.swapWith (keep);
    }

    void process (juce::AudioBuffer<float>& buffer, float amount, float attackMs, float releaseMs)
    {
        const auto attack  = juce::jmax (1.0f, attackMs  * 0.001f * (float) sampleRate);
        const auto release = juce::jmax (1.0f, releaseMs * 0.001f * (float) sampleRate);
        int next = 0;

        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            while (next < numTriggers && triggers[next] <= i)
            {
                attackStart = currentDuck;
                samplesSinceTrigger = 0;
                ++next;
            }

            const auto s = (float) samplesSinceTrigger;
            float duck;
            if (s < attack)
            {
                duck = attackStart + (1.0f - attackStart) * (s / attack);
            }
            else
            {
                const auto r = juce::jmin (1.0f, (s - attack) / release);
                duck = 1.0f - r * r * (3.0f - 2.0f * r); // smoothstep swell back up
            }
            currentDuck = duck;
            if (samplesSinceTrigger < (1 << 30))
                ++samplesSinceTrigger;

            const auto gain = 1.0f - amount * duck;
            for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
                buffer.getWritePointer (ch)[i] *= gain;
        }
    }

private:
    static constexpr int maxTriggers = 64;
    double sampleRate = 44100.0;
    int triggers[maxTriggers] {};
    int numTriggers = 0;
    int samplesSinceTrigger = 1 << 30;
    float currentDuck = 0.0f, attackStart = 0.0f;
};
