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
    setResizeLimits (650, 450, 10000, 10000);
    // en el plugin se mantiene la proporcion; en el programa la ventana es libre (maximizar) y la interfaz se centra
    if (! standalone) if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) ub::MainView::kW / ub::MainView::kH);
    setSize (standalone ? 1300 : 1040, standalone ? 900 : 720);
}

void UnityBlindEditor::paint (juce::Graphics& g)
{
    // 1.0.2: el fondo del programa continua por toda la ventana (al maximizar en pantallas 16:9 no quedan franjas negras)
    using namespace ub::theme;
    g.fillAll (bg);
    const auto t = viewTransform();
    const auto c = juce::Point<float> (650.0f, 230.0f).transformedBy (t), e = juce::Point<float> (1350.0f, 610.0f).transformedBy (t);
    const auto glowCol = view.getPage() == ub::MainView::Page::abx ? juce::Colour (0xff1e1a14) : glow;
    g.setGradientFill (juce::ColourGradient (glowCol, c.x, c.y, bg, e.x, e.y, true));
    g.fillRect (getLocalBounds());
    // el pie de pagina tambien se prolonga hasta los bordes de la ventana
    const auto fr = juce::Rectangle<float> (0.0f, (float) ub::MainView::kH - 32.0f, (float) ub::MainView::kW, 32.0f).transformedBy (t);
    const juce::Rectangle<float> band (0.0f, fr.getY(), (float) getWidth(), fr.getHeight());
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0c131b), 0, band.getY(), juce::Colour (0xff0a1016), 0, band.getBottom(), false));
    g.fillRect (band);
    g.setColour (border);
    g.fillRect (band.withHeight (juce::jmax (1.0f, viewScale())));
}

float UnityBlindEditor::viewScale() const
{
    return juce::jmin ((float) getWidth() / ub::MainView::kW, (float) getHeight() / ub::MainView::kH);
}

juce::AffineTransform UnityBlindEditor::viewTransform() const
{
    const float sc = viewScale();
    const float ox = ((float) getWidth() - ub::MainView::kW * sc) * 0.5f, oy = ((float) getHeight() - ub::MainView::kH * sc) * 0.5f;
    return juce::AffineTransform::scale (sc).translated (ox, oy);
}

void UnityBlindEditor::resized()
{
    view.setTransform (viewTransform());
    view.setBounds (0, 0, ub::MainView::kW, ub::MainView::kH);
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
    g.drawText (juce::String (juce::CharPointer_UTF8 ("Suelta aqu\xc3\xad tus versiones")), getLocalBounds(), juce::Justification::centred);
}
