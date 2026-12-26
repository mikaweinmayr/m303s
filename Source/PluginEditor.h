#pragma once

#include "PanelEditor.h"
#include "PluginProcessor.h"

// m303s's GUI: the shared panel in m303's bluescreen look, mostly faders.
juce::AudioProcessorEditor* createM303SEditor (M303SProcessor&);
