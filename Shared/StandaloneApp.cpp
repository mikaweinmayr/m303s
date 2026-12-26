// Custom standalone app (JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1). Identical to
// JUCE's default one, except every MIDI input (e.g. the IAC bus Strudel sends
// to) is opened automatically, including devices that appear later, and with
// STANDALONE_NATIVE_WINDOW=1 the window is a native, fullscreen-capable one.

#include <juce_audio_processors/juce_audio_processors.h>

#if JucePlugin_Build_Standalone

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

namespace
{
class AutoMidiStandaloneApp final : public juce::JUCEApplication
{
public:
    AutoMidiStandaloneApp()
    {
        juce::PropertiesFile::Options options;
        options.applicationName     = JucePlugin_Name;
        options.filenameSuffix      = ".settings";
        options.osxLibrarySubFolder = "Application Support";
        appProperties.setStorageParameters (options);
    }

    const juce::String getApplicationName() override    { return JucePlugin_Name; }
    const juce::String getApplicationVersion() override { return JucePlugin_VersionString; }
    bool moreThanOneInstanceAllowed() override          { return true; }
    void anotherInstanceStarted (const juce::String&) override {}

    void initialise (const juce::String&) override
    {
        auto holder = std::make_unique<juce::StandalonePluginHolder> (appProperties.getUserSettings(), false,
                                                                      juce::String{}, nullptr,
                                                                      juce::Array<juce::StandalonePluginHolder::PluginInOuts>{},
                                                                      true /* auto-open MIDI inputs */);

        mainWindow = std::make_unique<juce::StandaloneFilterWindow> (
            getApplicationName(),
            juce::LookAndFeel::getDefaultLookAndFeel().findColour (juce::ResizableWindow::backgroundColourId),
            std::move (holder));
       #if STANDALONE_NATIVE_WINDOW
        // native macOS window: green button = real fullscreen, and Split View
        // (fullscreen side by side with e.g. Chrome) works. Audio/MIDI
        // settings then live in the plugin's own GUI instead of the title bar.
        const auto contentSize = mainWindow->getContentComponent()->getBounds();
        mainWindow->setUsingNativeTitleBar (true);
        mainWindow->setTitleBarButtonsRequired (juce::DocumentWindow::allButtons, false);
        mainWindow->setResizable (true, false);
        // switching the title bar shrinks the window to its minimum: restore
        // it, preferring the size and position saved last time
        auto* props = mainWindow->getPluginHolder()->settings.get();
        const auto w = props != nullptr ? props->getIntValue ("contentW", contentSize.getWidth())  : contentSize.getWidth();
        const auto h = props != nullptr ? props->getIntValue ("contentH", contentSize.getHeight()) : contentSize.getHeight();
        mainWindow->setContentComponentSize (w, h);
        if (props != nullptr && props->containsKey ("windowX") && props->containsKey ("windowY"))
            mainWindow->setTopLeftPosition (props->getIntValue ("windowX"), props->getIntValue ("windowY"));
        else
            mainWindow->centreWithSize (mainWindow->getWidth(), mainWindow->getHeight());
       #endif
        followSystemOutput (mainWindow->getPluginHolder()->deviceManager);
        mainWindow->setVisible (true);
    }

    // Use the output selected in macOS (like Chrome/Strudel do) instead of the
    // device saved last time, which may be a Bluetooth speaker that's gone or
    // the built-in output saved while the speaker was off.
    static void followSystemOutput (juce::AudioDeviceManager& deviceManager)
    {
        auto* type = deviceManager.getCurrentDeviceTypeObject();
        if (type == nullptr)
            return;

        type->scanForDevices();
        const auto names = type->getDeviceNames (false);
        const auto systemDefault = type->getDefaultDeviceIndex (false);
        if (! juce::isPositiveAndBelow (systemDefault, names.size()))
            return;

        auto setup = deviceManager.getAudioDeviceSetup();
        if (setup.outputDeviceName != names[systemDefault])
        {
            setup.outputDeviceName = names[systemDefault];
            deviceManager.setAudioDeviceSetup (setup, true);
        }
    }

    void shutdown() override
    {
       #if STANDALONE_NATIVE_WINDOW
        if (mainWindow != nullptr)
            if (auto* props = mainWindow->getPluginHolder()->settings.get())
                if (auto* content = mainWindow->getContentComponent())
                {
                    props->setValue ("contentW", content->getWidth());
                    props->setValue ("contentH", content->getHeight());
                }
       #endif
        mainWindow = nullptr;
        appProperties.saveIfNeeded();
    }

    void systemRequestedQuit() override
    {
        if (mainWindow != nullptr)
            mainWindow->pluginHolder->savePluginState();

        if (juce::ModalComponentManager::getInstance()->cancelAllModalComponents())
            juce::Timer::callAfterDelay (100, [] { if (auto app = juce::JUCEApplicationBase::getInstance()) app->systemRequestedQuit(); });
        else
            quit();
    }

private:
    juce::ApplicationProperties appProperties;
    std::unique_ptr<juce::StandaloneFilterWindow> mainWindow;
};
}

juce::JUCEApplicationBase* juce_CreateApplication();
juce::JUCEApplicationBase* juce_CreateApplication() { return new AutoMidiStandaloneApp(); }

#endif
