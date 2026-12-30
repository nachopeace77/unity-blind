// Unity Blind Pro - Peace Audio Labs
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "engine/Session.h"
#include "engine/LiveHub.h"

class UnityBlindProcessor : public juce::AudioProcessor
{
public:
    UnityBlindProcessor();
    ~UnityBlindProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Unity Blind Pro"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ------------------------------------------------------------------ modos
    enum Mode { files = 0, live = 1 };
    void setMode (int m);
    int getMode() const { return mode.load(); }

    /** Carga archivos en segundo plano (no congela la interfaz ni el audio). */
    void loadFiles (const juce::Array<juce::File>& files);
    /** Vuelve a medir el fragmento y, si estaba igualado, iguala de nuevo (segundo plano). */
    void remeasure (bool thenMatch);
    bool isBusy() const { return busy.load() > 0; }
    juce::StringArray takeErrors();

    ub::Session session;
    int liveSlot() const { return slotIndex.load(); }
    double getSampleRateSafe() const { return sampleRateNow.load(); }

private:
    void processLive (juce::AudioBuffer<float>& buffer);

    std::atomic<int> mode { files };
    std::atomic<int> slotIndex { -1 };
    std::atomic<int> busy { 0 };
    std::atomic<double> sampleRateNow { 48000.0 };
    juce::ThreadPool pool { juce::ThreadPoolOptions{}.withNumberOfThreads (1).withThreadName ("UnityBlind loader") };
    juce::CriticalSection errorLock;
    juce::StringArray errors;

    // medicion en vivo (Samply: energia de L y R juntos)
    int liveEpoch = -1;
    double liveSumSq = 0.0, liveCount = 0.0;
    std::array<double, 100> winSum {}, winCnt {};
    int winPos = 0; double segSum = 0.0, segCnt = 0.0; int segLen = 4800;
    double shortEnergy = 0.0, shortAlpha = 0.01;
    float liveGain = 0.0f;   // ganancia de salida actual (incluye silencio si no es la activa)
};
