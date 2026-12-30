// Unity Blind Pro - Peace Audio Labs
#include "PluginProcessor.h"
#include "PluginEditor.h"

UnityBlindProcessor::UnityBlindProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true))
{
}

UnityBlindProcessor::~UnityBlindProcessor()
{
    pool.removeAllJobs (true, 5000);
    if (slotIndex.load() >= 0) ub::LiveHub::get().release (slotIndex.load());
}

bool UnityBlindProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono()) return false;
    const auto in = layouts.getMainInputChannelSet();
    return in.isDisabled() || in == out;
}

void UnityBlindProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sampleRateNow = sampleRate;
    session.prepare (sampleRate, samplesPerBlock);
    segLen = juce::jmax (1, (int) std::lround (sampleRate * 0.1));
    shortAlpha = 1.0 - std::exp (-((double) samplesPerBlock / sampleRate) / 0.3);
}

void UnityBlindProcessor::setMode (int m)
{
    mode = m;
    auto& hub = ub::LiveHub::get();
    if (m == live && slotIndex.load() < 0) slotIndex = hub.acquire();
    if (m != live && slotIndex.load() >= 0) { hub.release (slotIndex.load()); slotIndex = -1; }
    session.notify();
}

void UnityBlindProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    if (mode.load() == live) { processLive (buffer); return; }
    // Modo Archivos: la salida es la version elegida (la entrada del DAW no se usa)
    session.render (buffer, 0, buffer.getNumSamples());
}

void UnityBlindProcessor::processLive (juce::AudioBuffer<float>& buffer)
{
    auto& hub = ub::LiveHub::get();
    const int slot = slotIndex.load();
    const int n = buffer.getNumSamples();
    const int nc = juce::jmin (2, buffer.getNumChannels());
    if (slot < 0) return;
    auto& s = hub.slot (slot);

    // ---- medicion de la entrada (antes de la ganancia), regla Samply
    const int epoch = hub.measureEpoch.load();
    if (epoch != liveEpoch) { liveEpoch = epoch; liveSumSq = liveCount = 0.0; winSum.fill (0.0); winCnt.fill (0.0); segSum = segCnt = 0.0; }
    double blockSq = 0.0;
    for (int c = 0; c < nc; ++c)
    {
        const float* d = buffer.getReadPointer (c);
        for (int i = 0; i < n; ++i) blockSq += (double) d[i] * d[i];
    }
    const double blockCnt = (double) n * nc;
    const bool hasSignal = blockCnt > 0 && ub::powerToDb (blockSq / blockCnt) > -70.0;
    shortEnergy += shortAlpha * ((blockCnt > 0 ? blockSq / blockCnt : 0.0) - shortEnergy);
    s.shortDb = (float) ub::powerToDb (shortEnergy);
    if (hasSignal && ! hub.frozen.load())
    {
        if (hub.windowMode.load())
        {
            segSum += blockSq; segCnt += blockCnt;
            if (segCnt >= (double) segLen * nc)
            {
                winSum[(size_t) winPos] = segSum; winCnt[(size_t) winPos] = segCnt;
                winPos = (winPos + 1) % (int) winSum.size(); segSum = segCnt = 0.0;
                double a = 0.0, b = 0.0; for (size_t k = 0; k < winSum.size(); ++k) { a += winSum[k]; b += winCnt[k]; }
                if (b > 0) s.levelDb = (float) ub::powerToDb (a / b);
            }
        }
        else
        {
            liveSumSq += blockSq; liveCount += blockCnt;
            s.levelDb = (float) ub::powerToDb (liveSumSq / liveCount);
        }
    }

    // ---- salida: ganancia fija (<= 0 dB) solo en la instancia activa; las demas en silencio
    const float target = hub.active.load() == slot ? (float) ub::dbToGain (hub.gainDbFor (slot)) : 0.0f;
    const float fade = juce::jmax (1.0f, session.crossfadeMs.load() * 0.001f * (float) sampleRateNow.load());
    const float step = 1.0f / fade;
    for (int i = 0; i < n; ++i)
    {
        if (liveGain < target) liveGain = juce::jmin (target, liveGain + step);
        else if (liveGain > target) liveGain = juce::jmax (target, liveGain - step);
        for (int c = 0; c < buffer.getNumChannels(); ++c) buffer.getWritePointer (c)[i] *= liveGain;
    }
}

// ============================================================================ carga en segundo plano
void UnityBlindProcessor::loadFiles (const juce::Array<juce::File>& files)
{
    for (auto f : files)
    {
        ++busy;
        session.notify();
        pool.addJob ([this, f]
        {
            const auto err = session.addFile (f);
            if (err.isNotEmpty()) { const juce::ScopedLock sl (errorLock); errors.add (err); }
            session.measureAll();
            --busy;
            session.notify();
        });
    }
}

void UnityBlindProcessor::remeasure (bool thenMatch)
{
    ++busy;
    session.notify();
    pool.addJob ([this, thenMatch]
    {
        session.measureAll();
        if (thenMatch) session.match();
        --busy;
        session.notify();
    });
}

juce::StringArray UnityBlindProcessor::takeErrors()
{
    const juce::ScopedLock sl (errorLock);
    auto e = errors; errors.clear(); return e;
}

// ============================================================================ estado
void UnityBlindProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    juce::ValueTree v ("UNITYBLIND");
    v.setProperty ("version", JucePlugin_VersionString, nullptr);
    v.setProperty ("mode", mode.load(), nullptr);
    v.appendChild (session.toValueTree(), nullptr);
    if (auto xml = v.createXml()) copyXmlToBinary (*xml, destData);
}

void UnityBlindProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    auto xml = getXmlFromBinary (data, sizeInBytes);
    if (xml == nullptr) return;
    auto v = juce::ValueTree::fromXml (*xml);
    if (! v.hasType ("UNITYBLIND")) return;
    const bool wasMatched = (bool) v.getChildWithName ("SESSION").getProperty ("matched", false);
    session.clear();
    auto files = session.fromValueTree (v.getChildWithName ("SESSION"));
    setMode ((int) v.getProperty ("mode", 0));
    loadFiles (files);
    if (wasMatched) remeasure (true);
}

juce::AudioProcessorEditor* UnityBlindProcessor::createEditor()
{
    return new UnityBlindEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new UnityBlindProcessor();
}
