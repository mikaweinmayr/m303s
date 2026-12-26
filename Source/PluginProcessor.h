#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "AcidVoice.h"
#include "Arpeggiator.h"
#include "Ducker.h"
#include "Effects.h"
#include "Generator.h"
#include "MidiChannelFilter.h"
#include "Params.h"
#include "TempoSync.h"

// m303s: the m303 acid voice with m202-style simplicity. One cutoff knob,
// a "squelch" macro (env mod + accent), Play / Arp / Auto modes, and macro
// FX (drive, echo, space, pump).
class M303SProcessor : public juce::AudioProcessor
{
public:
    enum class Mode { play, arp, autoMelody };

    M303SProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    std::atomic<float> displayBpm { 130.0f };
    std::atomic<int> displaySource { (int) TempoSync::Source::internal };

    static const juce::StringArray scaleNames;
    static float decaySeconds (float decay) { return 0.05f + decay * decay * 2.0f; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    float get (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    void quantizeNotes (juce::MidiBuffer& midi, const Scale& scale);

    double sampleRate = 44100.0;
    AcidParams voiceParams;
    AcidVoice voice;
    Arpeggiator arp;
    Generator generator;
    TempoSync tempoSync;
    Ducker ducker;
    PingPongDelay echo;
    ShimmerReverb space;
    std::array<int, 128> quantizedFrom {};
    float toneLp = 0.0f;
    bool lastMutateButton = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (M303SProcessor)
};
