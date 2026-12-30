// Unity Blind Pro - Peace Audio Labs
// Toda la interfaz, dibujada a 1300 x 900 (el editor la escala). Pantallas del diseno aprobado:
// Archivos (principal), En vivo, Prueba ABX, Ajustes y Resultados.
#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include "PluginProcessor.h"

namespace ub
{
class MainView : public juce::Component, private juce::Timer
{
public:
    static constexpr int kW = 1300, kH = 900;
    enum class Page { files, live, abx, settings, results };

    explicit MainView (UnityBlindProcessor&);
    ~MainView() override;

    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool keyPressed (const juce::KeyPress&) override;

    void openAddFiles();
    void setPage (Page p);
    Page getPage() const { return page; }
    void showMessage (const juce::String& m) { message = m; messageUntil = juce::Time::getMillisecondCounter() + 4000; repaint(); }

private:
    void timerCallback() override;

    // zonas pulsables, reconstruidas en cada repintado
    struct Hit
    {
        juce::Rectangle<float> r;
        std::function<void()> click;
        std::function<void (float x, float y, bool start)> drag;
    };
    std::vector<Hit> hits;
    const Hit* active = nullptr;
    void hit (juce::Rectangle<float> r, std::function<void()> f) { hits.push_back ({ r, std::move (f), nullptr }); }
    void dragHit (juce::Rectangle<float> r, std::function<void (float, float, bool)> f) { hits.push_back ({ r, nullptr, std::move (f) }); }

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
    void paintFooterSignature (juce::Graphics&, float y);

    // acciones
    void selectPosition (int pos);
    void step (int delta);
    void togglePlay();
    void applyPreset (bool masters);
    void startAbxDefault();
    void exportCsv();
    void exportWavs();
    std::vector<int> ranking() const;     // indices de pista ordenados por nota

    UnityBlindProcessor& proc;
    Session& s;
    Page page = Page::files;
    juce::String preset = "Masters";
    juce::String fragChip = "Completa";
    int tableScroll = 0;
    juce::String message;
    juce::uint32 messageUntil = 0;
    std::unique_ptr<juce::FileChooser> chooser;
    float spin = 0.0f;
};
} // namespace ub
