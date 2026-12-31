// Unity Blind Pro - Peace Audio Labs
// Programa independiente: ventana normal de Windows / Mac con minimizar, maximizar (pantalla completa) y cerrar.
// Se compila solo en el programa (no en el plugin). El audio usa el mismo motor que el plugin.
#include <memory>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_plugin_client/juce_audio_plugin_client.h>
#include "PluginProcessor.h"
#include "gui/MainView.h"
#include "gui/Theme.h"
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

namespace ub
{
class MainWindow : public juce::DocumentWindow
{
public:
    MainWindow (const juce::String& name, std::unique_ptr<juce::StandalonePluginHolder> h)
        : DocumentWindow (name, theme::bg, DocumentWindow::allButtons), holder (std::move (h))
    {
        setUsingNativeTitleBar (true);
        if (auto* p = holder->processor.get())
            if (auto* ed = p->createEditorIfNeeded())
                setContentOwned (ed, true);
        setResizable (true, false);
        setResizeLimits (900, 620, 10000, 10000);
        centreWithSize (1300, 900);
        if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            if (d->userArea.getHeight() < 960) centreWithSize (1100, 762);
        restoreWindowStateFromString (holder->settings != nullptr ? holder->settings->getValue ("windowState") : juce::String());
        showAudioSettings = [this] { holder->showAudioSettingsDialog(); };
    }

    ~MainWindow() override
    {
        showAudioSettings = nullptr;
        if (holder->settings != nullptr) holder->settings->setValue ("windowState", getWindowStateAsString());
        clearContentComponent();
        holder->savePluginState();
    }

    void closeButtonPressed() override { juce::JUCEApplication::quit(); }

private:
    std::unique_ptr<juce::StandalonePluginHolder> holder;
};

class App : public juce::JUCEApplication
{
public:
    App()
    {
        juce::PropertiesFile::Options o;
        o.applicationName = "Unity Blind Pro";
        o.filenameSuffix = ".settings";
        o.osxLibrarySubFolder = "Application Support";
       #if JUCE_LINUX || JUCE_BSD
        o.folderName = "~/.config";
       #else
        o.folderName = "Peace Audio Labs";
       #endif
        props.setStorageParameters (o);
    }

    const juce::String getApplicationName() override    { return "Unity Blind Pro"; }
    const juce::String getApplicationVersion() override { return JucePlugin_VersionString; }
    bool moreThanOneInstanceAllowed() override          { return false; }

    void initialise (const juce::String&) override
    {
        auto holder = std::make_unique<juce::StandalonePluginHolder> (props.getUserSettings(), false, juce::String{}, nullptr,
                                                                     juce::Array<juce::StandalonePluginHolder::PluginInOuts>{}, false);
        window = std::make_unique<MainWindow> ("Unity Blind Pro", std::move (holder));
        window->setVisible (true);
    }

    void shutdown() override   { window = nullptr; }
    void systemRequestedQuit() override { quit(); }

private:
    juce::ApplicationProperties props;
    std::unique_ptr<MainWindow> window;
};
} // namespace ub

juce::JUCEApplicationBase* juce_CreateApplication() { return new ub::App(); }
