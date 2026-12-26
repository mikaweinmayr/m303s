#include "WindowFloat.h"

// Non-Apple platforms: floating over other apps' fullscreen windows is a macOS feature.
void setWindowFloatsOverFullscreen (juce::Component&, bool) {}
