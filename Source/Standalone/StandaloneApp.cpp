/*
    Custom Standalone entry point.

    JUCE's stock StandaloneFilterApp gives the Standalone build a non-native, JUCE-drawn title
    bar (centred title, JUCE-shaped min/close buttons), a grey "Options" TextButton floating in
    that bar, and the light default LookAndFeel on the Audio/MIDI settings dialog - none of
    which match the rest of Cue Reel's dark, flat chrome. Enabling
    JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP (see CMakeLists.txt, CueReel_Standalone only) swaps in
    the app class below, which:

      - uses the real macOS native title bar (traffic lights, system font),
      - makes CueReelLookAndFeel the default LookAndFeel so the settings dialog / popup menus
        pick up the dark theme,
      - drops JUCE's "Options" button (it collapses to zero height once the title bar is
        native) and instead overlays a small themed gear button on the video area that opens
        the Audio/MIDI settings dialog directly.

    StandaloneFilterApp is `final`, so this re-implements the handful of JUCEApplication hooks
    it needs rather than subclassing it. StandaloneFilterWindow is not final and is reused.
*/

#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_plugin_client/juce_audio_plugin_client.h>
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

#include "UI/CueReelLookAndFeel.h"
#include "UI/IconButton.h"
#include "UI/Icons.h"
#include "UI/Theme.h"

namespace cuereel
{

// Mirrors PlayerView::kTopBarHeightPx - the editor's toolbar strip height. Kept as a local
// copy so this translation unit doesn't have to pull in PlayerView.h (and the whole
// VideoEngine/FFmpeg include chain behind it) just for one constant. If the toolbar height
// changes, update both.
static constexpr int kEditorToolbarHeightPx = 44;

/** StandaloneFilterWindow with a native title bar, the app's dark background, and a themed
    gear button (top-right of the video area) that opens the Audio/MIDI settings dialog - the
    replacement for JUCE's stock "Options" button, which only lives in the non-native title bar
    we've turned off. */
class CueReelStandaloneWindow final : public juce::StandaloneFilterWindow
{
public:
    CueReelStandaloneWindow(const juce::String& title, std::unique_ptr<juce::StandalonePluginHolder> holder)
        : juce::StandaloneFilterWindow(title,
                                       cuereel::Theme::windowBackground,
                                       std::move(holder))
    {
        setUsingNativeTitleBar(true);
        setBackgroundColour(cuereel::Theme::windowBackground);
        setResizable(true, false);

        // The shared plugin editor adds its own bottom-right ResizableCornerComponent (useful in
        // DAW hosts that don't provide resize handles). In the Standalone the native title bar
        // already gives OS edge-resize, so drop the JUCE corner gripper - it's a giveaway and
        // redundant here.
        if (auto* processor = getAudioProcessor())
            if (auto* editor = processor->getActiveEditor())
                editor->setResizable(true, false);

        settingsButton.setWantsKeyboardFocus(false);
        settingsButton.setTooltip("Audio / MIDI settings");
        settingsButton.onClick = [this]
        {
            if (auto* h = getPluginHolder())
                h->showAudioSettingsDialog();
        };
        Component::addAndMakeVisible(settingsButton);
    }

    void resized() override
    {
        juce::StandaloneFilterWindow::resized();

        constexpr int buttonSize = 26;
        constexpr int pad = 9;
        settingsButton.setBounds(getWidth() - buttonSize - pad,
                                 kEditorToolbarHeightPx + pad,
                                 buttonSize, buttonSize);
        settingsButton.toFront(false);
    }

private:
    cuereel::IconButton settingsButton { "Audio settings", cuereel::Icons::drawGear, cuereel::Theme::accent };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CueReelStandaloneWindow)
};

//==============================================================================
class CueReelStandaloneApp final : public juce::JUCEApplication
{
public:
    CueReelStandaloneApp()
    {
        juce::PropertiesFile::Options options;
        options.applicationName     = juce::CharPointer_UTF8(JucePlugin_Name);
        options.filenameSuffix      = ".settings";
        options.osxLibrarySubFolder = "Application Support";
        options.folderName          = "";

        appProperties.setStorageParameters(options);
    }

    const juce::String getApplicationName() override       { return juce::CharPointer_UTF8(JucePlugin_Name); }
    const juce::String getApplicationVersion() override    { return JucePlugin_VersionString; }
    bool moreThanOneInstanceAllowed() override             { return true; }
    void anotherInstanceStarted(const juce::String&) override {}

    void initialise(const juce::String&) override
    {
        lookAndFeel = std::make_unique<cuereel::CueReelLookAndFeel>();
        juce::LookAndFeel::setDefaultLookAndFeel(lookAndFeel.get());

        if (juce::Desktop::getInstance().getDisplays().displays.isEmpty())
        {
            jassertfalse;
            return;
        }

       #ifdef JucePlugin_PreferredChannelConfigurations
        constexpr juce::StandalonePluginHolder::PluginInOuts channels[] { JucePlugin_PreferredChannelConfigurations };
        const juce::Array<juce::StandalonePluginHolder::PluginInOuts> channelConfig(channels, juce::numElementsInArray(channels));
       #else
        const juce::Array<juce::StandalonePluginHolder::PluginInOuts> channelConfig;
       #endif

        auto holder = std::make_unique<juce::StandalonePluginHolder>(appProperties.getUserSettings(),
                                                                     false, juce::String{}, nullptr,
                                                                     channelConfig, false);

        mainWindow = std::make_unique<CueReelStandaloneWindow>(getApplicationName(), std::move(holder));
        mainWindow->setVisible(true);
    }

    void shutdown() override
    {
        mainWindow = nullptr;
        juce::LookAndFeel::setDefaultLookAndFeel(nullptr);
        lookAndFeel = nullptr;
        appProperties.saveIfNeeded();
    }

    void systemRequestedQuit() override
    {
        if (mainWindow != nullptr)
            mainWindow->pluginHolder->savePluginState();

        if (juce::ModalComponentManager::getInstance()->cancelAllModalComponents())
        {
            juce::Timer::callAfterDelay(100, []
            {
                if (auto* app = JUCEApplicationBase::getInstance())
                    app->systemRequestedQuit();
            });
        }
        else
        {
            quit();
        }
    }

private:
    juce::ApplicationProperties appProperties;
    std::unique_ptr<cuereel::CueReelLookAndFeel> lookAndFeel;
    std::unique_ptr<CueReelStandaloneWindow> mainWindow;
};

} // namespace cuereel

juce::JUCEApplicationBase* juce_CreateApplication();
juce::JUCEApplicationBase* juce_CreateApplication() { return new cuereel::CueReelStandaloneApp(); }
