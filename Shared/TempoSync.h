#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Arpeggiator.h"

// Works out tempo and beat position for the arp and delay, in priority order:
//   1. the host's tempo/position (FL Studio etc.)
//   2. incoming MIDI clock (e.g. from Strudel): 24 ticks per beat, Start resets
//      the position to beat 0
//   3. the plugin's own Tempo parameter (free-running, no beat position)
// MIDI clock is smoothed with a simple phase-locked loop so browser timing
// jitter doesn't make the arp wobble.
class TempoSync
{
public:
    enum class Source { host, midiClock, internal };

    void prepare (double newSampleRate)
    {
        sampleRate = newSampleRate;
        sampleCounter = 0;
        lastTick = -1;
        avgInterval = 0.0;
        havePhase = pendingStart = false;
        running = true;
    }

    Arpeggiator::Transport process (const juce::MidiBuffer& midi, int numSamples,
                                    juce::AudioPlayHead* playHead, double internalBpm)
    {
        const auto blockStart = sampleCounter;

        // track MIDI clock even when the host is in charge, so switching is seamless
        for (const auto meta : midi)
        {
            const auto m = meta.getMessage();
            if (m.isMidiStart())          { onStart (blockStart + meta.samplePosition); }
            else if (m.isMidiContinue())  { running = true; }
            else if (m.isMidiStop())      { running = false; }
            else if (m.isMidiClock())     { onTick (blockStart + meta.samplePosition); }
        }
        sampleCounter += numSamples;

        Arpeggiator::Transport t;

        if (playHead != nullptr)
        {
            if (const auto pos = playHead->getPosition())
            {
                if (const auto bpm = pos->getBpm())
                {
                    source = Source::host;
                    t.bpm = *bpm;
                    if (const auto ppq = pos->getPpqPosition(); ppq && pos->getIsPlaying())
                        t.ppq = *ppq;
                    return t;
                }
            }
        }

        if (clockActive())
        {
            source = Source::midiClock;
            t.bpm = 60.0 * sampleRate / (avgInterval * 24.0);
            if (running && havePhase)
                t.ppq = ppqAt (blockStart);
            return t;
        }

        source = Source::internal;
        t.bpm = internalBpm;
        return t;
    }

    Source getSource() const { return source; }

private:
    bool clockActive() const
    {
        return lastTick >= 0 && avgInterval > 0.0 && (double) (sampleCounter - lastTick) < 0.5 * sampleRate;
    }

    double ppqAt (juce::int64 sample) const
    {
        return refPpq + (double) (sample - refSample) / (avgInterval * 24.0);
    }

    void onStart (juce::int64 startSample)
    {
        running = true;

        // Start sent together with a tick (e.g. Strudel re-sending Start every
        // bar) may arrive just after it: then that tick is beat 0.
        if (lastTick >= 0 && avgInterval > 0.0 && (double) (startSample - lastTick) < 0.5 * avgInterval)
        {
            tickPpq = 0.0;
            setRef (lastTick, 0.0);
            pendingStart = false;
        }
        else
        {
            pendingStart = true;
        }
    }

    void onTick (juce::int64 tickSample)
    {
        if (lastTick >= 0)
        {
            const auto interval = (double) (tickSample - lastTick);
            if (interval > 0.0005 * sampleRate && interval < 0.5 * sampleRate)
                avgInterval = avgInterval <= 0.0 ? interval : avgInterval + 0.08 * (interval - avgInterval);
        }
        lastTick = tickSample;

        if (pendingStart)
        {
            // the first tick after Start is beat 0
            pendingStart = false;
            tickPpq = 0.0;
            setRef (tickSample, 0.0);
            return;
        }

        tickPpq += 1.0 / 24.0;

        if (! havePhase || avgInterval <= 0.0)
        {
            setRef (tickSample, tickPpq);
            return;
        }

        const auto predicted = ppqAt (tickSample);
        const auto error = tickPpq - predicted;
        setRef (tickSample, std::abs (error) > 0.25 ? tickPpq : predicted + 0.1 * error);
    }

    void setRef (juce::int64 sample, double ppq)
    {
        refSample = sample;
        refPpq = ppq;
        havePhase = true;
    }

    double sampleRate = 44100.0;
    juce::int64 sampleCounter = 0, lastTick = -1, refSample = 0;
    double avgInterval = 0.0, tickPpq = 0.0, refPpq = 0.0;
    bool havePhase = false, pendingStart = false, running = true;
    Source source = Source::internal;
};
