#include "Arpeggiator.h"

const juce::StringArray Arpeggiator::rateNames { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/64" };

double Arpeggiator::rateToBeats (int rateIndex)
{
    static constexpr double beats[] { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125, 0.0625 };
    return beats[juce::jlimit (0, (int) std::size (beats) - 1, rateIndex)];
}

void Arpeggiator::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    reset();
}

void Arpeggiator::reset()
{
    held.clear();
    samplesToNextStep = 0.0;
    samplesToNoteOff = -1;
    currentNote = -1;
    stepIndex = 0;
    wasEnabled = false;
}

void Arpeggiator::process (juce::MidiBuffer& midi, int numSamples, const Settings& newSettings, const Transport& transport)
{
    settings = newSettings;
    juce::MidiBuffer out;

    if (! settings.enabled)
    {
        if (wasEnabled)
        {
            releaseCurrent (0, out);
            wasEnabled = false;
        }

        // keep tracking held notes so switching the arp on mid-chord works
        for (const auto meta : midi)
        {
            const auto m = meta.getMessage();
            if (m.isNoteOnOrOff())
                handleNoteEvent (m);
            out.addEvent (m, meta.samplePosition);
        }
        midi.swapWith (out);
        return;
    }

    if (! wasEnabled)
    {
        // notes held while the arp was off are sounding in the synth: stop them
        for (const auto& h : held)
            out.addEvent (juce::MidiMessage::noteOff (h.channel, h.note), 0);
        samplesToNextStep = 0.0;
        stepIndex = 0;
        wasEnabled = true;
    }

    const auto samplesPerBeat = sampleRate * 60.0 / juce::jmax (1.0, transport.bpm);
    stepSamples = juce::jmax (1.0, settings.stepBeats * samplesPerBeat);

    syncedToHost = transport.ppq.has_value();
    if (syncedToHost)
    {
        // lock to the host grid every block (handles loops and jumps)
        auto phase = std::fmod (*transport.ppq, settings.stepBeats);
        if (phase < 0.0)
            phase += settings.stepBeats; // positions just before beat 0 (pre-roll, MIDI Start)
        const auto beatsToNext = phase < 1.0e-6 ? 0.0 : settings.stepBeats - phase;
        samplesToNextStep = beatsToNext * samplesPerBeat;
    }

    int pos = 0;
    for (const auto meta : midi)
    {
        const auto eventPos = juce::jlimit (0, numSamples, meta.samplePosition);
        advance (pos, eventPos, out);
        pos = eventPos;

        const auto m = meta.getMessage();
        if (m.isNoteOnOrOff())
            handleNoteEvent (m);
        else
            out.addEvent (m, pos);
    }
    advance (pos, numSamples, out);

    midi.swapWith (out);
}

void Arpeggiator::handleNoteEvent (const juce::MidiMessage& m)
{
    const auto note = m.getNoteNumber();
    auto it = std::find_if (held.begin(), held.end(), [note] (const HeldNote& h) { return h.note == note; });

    if (m.isNoteOn())
    {
        const auto wasEmpty = held.empty();
        if (it == held.end())
        {
            held.push_back ({ note, m.getVelocity(), m.getChannel() });
            std::sort (held.begin(), held.end(), [] (const HeldNote& a, const HeldNote& b) { return a.note < b.note; });
        }

        // free-running: start the pattern immediately on the first key
        if (wasEmpty && settings.enabled && ! syncedToHost)
        {
            samplesToNextStep = 0.0;
            stepIndex = 0;
        }
    }
    else if (it != held.end())
    {
        held.erase (it);
    }
}

void Arpeggiator::advance (int from, int to, juce::MidiBuffer& out)
{
    while (from < to)
    {
        const auto remaining = to - from;
        const auto stepOffset = (int) std::ceil (juce::jmax (0.0, samplesToNextStep - 1.0e-9));

        if (samplesToNoteOff >= 0 && samplesToNoteOff < remaining && samplesToNoteOff <= stepOffset)
        {
            from += samplesToNoteOff;
            samplesToNextStep -= samplesToNoteOff;
            releaseCurrent (from, out);
            continue;
        }

        if (stepOffset < remaining)
        {
            from += stepOffset;
            samplesToNextStep -= stepOffset;
            if (samplesToNoteOff >= 0)
                samplesToNoteOff -= stepOffset;
            triggerStep (from, out);
            samplesToNextStep += stepSamples;
            continue;
        }

        samplesToNextStep -= remaining;
        if (samplesToNoteOff >= 0)
            samplesToNoteOff -= remaining;
        break;
    }
}

void Arpeggiator::releaseCurrent (int samplePos, juce::MidiBuffer& out)
{
    if (currentNote >= 0)
        out.addEvent (juce::MidiMessage::noteOff (currentChannel, currentNote), samplePos);
    currentNote = -1;
    samplesToNoteOff = -1;
}

void Arpeggiator::triggerStep (int samplePos, juce::MidiBuffer& out)
{
    releaseCurrent (samplePos, out);

    if (held.empty())
        return;

    const auto numHeld = (int) held.size();
    const auto length = numHeld * juce::jmax (1, settings.octaves);

    int idx = 0;
    switch (settings.mode)
    {
        case Mode::up:     idx = stepIndex % length; break;
        case Mode::down:   idx = length - 1 - (stepIndex % length); break;
        case Mode::upDown:
        {
            const auto cycle = juce::jmax (1, 2 * length - 2);
            const auto p = stepIndex % cycle;
            idx = p < length ? p : cycle - p;
            break;
        }
        case Mode::random: idx = rng.nextInt (length); break;
    }
    ++stepIndex;

    const auto& h = held[(size_t) (idx % numHeld)];
    const auto note = juce::jlimit (0, 127, h.note + 12 * (idx / numHeld));

    out.addEvent (juce::MidiMessage::noteOn (h.channel, note, h.velocity), samplePos);
    currentNote = note;
    currentChannel = h.channel;
    samplesToNoteOff = juce::jmax (1, (int) (stepSamples * settings.gate));
}
