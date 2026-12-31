// Unity Blind Pro - Peace Audio Labs
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "gui/MainView.h"

class UnityBlindEditor : public juce::AudioProcessorEditor, public juce::FileDragAndDropTarget
{
public:
    explicit UnityBlindEditor (UnityBlindProcessor&);
    ~UnityBlindEditor() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag (const juce::StringArray& files) override;
    void filesDropped (const juce::StringArray& files, int, int) override;
    void fileDragEnter (const juce::StringArray&, int, int) override { dragging = true; repaint(); }
    void fileDragExit (const juce::StringArray&) override { dragging = false; repaint(); }
    void paintOverChildren (juce::Graphics&) override;

private:
    float viewScale() const;
    juce::AffineTransform viewTransform() const;

    UnityBlindProcessor& proc;
    ub::MainView view;
    bool dragging = false;
};
