// Unity Blind Pro - Peace Audio Labs
// Toda la interfaz, dibujada a 1300 x 900 (el editor la escala). Pantallas del diseno aprobado:
// Archivos (principal), En vivo, Prueba ABX, Ajustes y Resultados.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"
#include "AudioSetup.h"
#include "Lang.h"

namespace ub
{
/** Lo pone el programa independiente: abre la ventana de audio (interfaz, frecuencia, buffer). */
extern std::function<void()> showAudioSettings;

class MainView : public juce::Component, private juce::Timer
{
public:
    static constexpr int kW = 1300, kH = 900;
    enum class Page { files, live, abx, settings, results, welcome };

    explicit MainView (UnityBlindProcessor&);
    ~MainView() override;

    void paint (juce::Graphics&) override;
    void resized() override { W = (float) getWidth(); H = (float) getHeight(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

    void openAddFiles();
    void setPage (Page p);
    /** Para capturas: abre el asistente, un paso del recorrido o una lista desplegable. */
    void startTour (int stepIndex = 0) { page = Page::files; tourStep = stepIndex; repaint(); }
    void openDemoDropdown (int field);
    void closeDropdown() { dropdown.open = false; tourStep = -1; }
    void showWelcome (const juce::String& det) { detected = det; page = Page::welcome; repaint(); }
    Page getPage() const { return page; }
    void showMessage (const juce::String& m) { message = ub::tr (m); messageUntil = juce::Time::getMillisecondCounter() + 4000; repaint(); }

private:
    void timerCallback() override;

    // zonas pulsables, reconstruidas en cada repintado
    struct Hit
    {
        juce::Rectangle<float> r;
        std::function<void()> click;
        std::function<void (float x, float y, bool start)> drag;
        std::function<void()> release;
    };
    std::vector<Hit> hits;
    juce::Point<float> mousePt;

    // lista desplegable propia (con el estilo del programa, no el menu gris del sistema)
    struct Dropdown
    {
        bool open = false;
        juce::Rectangle<float> anchor;
        juce::StringArray items;
        int selected = -1;
        juce::String title;
        std::function<void (int)> pick;
    } dropdown;
    void openDropdown (juce::Rectangle<float> anchor, const juce::StringArray& items, int selected, const juce::String& title, std::function<void (int)> pick);
    void paintDropdown (juce::Graphics&);

    // interfaz de audio, asistente inicial y recorrido
    void paintAudioCard (juce::Graphics&, juce::Rectangle<float>, bool large);
    void selectBox (juce::Graphics&, juce::Rectangle<float>, const juce::String& lab, const AudioChoice&, int field, bool large);
    void paintWelcome (juce::Graphics&);
    void paintTour (juce::Graphics&);
    void finishSetup (bool withTour);
    int tourStep = -1;
    bool firstRunChecked = false;
    juce::String detected;
    const Hit* active = nullptr;
    void hit (juce::Rectangle<float> r, std::function<void()> f) { hits.push_back ({ r, std::move (f), nullptr }); }
    void dragHit (juce::Rectangle<float> r, std::function<void (float, float, bool)> f, std::function<void()> rel = nullptr) { hits.push_back ({ r, nullptr, std::move (f), std::move (rel) }); }

    // pantallas
    void paintHeader (juce::Graphics&, bool showPresets);
    void paintFiles (juce::Graphics&);
    void paintLevelCard (juce::Graphics&, juce::Rectangle<float>);
    void paintStage (juce::Graphics&, juce::Rectangle<float>);
    void paintChoiceCard (juce::Graphics&, juce::Rectangle<float>);
    void paintFragment (juce::Graphics&, juce::Rectangle<float>);
    void paintTable (juce::Graphics&, juce::Rectangle<float>);
    void paintDock (juce::Graphics&);
    void paintLive (juce::Graphics&);
    void paintAbx (juce::Graphics&);
    void paintSettings (juce::Graphics&);
    void paintResults (juce::Graphics&);
    void paintRing (juce::Graphics&, juce::Point<float> c, float innerR, const std::vector<float>* ov, double progress,
                    juce::Colour lit, juce::Colour unlit, int bars = 72, float maxLen = 40.0f);
    void paintFooter (juce::Graphics&);
    void sphere (juce::Graphics&, juce::Rectangle<float> r, juce::Colour top, juce::Colour bottom, juce::Colour edge);
    void glossyCircle (juce::Graphics&, juce::Rectangle<float> r, bool on);

    // acciones
    void selectPosition (int pos);
    void step (int delta);
    void togglePlay();
    void startAbxDefault();
    void exportCsv();
    void exportWavs();
    std::vector<int> ranking() const;     // indices de pista ordenados por nota

    UnityBlindProcessor& proc;
    Session& s;
    Page page = Page::files;
    juce::String fragChip = "Completa";
    int tableScroll = 0;
    float W = (float) kW, H = (float) kH;   // tamano logico actual (minimo 1300 x 900)
    struct FilesLayout { juce::Rectangle<float> level, stage, choice, fragment, table; };
    FilesLayout filesLayout() const;
    int resultsScroll = 0;
    juce::String message;
    juce::uint32 messageUntil = 0;
    std::unique_ptr<juce::FileChooser> chooser;
    float spin = 0.0f;
    double dragAnchor = -1.0;   // inicio de un fragmento nuevo arrastrado sobre la onda
};
} // namespace ub
