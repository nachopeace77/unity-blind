// Unity Blind Pro - Peace Audio Labs
// Programa independiente: ventana normal de Windows / Mac con minimizar, maximizar (pantalla completa) y cerrar.
// Se compila solo en el programa (no en el plugin). El audio usa el mismo motor que el plugin.
#include <memory>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_plugin_client/juce_audio_plugin_client.h>
#include "PluginProcessor.h"
#include "gui/MainView.h"
#include "gui/Theme.h"
#include "gui/AudioSetup.h"
#include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>

namespace ub
{
/** Conecta la tarjeta "Interfaz de audio" con el AudioDeviceManager del programa. */
class DeviceBridge : public AudioBridge
{
public:
    explicit DeviceBridge (juce::StandalonePluginHolder& h) : holder (h) {}

    AudioState get() override
    {
        auto& dm = holder.deviceManager;
        AudioState st;
        auto& types = dm.getAvailableDeviceTypes();
        for (auto* t : types) st.fields[AudioState::type].items.add (niceType (t->getTypeName()));
        for (int i = 0; i < types.size(); ++i)
            if (types[i]->getTypeName() == dm.getCurrentAudioDeviceType()) st.fields[AudioState::type].selected = i;

        const auto setup = dm.getAudioDeviceSetup();
        if (auto* t = dm.getCurrentDeviceTypeObject())
        {
            st.fields[AudioState::device].items = t->getDeviceNames (false);
            st.fields[AudioState::device].selected = st.fields[AudioState::device].items.indexOf (setup.outputDeviceName);
        }
        if (auto* d = dm.getCurrentAudioDevice())
        {
            st.connected = true;
            st.hasPanel = d->hasControlPanel();
            st.deviceName = d->getName();
            const auto outs = d->getOutputChannelNames();
            for (int c = 0; c + 1 < outs.size(); c += 2)
                st.fields[AudioState::outputs].items.add (juce::String (c + 1) + "-" + juce::String (c + 2) + juce::String (juce::CharPointer_UTF8 (" \xc2\xb7 ")) + pairName (outs[c], outs[c + 1]));
            if (outs.size() == 1) st.fields[AudioState::outputs].items.add ("1 · " + outs[0]);
            const auto active = d->getActiveOutputChannels();
            st.fields[AudioState::outputs].selected = juce::jmax (0, active.findNextSetBit (0)) / 2;

            for (auto r : d->getAvailableSampleRates()) st.fields[AudioState::rate].items.add (rateName (r));
            st.fields[AudioState::rate].selected = d->getAvailableSampleRates().indexOf (d->getCurrentSampleRate());
            const double sr = d->getCurrentSampleRate() > 0 ? d->getCurrentSampleRate() : 48000.0;
            for (auto b : d->getAvailableBufferSizes()) st.fields[AudioState::buffer].items.add (bufferName (b, sr));
            st.fields[AudioState::buffer].selected = d->getAvailableBufferSizes().indexOf (d->getCurrentBufferSizeSamples());
            st.summary = rateName (sr) + juce::String (juce::CharPointer_UTF8 (" \xc2\xb7 ")) + bufferName (d->getCurrentBufferSizeSamples(), sr);
        }
        return st;
    }

    void choose (int field, int index) override
    {
        auto& dm = holder.deviceManager;
        if (field == AudioState::type)
        {
            auto& types = dm.getAvailableDeviceTypes();
            if (! juce::isPositiveAndBelow (index, types.size())) return;
            dm.setCurrentAudioDeviceType (types[index]->getTypeName(), true);
            noInputs();
        }
        else
        {
            auto setup = dm.getAudioDeviceSetup();
            auto* d = dm.getCurrentAudioDevice();
            if (field == AudioState::device)
            {
                auto names = dm.getCurrentDeviceTypeObject() != nullptr ? dm.getCurrentDeviceTypeObject()->getDeviceNames (false) : juce::StringArray();
                if (! juce::isPositiveAndBelow (index, names.size())) return;
                setup.outputDeviceName = names[index];
                setup.inputDeviceName = isAsio() ? names[index] : juce::String();
                setup.useDefaultOutputChannels = true;
            }
            else if (field == AudioState::outputs && d != nullptr)
            {
                setup.outputChannels.clear();
                setup.outputChannels.setRange (index * 2, juce::jmin (2, d->getOutputChannelNames().size() - index * 2), true);
                setup.useDefaultOutputChannels = false;
            }
            else if (field == AudioState::rate && d != nullptr)
            {
                auto rates = d->getAvailableSampleRates();
                if (juce::isPositiveAndBelow (index, rates.size())) setup.sampleRate = rates[index];
            }
            else if (field == AudioState::buffer && d != nullptr)
            {
                auto sizes = d->getAvailableBufferSizes();
                if (juce::isPositiveAndBelow (index, sizes.size())) setup.bufferSize = sizes[index];
            }
            setup.inputChannels.clear();
            setup.useDefaultInputChannels = false;
            dm.setAudioDeviceSetup (setup, true);
        }
        holder.saveAudioDeviceState();
    }

    void testTone() override { holder.deviceManager.playTestSound(); }

    void openPanel() override
    {
        auto& dm = holder.deviceManager;
        if (auto* d = dm.getCurrentAudioDevice())
            if (d->hasControlPanel() && d->showControlPanel())
            {
                dm.closeAudioDevice();
                dm.restartLastAudioDevice();
                holder.saveAudioDeviceState();
            }
    }

    juce::String autoDetect() override
    {
        auto& dm = holder.deviceManager;
        // En Windows se busca la Apollo en ASIO. En Mac no hay ASIO: se busca en Core Audio (mismo resultado).
        for (auto* t : dm.getAvailableDeviceTypes())
        {
           #if JUCE_MAC
            if (! t->getTypeName().containsIgnoreCase ("CoreAudio")) continue;
           #else
            if (! t->getTypeName().containsIgnoreCase ("ASIO")) continue;
           #endif
            t->scanForDevices();
            // 1.0.2: puede haber varios drivers de Universal Audio registrados (Thunderbolt, USB, FireWire antiguo...).
            // Se prueban en orden (FireWire al final) y se queda el primero que de verdad abre.
            juce::StringArray candidates, legacy;
            for (auto& n : t->getDeviceNames (false))
                if (n.containsIgnoreCase ("Universal Audio") || n.containsIgnoreCase ("UAD") || n.containsIgnoreCase ("Apollo"))
                    (n.containsIgnoreCase ("FireWire") ? legacy : candidates).add (n);
            candidates.addArray (legacy);
            if (candidates.isEmpty()) continue;

            const auto previousType = dm.getCurrentAudioDeviceType();
            const auto previousSetup = dm.getAudioDeviceSetup();
            dm.setCurrentAudioDeviceType (t->getTypeName(), true);
            for (auto& n : candidates)
            {
                auto setup = dm.getAudioDeviceSetup();
                setup.outputDeviceName = n;
                // 1.0.5: en Mac (CoreAudio) NO se abre la entrada de la Apollo: abrirla hace que macOS pida
                // permiso de microfono en cada arranque. En ASIO (Windows) el driver exige el mismo dispositivo.
                setup.inputDeviceName = isAsio() ? n : juce::String();
                setup.inputChannels.clear();
                setup.useDefaultInputChannels = false;
                setup.useDefaultOutputChannels = true;
                if (dm.setAudioDeviceSetup (setup, true).isEmpty())
                    if (auto* d = dm.getCurrentAudioDevice())
                        if (d->isOpen() && d->getName() == n)
                        {
                            holder.saveAudioDeviceState();
                            return n;
                        }
            }
            // ninguno abrio: se vuelve a lo que habia (la salida de Windows)
            dm.setCurrentAudioDeviceType (previousType, true);
            dm.setAudioDeviceSetup (previousSetup, true);
        }
        return {};
    }

    bool isFirstRun() override        { return holder.settings == nullptr || ! holder.settings->getBoolValue ("ubSetupDone", false); }
    void markSetupDone() override     { if (holder.settings != nullptr) { holder.settings->setValue ("ubSetupDone", true); if (auto* pf = dynamic_cast<juce::PropertiesFile*> (holder.settings.get())) pf->saveIfNeeded(); } }

private:
    bool isAsio() { return holder.deviceManager.getCurrentAudioDeviceType().containsIgnoreCase ("ASIO"); }

    void noInputs()
    {
        auto& dm = holder.deviceManager;
        auto setup = dm.getAudioDeviceSetup();
        setup.inputChannels.clear();
        setup.useDefaultInputChannels = false;
        setup.inputDeviceName = isAsio() ? setup.outputDeviceName : juce::String();
        dm.setAudioDeviceSetup (setup, true);
    }

    static juce::String decimal (const juce::String& v) { return isEnglish() ? v : v.replace (".", ","); }

    static juce::String niceType (const juce::String& t)
    {
        if (t == "ASIO") return ub::tr ("ASIO (recomendado)");
        if (t.containsIgnoreCase ("Exclusive")) return ub::tr ("Windows Audio (modo exclusivo)");
        if (t.containsIgnoreCase ("Low Latency")) return ub::tr ("Windows Audio (baja latencia)");
        return t;
    }
    static juce::String pairName (const juce::String& a, const juce::String& b)
    {
        // "Monitor L" + "Monitor R" -> "Monitor L / R"
        int k = 0;
        while (k < juce::jmin (a.length(), b.length()) && a[k] == b[k]) ++k;
        while (k > 0 && a[k - 1] != ' ') --k;
        return k > 0 ? a.substring (0, k).trimEnd() + " " + a.substring (k) + " / " + b.substring (k) : a + " / " + b;
    }
    static juce::String rateName (double r)
    {
        const double k = r / 1000.0;
        return (std::abs (k - std::round (k)) < 0.01 ? juce::String ((int) std::round (k)) : decimal (juce::String (k, 1))) + " kHz";
    }
    static juce::String bufferName (int b, double sr)
    {
        return juce::String (b) + ub::tr (" muestras \xc2\xb7 ") + decimal (juce::String (1000.0 * b / sr, 1)) + " ms";
    }

    juce::StandalonePluginHolder& holder;
};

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
        // 1.0.3: tamano libre. Maximizada llena toda la pantalla; tambien se puede achicar y dejar "cuadradita".
        setResizeLimits (640, 440, 10000, 10000);
        centreWithSize (1300, 900);
        if (auto* d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
            if (d->userArea.getHeight() < 960) centreWithSize (1100, 762);
        restoreWindowStateFromString (holder->settings != nullptr ? holder->settings->getValue ("windowState") : juce::String());
        showAudioSettings = [this] { holder->showAudioSettingsDialog(); };
        bridge = std::make_unique<DeviceBridge> (*holder);
        audioBridge = bridge.get();
        if (auto* ed = getContentComponent()) ed->repaint();
    }

    ~MainWindow() override
    {
        showAudioSettings = nullptr;
        audioBridge = nullptr;
        if (holder->settings != nullptr) holder->settings->setValue ("windowState", getWindowStateAsString());
        clearContentComponent();
        holder->savePluginState();
    }

    void closeButtonPressed() override { juce::JUCEApplication::quit(); }

private:
    std::unique_ptr<juce::StandalonePluginHolder> holder;
    std::unique_ptr<DeviceBridge> bridge;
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
        // 1.0.3: idioma. Si nunca se eligio, el del sistema (espanol o ingles); se cambia en Ajustes y se guarda.
        if (auto* us = props.getUserSettings())
        {
            currentLang() = langFromCode (us->getValue ("language"));
            onLanguageChanged() = [this] (Lang l)
            {
                if (auto* u = props.getUserSettings()) { u->setValue ("language", langCode (l)); u->saveIfNeeded(); }
            };
        }
       #if JUCE_MAC
        // 1.0.5: si una version anterior guardo la Apollo tambien como ENTRADA, se borra antes de abrir el audio
        // (con la entrada abierta macOS pide permiso de microfono cada vez que se inicia el programa)
        if (auto* us = props.getUserSettings())
            if (auto xml = us->getXmlValue ("audioSetup"))
                if (xml->getStringAttribute ("audioInputDeviceName").isNotEmpty() || xml->hasAttribute ("audioDeviceInChans"))
                {
                    xml->removeAttribute ("audioInputDeviceName");
                    xml->removeAttribute ("audioDeviceInChans");
                    us->setValue ("audioSetup", xml.get());
                    us->saveIfNeeded();
                }
        // En Mac el programa abre la salida sin entradas (solo reproduce): asi macOS no pide permiso de microfono
        juce::Array<juce::StandalonePluginHolder::PluginInOuts> io;
        juce::StandalonePluginHolder::PluginInOuts soloSalida;
        soloSalida.numIns = 0;
        soloSalida.numOuts = 2;
        io.add (soloSalida);
       #else
        juce::Array<juce::StandalonePluginHolder::PluginInOuts> io;
       #endif
        auto holder = std::make_unique<juce::StandalonePluginHolder> (props.getUserSettings(), false, juce::String{}, nullptr, io, false);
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
