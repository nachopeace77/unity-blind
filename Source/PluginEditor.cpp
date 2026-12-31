// Unity Blind Pro - Peace Audio Labs
#include "PluginEditor.h"
#include "gui/Theme.h"

UnityBlindEditor::UnityBlindEditor (UnityBlindProcessor& p)
    : AudioProcessorEditor (&p), proc (p), view (p)
{
    addAndMakeVisible (view);
    // la interfaz se dibuja a 1300 x 900 y se escala (mismo aspecto en Windows y Mac)
    const bool standalone = p.wrapperType == juce::AudioProcessor::wrapperType_Standalone;
    setResizable (true, ! standalone);
    setResizeLimits (640, 440, 10000, 10000);
    // en el plugin se mantiene la proporcion; en el programa la ventana es libre (maximizar) y la interfaz se centra
    setSize (standalone ? 1300 : 1040, standalone ? 900 : 720);
}

void UnityBlindEditor::paint (juce::Graphics& g)
{
    g.fillAll (ub::theme::bg);
}

void UnityBlindEditor::resized()
{
    // 1.0.3: la interfaz llena SIEMPRE toda la ventana. Se escala para que quepa el diseno minimo (1300 x 900)
    // y el espacio que sobra a lo ancho o a lo alto lo aprovechan los paneles (no quedan franjas).
    const float w = (float) juce::jmax (1, getWidth()), h = (float) juce::jmax (1, getHeight());
    const float sc = juce::jmin (w / ub::MainView::kW, h / ub::MainView::kH);
    view.setTransform (juce::AffineTransform::scale (sc));
    view.setBounds (0, 0, juce::roundToInt (w / sc), juce::roundToInt (h / sc));
}

bool UnityBlindEditor::isInterestedInFileDrag (const juce::StringArray& files)
{
    for (auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;mp3;ogg")) return true;
    return false;
}

void UnityBlindEditor::filesDropped (const juce::StringArray& files, int, int)
{
    dragging = false;
    juce::Array<juce::File> list;
    for (auto& f : files)
        if (juce::File (f).hasFileExtension ("wav;aif;aiff;flac;mp3;ogg")) list.add (juce::File (f));
    if (proc.getMode() == UnityBlindProcessor::live) { view.setPage (ub::MainView::Page::files); }
    proc.loadFiles (list);
    repaint();
}

void UnityBlindEditor::paintOverChildren (juce::Graphics& g)
{
    if (! dragging) return;
    g.setColour (ub::theme::cyan.withAlpha (0.10f));
    g.fillRect (getLocalBounds());
    g.setColour (ub::theme::cyan);
    g.drawRect (getLocalBounds().reduced (6), 2);
    g.setFont (ub::theme::Fonts::get().ui (20, true));
    g.drawText (ub::tr ("Suelta aqu\xc3\xad tus versiones"), getLocalBounds(), juce::Justification::centred);
}
