#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

// Drops channel messages (notes, CCs, pitch bend...) that aren't on `channel`.
// channel 0 = omni. Channel-less messages (MIDI clock, start/stop) always pass.
inline void filterMidiChannel (juce::MidiBuffer& midi, int channel)
{
    if (channel <= 0)
        return;

    juce::MidiBuffer keep;
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.getChannel() == 0 || m.getChannel() == channel)
            keep.addEvent (m, meta.samplePosition);
    }
    midi.swapWith (keep);
}
