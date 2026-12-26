#include "WindowFloat.h"

#if JUCE_MAC
 #import <AppKit/AppKit.h>
#endif

void setWindowFloatsOverFullscreen (juce::Component& c, bool shouldFloat)
{
   #if JUCE_MAC
    auto* peer = c.getTopLevelComponent()->getPeer();
    if (peer == nullptr)
        return;

    auto* view = (NSView*) peer->getNativeHandle();
    NSWindow* window = [view window];
    if (window == nil)
        return;

    if (shouldFloat)
    {
        // macOS only shows another app's windows on a fullscreen Space (e.g.
        // fullscreen Chrome) if that app is an "accessory" app: no Dock icon
        // or menu bar while floating, back to normal when switched off.
        [NSApp setActivationPolicy: NSApplicationActivationPolicyAccessory];
        [window setLevel: NSFloatingWindowLevel];
        [window setCollectionBehavior: NSWindowCollectionBehaviorCanJoinAllSpaces
                                     | NSWindowCollectionBehaviorFullScreenAuxiliary];
        [window setHidesOnDeactivate: NO];
        [window setCanHide: NO];
        [window orderFrontRegardless];
    }
    else
    {
        [NSApp setActivationPolicy: NSApplicationActivationPolicyRegular];
        [window setCanHide: YES];
        [window setLevel: NSNormalWindowLevel];
        [window setCollectionBehavior: NSWindowCollectionBehaviorFullScreenPrimary];
    }
   #else
    juce::ignoreUnused (c, shouldFloat);
   #endif
}
