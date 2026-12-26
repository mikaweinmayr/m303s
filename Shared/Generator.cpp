#include "Generator.h"

void Generator::prepare (double newSampleRate)
{
    sampleRate = newSampleRate;
    reset();
}

void Generator::reset()
{
    held.fill (false);
    wasEnabled = false;
    samplesToNextStep = 0.0;
    freeStep = 0;
    soundingNote = samplesToNoteOff = -1;
    tieToNext = false;
}

void Generator::rollStep (Step& s, juce::Random& rng)
{
    s.note   = rng.nextFloat();
    s.pitch  = rng.nextFloat();
    s.octave = rng.nextFloat();
    s.accent = rng.nextFloat();
    s.slide  = rng.nextFloat();
}

void Generator::regenerate (int seed)
{
    juce::Random rng (seed * 7919 + 17);

    // the riff's style comes from the seed too, within ranges that sound good
    static constexpr int lengths[] { 8, 16, 16, 16, 16, 32 };
    length       = lengths[rng.nextInt ((int) std::size (lengths))];
    density      = 0.55f + 0.35f * rng.nextFloat();
    slideAmount  = 0.15f + 0.30f * rng.nextFloat();
    accentAmount = 0.15f + 0.30f * rng.nextFloat();
    range        = rng.nextFloat() < 0.75f ? 1 : 2;

    for (auto& s : steps)
        rollStep (s, rng);
    steps[0].note = 0.0f;  // the downbeat always plays...
    steps[0].pitch = 0.0f; // ...on the root

    // call and response: the second half mostly repeats the first, but the
    // last two steps stay free for a turnaround
    const auto half = length / 2;
    for (int i = half; i < length - 2; ++i)
        if (rng.nextFloat() < 0.7f)
            steps[(size_t) i] = steps[(size_t) (i - half)];

    currentSeed = seed;
}

void Generator::mutate()
{
    for (int i = 1; i < length; ++i)
        if (mutateRng.nextFloat() < 0.25f)
            rollStep (steps[(size_t) i], mutateRng);
}

int Generator::lowestHeld() const
{
    for (int n = 0; n < 128; ++n)
        if (held[(size_t) n])
            return n;
    return -1;
}

int Generator::stepToNote (const Step& step, int root, const Scale& scale) const
{
    // weighted choice: root 35%, octave 12%, fifth 12%, anything else in range
    int fifth = 0;
    for (int i = 0; i < scale.count; ++i)
        if (scale.steps[(size_t) i] == 7)
            fifth = i;

    const auto numDegrees = scale.count * range;
    int degree;
    if (step.pitch < 0.35f)       degree = 0;
    else if (step.pitch < 0.47f)  degree = scale.count;
    else if (step.pitch < 0.59f)  degree = fifth;
    else                          degree = juce::jmin (numDegrees - 1, (int) ((step.pitch - 0.59f) / 0.41f * (float) numDegrees));

    auto note = root + degreeToSemitones (degree, scale);
    if (step.octave < 0.08f)
        note += 12; // occasional octave jump
    return juce::jlimit (0, 127, note);
}

void Generator::process (juce::MidiBuffer& midi, int numSamples, const Settings& newSettings, const Arpeggiator::Transport& transport)
{
    settings = newSettings;
    if (settings.seed != currentSeed)
        regenerate (settings.seed);

    juce::MidiBuffer out;

    if (! settings.enabled)
    {
        if (wasEnabled)
        {
            release (0, out);
            wasEnabled = false;
        }
        for (const auto meta : midi)
        {
            const auto m = meta.getMessage();
            if (m.isNoteOn())       held[(size_t) m.getNoteNumber()] = true;
            else if (m.isNoteOff()) held[(size_t) m.getNoteNumber()] = false;
            out.addEvent (m, meta.samplePosition);
        }
        midi.swapWith (out);
        return;
    }

    if (! wasEnabled)
    {
        // keys held while in another mode are sounding: stop them
        for (int n = 0; n < 128; ++n)
            if (held[(size_t) n])
                out.addEvent (juce::MidiMessage::noteOff (1, n), 0);
        samplesToNextStep = 0.0;
        freeStep = 0;
        wasEnabled = true;
    }

    samplesPerBeat = sampleRate * 60.0 / juce::jmax (1.0, transport.bpm);
    stepSamples = juce::jmax (1.0, settings.stepBeats * samplesPerBeat);
    blockPpq = transport.ppq;

    if (blockPpq)
    {
        auto phase = std::fmod (*blockPpq, settings.stepBeats);
        if (phase < 0.0)
            phase += settings.stepBeats;
        samplesToNextStep = (phase < 1.0e-6 ? 0.0 : settings.stepBeats - phase) * samplesPerBeat;
    }

    int pos = 0;
    for (const auto meta : midi)
    {
        const auto eventPos = juce::jlimit (0, numSamples, meta.samplePosition);
        advance (pos, eventPos, out);
        pos = eventPos;

        const auto m = meta.getMessage();
        if (m.isNoteOn())
        {
            const auto wasEmpty = lowestHeld() < 0;
            held[(size_t) m.getNoteNumber()] = true;
            if (wasEmpty && ! blockPpq && ! settings.always)
            {
                samplesToNextStep = 0.0; // free-running: start the riff on the key press
                freeStep = 0;
            }
        }
        else if (m.isNoteOff())
        {
            held[(size_t) m.getNoteNumber()] = false;
        }
        else
        {
            out.addEvent (m, pos);
        }
    }
    advance (pos, numSamples, out);

    midi.swapWith (out);
}

void Generator::advance (int from, int to, juce::MidiBuffer& out)
{
    while (from < to)
    {
        const auto remaining = to - from;
        const auto stepOffset = (int) std::ceil (juce::jmax (0.0, samplesToNextStep - 1.0e-9));

        if (samplesToNoteOff >= 0 && samplesToNoteOff < remaining && samplesToNoteOff <= stepOffset)
        {
            from += samplesToNoteOff;
            samplesToNextStep -= samplesToNoteOff;
            release (from, out);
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

void Generator::release (int samplePos, juce::MidiBuffer& out)
{
    if (soundingNote >= 0)
        out.addEvent (juce::MidiMessage::noteOff (1, soundingNote), samplePos);
    soundingNote = samplesToNoteOff = -1;
    tieToNext = false;
}

void Generator::triggerStep (int samplePos, juce::MidiBuffer& out)
{
    // which step: locked to the host/clock bar grid when synced
    int index;
    if (blockPpq)
    {
        const auto ppq = *blockPpq + samplePos / samplesPerBeat;
        const auto stepNumber = (juce::int64) std::floor (ppq / settings.stepBeats + 0.5);
        index = (int) (((stepNumber % length) + length) % length);
    }
    else
    {
        index = (int) (freeStep++ % length);
    }

    const auto heldRoot = lowestHeld();
    const auto active = heldRoot >= 0 || (settings.always && settings.transportRunning);
    const auto& step = steps[(size_t) index];

    const auto stepDensity = settings.densityOverride >= 0.0f ? settings.densityOverride : density;
    if (! active || settings.scale == nullptr || step.note >= stepDensity)
    {
        release (samplePos, out); // rest
        return;
    }

    const auto note = stepToNote (step, heldRoot >= 0 ? heldRoot : settings.defaultRoot, *settings.scale);
    const auto velocity = (juce::uint8) (step.accent < accentAmount ? 127 : 85);
    const auto slides = settings.allowSlides && step.slide < slideAmount;

    if (soundingNote >= 0 && tieToNext)
    {
        // previous step slides into this one: new note-on BEFORE the old
        // note-off makes the mono voice glide without retriggering
        if (note != soundingNote)
        {
            out.addEvent (juce::MidiMessage::noteOn (1, note, velocity), samplePos);
            out.addEvent (juce::MidiMessage::noteOff (1, soundingNote), samplePos);
        }
    }
    else
    {
        release (samplePos, out);
        out.addEvent (juce::MidiMessage::noteOn (1, note, velocity), samplePos);
    }

    soundingNote = note;
    tieToNext = slides;
    samplesToNoteOff = slides ? -1 : juce::jmax (1, (int) (stepSamples * settings.gate));
}
