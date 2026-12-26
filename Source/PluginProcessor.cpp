#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    // the scales that suit acid, as indices into getScales(); the root is the played key
    constexpr int scaleIndices[] { 1, 4, 3, 7, 11 }; // Minor, Phrygian, Dorian, Minor Pentatonic, Root + 5th
    constexpr double rateBeats[] { 0.5, 0.25, 0.125 };

    template <typename T, size_t N>
    T pick (const T (&table)[N], float index) { return table[juce::jlimit (0, (int) N - 1, (int) index)]; }
}

const juce::StringArray M303SProcessor::scaleNames { "Minor", "Phrygian", "Dorian", "Minor Pent.", "Root + 5th" };

M303SProcessor::M303SProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    for (size_t i = 0; i < quantizedFrom.size(); ++i)
        quantizedFrom[i] = (int) i;
}

juce::AudioProcessorValueTreeState::ParameterLayout M303SProcessor::createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto unit = [&] (const char* id, const char* name, float def)
    {
        l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { id, 1 }, name, juce::NormalisableRange<float> (0.0f, 1.0f), def));
    };
    auto choice = [&] (const char* id, const char* name, const juce::StringArray& items, int def)
    {
        l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, def));
    };

    // Acid
    choice (ParamID::wave, "Wave", { "Saw", "Square" }, 0);
    juce::NormalisableRange<float> cutoffRange (40.0f, 10000.0f);
    cutoffRange.setSkewForCentre (600.0f);
    l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { ParamID::cutoff, 1 }, "Cutoff", cutoffRange, 400.0f));
    unit (ParamID::reso,    "Reso", 0.75f);
    unit (ParamID::squelch, "Squelch", 0.55f);
    unit (ParamID::decay,   "Decay", 0.4f);

    // Notes
    choice (ParamID::mode,    "Mode", { "Play", "Arp", "Auto" }, 0);
    choice (ParamID::arpMode, "Arp", { "Up", "Down", "Up/Down", "Random" }, 0);
    l.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { ParamID::arpOctaves, 1 }, "Octaves", 1, 3, 2));
    choice (ParamID::scale,   "Scale", scaleNames, 0);
    choice (ParamID::rate,    "Rate", { "1/8", "1/16", "1/32" }, 1);

    // Melody
    l.add (std::make_unique<juce::AudioParameterInt> (juce::ParameterID { ParamID::genSeed, 1 }, "Melody", 0, 999, 303));
    l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { ParamID::mutate, 1 }, "Mutate (click)", false));

    // FX
    unit (ParamID::drive, "Drive", 0.3f);
    unit (ParamID::echo,  "Echo", 0.2f);
    unit (ParamID::space, "Space", 0.15f);
    unit (ParamID::pump,  "Pump", 0.4f);
    l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { ParamID::volume, 1 }, "Volume",
                                                        juce::NormalisableRange<float> (-30.0f, 6.0f), -4.0f));

    // Sync
    l.add (std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { ParamID::tempo, 1 }, "Tempo (no host/clock)",
                                                        juce::NormalisableRange<float> (60.0f, 200.0f, 0.1f), 130.0f));
    choice (ParamID::midiChannel, "MIDI Input Ch", { "Omni", "1", "2", "3", "4", "5", "6", "7", "8",
                                                     "9", "10", "11", "12", "13", "14", "15", "16" }, 0);
    return l;
}

void M303SProcessor::prepareToPlay (double newSampleRate, int)
{
    sampleRate = newSampleRate;
    voice.prepare (sampleRate);
    arp.prepare (sampleRate);
    generator.prepare (sampleRate);
    tempoSync.prepare (sampleRate);
    ducker.prepare (sampleRate);
    echo.prepare (sampleRate);
    space.prepare (sampleRate);
    toneLp = 0.0f;
    lastMutateButton = get (ParamID::mutate) > 0.5f;
}

bool M303SProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void M303SProcessor::quantizeNotes (juce::MidiBuffer& midi, const Scale& scale)
{
    // Play/Arp: snap to the scale, rooted on A (the usual acid key)
    juce::MidiBuffer out;
    for (const auto meta : midi)
    {
        auto m = meta.getMessage();
        if (m.isNoteOn())
        {
            const auto q = juce::jlimit (0, 127, quantizeToScale (m.getNoteNumber(), 9, scale));
            quantizedFrom[(size_t) m.getNoteNumber()] = q;
            m.setNoteNumber (q);
        }
        else if (m.isNoteOff())
        {
            m.setNoteNumber (quantizedFrom[(size_t) m.getNoteNumber()]);
        }
        out.addEvent (m, meta.samplePosition);
    }
    midi.swapWith (out);
}

void M303SProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    buffer.clear();
    const auto numSamples = buffer.getNumSamples();

    // --- the few knobs -> the full 303 voice
    const auto squelch = get (ParamID::squelch);
    auto& vp = voiceParams;
    vp.wave      = get (ParamID::wave) > 0.5f ? 2.0f : 1.0f;
    vp.tune      = 0.0f;
    vp.cutoff    = get (ParamID::cutoff);
    vp.resonance = get (ParamID::reso);
    vp.envMod    = 0.15f + 0.8f * squelch;
    vp.accent    = 0.3f + 0.7f * squelch;
    vp.decay     = decaySeconds (get (ParamID::decay));
    vp.ampDecay  = 10.0f; // hold
    vp.slideTime = 0.07f;

    // --- MIDI: kick triggers (ch 16) out, channel filter, tempo
    ducker.extractTriggers (midi, 16);
    filterMidiChannel (midi, (int) get (ParamID::midiChannel));
    const auto transport = tempoSync.process (midi, numSamples, getPlayHead(), get (ParamID::tempo));
    displayBpm = (float) transport.bpm;
    displaySource = (int) tempoSync.getSource();

    const auto mode = (Mode) (int) get (ParamID::mode);
    const auto& scale = getScales()[(size_t) pick (scaleIndices, get (ParamID::scale))];
    const auto stepBeats = pick (rateBeats, get (ParamID::rate));

    // --- notes: scale -> arp -> auto melody (each passes through when off)
    if (mode != Mode::autoMelody)
        quantizeNotes (midi, scale);

    Arpeggiator::Settings arpSettings;
    arpSettings.enabled   = mode == Mode::arp;
    arpSettings.mode      = (Arpeggiator::Mode) (int) get (ParamID::arpMode);
    arpSettings.stepBeats = stepBeats;
    arpSettings.octaves   = (int) get (ParamID::arpOctaves);
    arpSettings.gate      = 0.5f;
    arp.process (midi, numSamples, arpSettings, transport);

    const auto mutateButton = get (ParamID::mutate) > 0.5f;
    if (mutateButton != lastMutateButton)
    {
        generator.mutate();
        lastMutateButton = mutateButton;
    }

    Generator::Settings gen;
    gen.enabled   = mode == Mode::autoMelody;
    gen.stepBeats = stepBeats;
    gen.gate      = 0.5f;
    gen.seed      = (int) get (ParamID::genSeed);
    gen.scale     = &scale;
    generator.process (midi, numSamples, gen, transport);

    // --- voice (mono into channel 0)
    auto* data = buffer.getWritePointer (0);
    int pos = 0;
    for (const auto meta : midi)
    {
        const auto eventPos = juce::jlimit (0, numSamples, meta.samplePosition);
        voice.render (data, pos, eventPos, vp);
        pos = eventPos;

        const auto m = meta.getMessage();
        if (m.isNoteOn())                                 voice.noteOn (m.getNoteNumber(), m.getVelocity());
        else if (m.isNoteOff())                           voice.noteOff (m.getNoteNumber());
        else if (m.isAllNotesOff() || m.isAllSoundOff())  voice.allNotesOff();
    }
    voice.render (data, pos, numSamples, vp);

    // --- drive: asymmetric fuzz with a fixed tone filter
    const auto driveAmt = get (ParamID::drive);
    if (driveAmt > 0.001f)
    {
        const auto d = 1.0f + driveAmt * driveAmt * 40.0f;
        const auto bias = 0.25f * driveAmt;
        const auto dc = std::tanh (bias);
        const auto makeup = 1.0f / (1.0f + driveAmt * 1.5f);
        const auto lpCoef = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * 6000.0f / (float) sampleRate);
        for (int i = 0; i < numSamples; ++i)
        {
            toneLp += lpCoef * ((std::tanh (data[i] * d + bias) - dc) - toneLp);
            data[i] = toneLp * makeup;
        }
    }
    buffer.copyFrom (1, 0, buffer, 0, 0, numSamples);

    // --- echo (dotted 1/8), space, pump, volume
    const auto echoAmt = get (ParamID::echo);
    echo.process (buffer, (float) (0.75 * 60.0 / juce::jmax (20.0, transport.bpm)), 0.3f + echoAmt * 0.45f, echoAmt * 0.6f);

    const auto spaceAmt = get (ParamID::space);
    space.process (buffer, spaceAmt * 0.5f, 0.5f + 0.3f * spaceAmt, 1.5f + spaceAmt * 4.0f, 0.5f, 0.0f);

    ducker.process (buffer, get (ParamID::pump), 2.0f, 180.0f);

    const auto gain = juce::Decibels::decibelsToGain (get (ParamID::volume));
    for (int ch = 0; ch < 2; ++ch)
    {
        auto* d = buffer.getWritePointer (ch);
        for (int i = 0; i < numSamples; ++i)
            d[i] = std::tanh (d[i] * gain);
    }
}

juce::AudioProcessorEditor* M303SProcessor::createEditor()
{
    return createM303SEditor (*this);
}

void M303SProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void M303SProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new M303SProcessor();
}
