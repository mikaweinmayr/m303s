#include "PluginEditor.h"

namespace
{
    juce::String formatValue (const juce::String& id, double v)
    {
        using namespace ParamID;
        if (id == cutoff)
            return v >= 1000.0 ? juce::String (v / 1000.0, 2) + " khz" : juce::String (juce::roundToInt (v)) + " hz";
        if (id == decay)
        {
            const auto s = M303SProcessor::decaySeconds ((float) v);
            return s < 1.0f ? juce::String (juce::roundToInt (s * 1000.0f)) + " ms" : juce::String (s, 2) + " s";
        }
        if (id == volume) return juce::String (v, 1) + " db";
        if (id == tempo)  return juce::String (juce::roundToInt (v)) + " bpm";
        return {};
    }
}

juce::AudioProcessorEditor* createM303SEditor (M303SProcessor& p)
{
    using namespace ParamID;
    using K = PanelEditor::Kind;

    const std::vector<PanelEditor::Section> sections {
        { "acid",   { { wave, "wave" }, { cutoff, "cutoff" }, { reso, "reso", K::slider }, { squelch, "squelch", K::slider },
                      { decay, "decay", K::slider } } },
        { "notes",  { { mode, "mode" }, { arpMode, "arp" }, { arpOctaves, "octaves", K::slider }, { scale, "scale" }, { rate, "rate" } } },
        { "melody", { { genSeed, "melody", K::slider }, { genSeed, "new", K::randomize }, { mutate, "mutate", K::clickButton } } },
        { "fx",     { { drive, "drive", K::slider }, { echo, "echo", K::slider }, { space, "space", K::slider },
                      { pump, "pump", K::slider }, { volume, "volume", K::slider } } },
        { "sync",   { { tempo, "tempo", K::slider }, { midiChannel, "midi ch" } } },
    };

    auto status = [&p]
    {
        static const char* sources[] { "host", "midi clock", "internal" };
        return juce::String (sources[juce::jlimit (0, 2, p.displaySource.load())]) + "  "
             + juce::String (p.displayBpm.load(), 1) + " bpm";
    };

    return new PanelEditor (p, p.apvts, PanelTheme::bluescreen ("m303s", "simple acid"), sections, formatValue, status, 1000, 600);
}
