// Unity Blind Pro - Peace Audio Labs
#include "PluginEditor.h"
#include "gui/Theme.h"

UnityBlindEditor::UnityBlindEditor (UnityBlindProcessor& p)
    : AudioProcessorEditor (&p), proc (p), view (p)
{
    addAndMakeVisible (view);
    // la interfaz se dibuja a 1300 x 900 y se escala (mismo aspecto en Windows y Mac)
    setResizable (true, true);
    setResizeLimits (650, 450, 1950, 1350);
    if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) ub::MainView::kW / ub::MainView::kH);
    setSize (1040, 720);
}

void UnityBlindEditor::paint (juce::Graphics& g)
{
    g.fillAll (ub::theme::bg);
}

void UnityBlindEditor::resized()
{
    const float sc = juce::jmin ((float) getWidth() / ub::MainView::kW, (float) getHeight() / ub::MainView::kH);
    view.setTransform (juce::AffineTransform::scale (sc));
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
