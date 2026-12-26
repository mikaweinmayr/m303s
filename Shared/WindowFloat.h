#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

// Keeps a component's window above other apps, on every Space, including
// another app's fullscreen Space (e.g. a strip of controls over fullscreen
// Chrome). While floating, the app runs as an accessory (no Dock icon).
// macOS only; does nothing elsewhere.
void setWindowFloatsOverFullscreen (juce::Component& anyComponentInWindow, bool shouldFloat);
