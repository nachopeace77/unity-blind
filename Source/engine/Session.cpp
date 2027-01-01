// Unity Blind Pro - Peace Audio Labs
#include "Session.h"
#include "../gui/Lang.h"

namespace ub
{
Session::Session()
{
    formats.registerBasicFormats();
}

juce::String Session::supportedWildcard()
{
    return "*.wav;*.aif;*.aiff;*.flac;*.mp3;*.ogg";
}

void Session::notify()
{
    if (onChange == nullptr) return;
    auto* mm = juce::MessageManager::getInstanceWithoutCreating();
    if (mm == nullptr) return;
    if (mm->isThisTheMessageThread()) onChange();
    else juce::MessageManager::callAsync ([this] { if (onChange) onChange(); });
}

// ============================================================================ archivos
juce::String Session::addFile (const juce::File& f)
{
    std::unique_ptr<juce::AudioFormatReader> reader (formats.createReaderFor (f));
    if (reader == nullptr) return ub::tr ("No se pudo abrir ") + f.getFileName();
    if (reader->lengthInSamples <= 0) return f.getFileName() + ub::tr (" esta vacio");
    if (reader->lengthInSamples > (juce::int64) reader->sampleRate * 60 * 30) return f.getFileName() + ub::tr (" dura mas de 30 minutos");

    auto t = std::make_shared<Track>();
    t->file = f;
    t->name = f.getFileName();
    t->fileRate = reader->sampleRate;
    const int len = (int) reader->lengthInSamples;
    t->audio.setSize (2, len);
    if (reader->numChannels >= 2)
        reader->read (&t->audio, 0, len, 0, true, true);
    else
    {
        reader->read (&t->audio, 0, len, 0, true, false);
        t->audio.copyFrom (1, 0, t->audio, 0, 0, len);       // mono: el mismo audio en los dos lados
    }
    t->lengthSec = (double) len / t->fileRate;

    // forma de onda para la pantalla
    const int bins = 1200;
    t->overview.assign ((size_t) bins, 0.0f);
    float mx = 1.0e-6f;
    for (int b = 0; b < bins; ++b)
    {
        const int s0 = (int) ((juce::int64) b * len / bins), s1 = juce::jmax (s0 + 1, (int) ((juce::int64) (b + 1) * len / bins));
        float p = 0.0f;
        for (int c = 0; c < 2; ++c) p = juce::jmax (p, t->audio.getMagnitude (c, s0, s1 - s0));
        t->overview[(size_t) b] = p; mx = juce::jmax (mx, p);
    }
    for (auto& v : t->overview) v /= mx;

    // medicion de toda la cancion
    const float* ch[2] = { t->audio.getReadPointer (0), t->audio.getReadPointer (1) };
    t->fullMeas = measure (ch, reader->numChannels >= 2 ? 2 : 1, 0, len, t->fileRate);
    t->meas = t->fullMeas;

    // la tabla del conversor se calcula fuera del candado (tarda) para no cortar el audio
    double engineRate;
    int newIndex = -1;
    { const juce::SpinLock::ScopedLockType sl (lock); engineRate = sr; }
    t->needsSrc = std::abs (t->fileRate - engineRate) > 0.5;
    if (t->needsSrc) t->resampler.prepare (t->fileRate, engineRate);
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        if (std::abs (engineRate - sr) > 0.5) { t->needsSrc = std::abs (t->fileRate - sr) > 0.5; if (t->needsSrc) t->resampler.prepare (t->fileRate, sr); }
        tracks.push_back (t);
        newIndex = (int) tracks.size() - 1;
        order.push_back (newIndex);
        if (currentTrack.load() < 0) { currentTrack = 0; cur.track = 0; cur.gain = 1.0f; }
    }
    matched = false;
    for (auto& tr : tracks) tr->gainDb = 0.0f;
    applyRestoredTo (*t, newIndex);
    notify();
    return {};
}

void Session::removeTrack (int idx)
{
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        if (idx < 0 || idx >= (int) tracks.size()) return;
        tracks.erase (tracks.begin() + idx);
        std::vector<int> o;
        for (int v : order) if (v != idx) o.push_back (v > idx ? v - 1 : v);
        order = o;
        if (favourite == idx) favourite = -1; else if (favourite > idx) --favourite;
        const int c = currentTrack.load();
        const int nc = tracks.empty() ? -1 : (c == idx ? 0 : (c > idx ? c - 1 : c));
        currentTrack = nc; cur.track = nc; old.track = -1;
    }
    match();
    notify();
}

void Session::clear()
{
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        tracks.clear(); order.clear();
        currentTrack = -1; cur.track = -1; old.track = -1; favourite = -1;
    }
    // 1.0.5: "Vaciar la prueba" / "Nueva prueba" olvida tambien las notas y la favorita de la sesion guardada
    // (antes, al volver a cargar los mismos archivos, reaparecian las estrellas y la favorita anteriores)
    forgetRestored();
    playing = false; matched = false; revealed = false; abx = {};
    notify();
}

int Session::getNumTracks() const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    return (int) tracks.size();
}

std::shared_ptr<Track> Session::getTrack (int i) const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    return (i >= 0 && i < (int) tracks.size()) ? tracks[(size_t) i] : nullptr;
}

std::vector<int> Session::getOrder() const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    return order;
}

int Session::positionOf (int trackIndex) const
{
    const auto o = getOrder();
    for (size_t p = 0; p < o.size(); ++p) if (o[p] == trackIndex) return (int) p;
    return -1;
}

void Session::shuffle()
{
    {
        const juce::SpinLock::ScopedLockType sl (lock);
        for (int i = (int) order.size() - 1; i > 0; --i)
            std::swap (order[(size_t) i], order[(size_t) rng.nextInt (i + 1)]);
    }
    revealed = false;
    notify();
}

// ============================================================================ fragmento
double Session::getLongestLength() const
{
    const juce::SpinLock::ScopedLockType sl (lock);
    double m = 0.0;
    for (auto& t : tracks) m = juce::jmax (m, t->lengthSec);
    return m;
}

double Session::getRegionEnd() const
{
    const double e = regionEndRaw.load();
    const double longest = getLongestLength();
    return e <= 0.0 ? longest : juce::jmin (e, longest > 0 ? longest : e);
}

void Session::setRegion (double s, double e, bool remeasure)
{
    regionStart = juce::jmax (0.0, s);
    regionEndRaw = (e > 0.0 && e > s + 1.0) ? e : 0.0;
    if (position.load() < regionStart.load() || position.load() >= getRegionEnd()) seek (regionStart.load());
    if (remeasure)
    {
        const bool wasMatched = matched.load();
        measureAll();
        if (wasMatched) match();
    }
    notify();
}

// ============================================================================ igualacion
void Session::measureAll()
{
    std::vector<std::shared_ptr<Track>> copy;
    { const juce::SpinLock::ScopedLockType sl (lock); copy = tracks; }
    const double s = regionStart.load(), e = getRegionEnd();
    for (auto& t : copy)
    {
        if (isFullSong()) { t->meas = t->fullMeas; continue; }
        const juce::int64 a = (juce::int64) std::llround (s * t->fileRate);
        const juce::int64 b = juce::jmin ((juce::int64) t->audio.getNumSamples(), (juce::int64) std::llround (e * t->fileRate));
        if (b - a < (juce::int64) (t->fileRate * 0.5)) { t->meas = t->fullMeas; continue; }
        const float* ch[2] = { t->audio.getReadPointer (0), t->audio.getReadPointer (1) };
        t->meas = measure (ch, 2, a, b - a, t->fileRate);
    }
}

double Session::levelOf (const Measurement& m) const
{
    if (! m.valid) return kFloorDb;
    if (meter == MeterMode::lufs) return m.lufs;
    return cal == RmsCal::aes17 ? m.rmsAesDb() : m.rmsDb;
}

juce::String Session::unitName() const
{
    return meter == MeterMode::lufs ? "LUFS" : "dB RMS";
}

double Session::lowestLevel() const
{
    std::vector<std::shared_ptr<Track>> copy;
    { const juce::SpinLock::ScopedLockType sl (lock); copy = tracks; }
    double lo = 1.0e9;
    for (auto& t : copy) if (t->meas.valid && levelOf (t->meas) > kFloorDb) lo = juce::jmin (lo, levelOf (t->meas));
    return lo > 1.0e8 ? kFloorDb : lo;
}

void Session::match()
{
    std::vector<std::shared_ptr<Track>> copy;
    { const juce::SpinLock::ScopedLockType sl (lock); copy = tracks; }
    if (copy.empty()) { matched = false; return; }
    const double lo = lowestLevel();
    for (auto& t : copy)
    {
        const double lv = levelOf (t->meas);
        // solo hacia abajo: la mas baja queda en 0 dB, nunca se sube nada
        t->gainDb = (float) juce::jmin (0.0, lv > kFloorDb ? lo - lv : 0.0);
    }
    matched = true;
    notify();
}

void Session::unmatch()
{
    std::vector<std::shared_ptr<Track>> copy;
    { const juce::SpinLock::ScopedLockType sl (lock); copy = tracks; }
    for (auto& t : copy) t->gainDb = 0.0f;
    matched = false;
    notify();
}

// ============================================================================ reproduccion
void Session::prepare (double sampleRate, int)
{
    const juce::SpinLock::ScopedLockType sl (lock);
    sr = sampleRate > 0 ? sampleRate : 48000.0;
    for (auto& t : tracks)
    {
        t->needsSrc = std::abs (t->fileRate - sr) > 0.5;
        if (t->needsSrc) t->resampler.prepare (t->fileRate, sr);
    }
}

float Session::sampleAt (Track& tr, int ch, double t) const noexcept
{
    const int n = tr.audio.getNumSamples();
    const float* d = tr.audio.getReadPointer (ch);
    if (! tr.needsSrc)
    {
        const juce::int64 i = (juce::int64) std::llround (t * tr.fileRate);
        return (i >= 0 && i < n) ? d[i] : 0.0f;
    }
    const double pos = t * tr.fileRate;
    const int half = tr.resampler.getHalfWidth();
    if (pos >= (double) half && pos < (double) (n - half - 1))
        return tr.resampler.interpolate (d, 0, pos);
    // bordes del archivo: interpolacion lineal
    const juce::int64 i = (juce::int64) std::floor (pos);
    if (i < 0 || i + 1 >= n) return (i >= 0 && i < n) ? d[i] : 0.0f;
    const float a = (float) (pos - (double) i);
    return d[i] + a * (d[i + 1] - d[i]);
}

void Session::startVoiceSwitch (int newTrack, double newT)
{
    const float fadeSamples = juce::jmax (1.0f, crossfadeMs.load() * 0.001f * (float) sr);
    old = cur;
    old.step = -1.0f / fadeSamples;
    cur.track = newTrack;
    cur.t = newT;
    cur.gain = 0.0f;
    cur.step = 1.0f / fadeSamples;
}

void Session::selectTrack (int idx)
{
    if (idx < 0 || idx >= getNumTracks()) return;
    pendingSwitch = idx;
    currentTrack = idx;
    notify();
}

void Session::seek (double sec)
{
    pendingSeek = juce::jmax (0.0, sec);
    position = juce::jmax (0.0, sec);
}

void Session::render (juce::AudioBuffer<float>& out, int start, int num)
{
    const juce::SpinLock::ScopedTryLockType sl (lock);
    if (! sl.isLocked() || tracks.empty())
    {
        for (int c = 0; c < out.getNumChannels(); ++c) out.clear (c, start, num);
        return;
    }

    // cambios pedidos desde la interfaz
    const int sw = pendingSwitch.exchange (-1);
    if (sw >= 0 && sw < (int) tracks.size() && sw != cur.track)
        startVoiceSwitch (sw, keepPosition.load() ? cur.t : regionStart.load());
    const double sk = pendingSeek.exchange (-1.0);
    if (sk >= 0.0) startVoiceSwitch (cur.track, sk);
    if (cur.track < 0 || cur.track >= (int) tracks.size()) { cur.track = 0; cur.gain = 1.0f; }

    const double dt = 1.0 / sr;
    const double rStart = regionStart.load();
    double rEnd = regionEndRaw.load();
    double longest = 0.0; for (auto& t : tracks) longest = juce::jmax (longest, t->lengthSec);
    if (rEnd <= 0.0 || rEnd > longest) rEnd = longest;
    const bool loop = loopOn.load();
    const bool isMatched = matched.load();

    float* L = out.getWritePointer (0, start);
    float* R = out.getNumChannels() > 1 ? out.getWritePointer (1, start) : nullptr;
    const bool run = playing.load();
    const int mon = monitor.load();
    const float outGain = (invertPolarity.load() ? -1.0f : 1.0f) * (dim.load() ? 0.1f : 1.0f);

    for (int i = 0; i < num; ++i)
    {
        float l = 0.0f, r = 0.0f;
        if (run)
        {
            for (Voice* v : { &cur, &old })
            {
                if (v->track < 0 || v->track >= (int) tracks.size() || v->gain <= 0.0f && v->step <= 0.0f) continue;
                auto& tr = *tracks[(size_t) v->track];
                const float g = (isMatched ? (float) dbToGain (tr.gainDb.load()) : 1.0f) * v->gain;
                l += g * sampleAt (tr, 0, v->t);
                r += g * sampleAt (tr, 1, v->t);
                v->t += dt;
                if (v->step != 0.0f)
                {
                    v->gain = juce::jlimit (0.0f, 1.0f, v->gain + v->step);
                    if (v->gain <= 0.0f || v->gain >= 1.0f) v->step = 0.0f;
                }
            }
            if (cur.t >= rEnd)
            {
                if (loop) startVoiceSwitch (cur.track, rStart);
                else { playing = false; cur.t = rStart; }
            }
        }
        switch (mon)
        {
            case 1: { const float m = 0.5f * (l + r); l = r = m; break; }
            case 2: { const float d = 0.5f * (l - r); l = d; r = -d; break; }
            case 3: r = l; break;
            case 4: l = r; break;
            default: break;
        }
        l *= outGain; r *= outGain;
        L[i] = l;
        if (R != nullptr) R[i] = r;
    }
    for (int c = 2; c < out.getNumChannels(); ++c) out.clear (c, start, num);
    position = cur.t;
}

// ============================================================================ notas
void Session::setStars (int idx, int s)
{
    if (auto t = getTrack (idx)) t->stars = juce::jlimit (0, 5, s);
    notify();
}

// ============================================================================ ABX
void Session::startAbx (int a, int b, int trials)
{
    abx = {};
    abx.active = true; abx.a = a; abx.b = b; abx.trials = trials;
    abx.xIsB = rng.nextBool() ? 1 : 0;
    abx.listening = 2;
    selectTrack (abx.xIsB ? b : a);
}

void Session::abxListen (int which)
{
    if (! abx.active) return;
    abx.listening = which;
    const int t = which == 0 ? abx.a : which == 1 ? abx.b : (abx.xIsB ? abx.b : abx.a);
    selectTrack (t);
}

void Session::abxAnswer (bool xIsA)
{
    if (! abx.active || abx.finished()) return;
    abx.results.push_back (xIsA == (abx.xIsB == 0));
    abx.xIsB = rng.nextBool() ? 1 : 0;           // nueva X para el siguiente intento
    abxListen (2);
}

void Session::stopAbx()
{
    abx.active = false;
    notify();
}

// ============================================================================ estado
juce::ValueTree Session::toValueTree() const
{
    juce::ValueTree v ("SESSION");
    v.setProperty ("meter", (int) meter, nullptr);
    v.setProperty ("cal", (int) cal, nullptr);
    v.setProperty ("xfade", crossfadeMs.load(), nullptr);
    v.setProperty ("keepPos", keepPosition.load(), nullptr);
    v.setProperty ("loop", loopOn.load(), nullptr);
    v.setProperty ("hideLevels", hideLevels, nullptr);
    v.setProperty ("hideWave", hideWaveform, nullptr);
    v.setProperty ("abxTrials", abxTrialsSetting, nullptr);
    v.setProperty ("monitor", monitor.load(), nullptr);
    v.setProperty ("rStart", regionStart.load(), nullptr);
    v.setProperty ("rEnd", regionEndRaw.load(), nullptr);
    v.setProperty ("matched", matched.load(), nullptr);
    v.setProperty ("revealed", revealed, nullptr);
    const auto o = getOrder();
    for (int idx : o)
        if (auto t = getTrack (idx))
        {
            juce::ValueTree tv ("TRACK");
            tv.setProperty ("path", t->file.getFullPathName(), nullptr);
            tv.setProperty ("stars", t->stars, nullptr);
            tv.setProperty ("fav", favourite == idx, nullptr);
            v.appendChild (tv, nullptr);
        }
    return v;
}

juce::Array<juce::File> Session::fromValueTree (const juce::ValueTree& v)
{
    juce::Array<juce::File> files;
    if (! v.hasType ("SESSION")) return files;
    meter = (MeterMode) (int) v.getProperty ("meter", 0);
    cal = (RmsCal) (int) v.getProperty ("cal", 0);
    crossfadeMs = (float) v.getProperty ("xfade", 20.0f);
    keepPosition = (bool) v.getProperty ("keepPos", true);
    loopOn = (bool) v.getProperty ("loop", true);
    hideLevels = (bool) v.getProperty ("hideLevels", false);
    hideWaveform = (bool) v.getProperty ("hideWave", false);
    abxTrialsSetting = (int) v.getProperty ("abxTrials", 16);
    monitor = (int) v.getProperty ("monitor", 0);
    regionStart = (double) v.getProperty ("rStart", 0.0);
    regionEndRaw = (double) v.getProperty ("rEnd", 0.0);
    revealed = (bool) v.getProperty ("revealed", false);
    restoredPaths.clear(); restoredStars.clear(); restoredFavPath = {};
    for (auto tv : v)
    {
        const juce::File f (tv.getProperty ("path").toString());
        restoredPaths.add (f.getFullPathName());
        restoredStars.add ((int) tv.getProperty ("stars", 0));
        if ((bool) tv.getProperty ("fav", false)) restoredFavPath = f.getFullPathName();
        if (f.existsAsFile()) files.add (f);
    }
    return files;
}

void Session::forgetRestored()
{
    restoredPaths.clear(); restoredStars.clear(); restoredFavPath = {};
}

void Session::applyRestoredTo (Track& t, int index)
{
    // 1.0.5: solo a la version que se acaba de cargar (antes se aplicaba a todas en cada carga y
    // devolvia estrellas viejas a versiones que el usuario ya habia reiniciado con "Nueva prueba")
    const int r = restoredPaths.indexOf (t.file.getFullPathName());
    if (r >= 0) t.stars = restoredStars[r];
    if (restoredFavPath.isNotEmpty() && t.file.getFullPathName() == restoredFavPath) favourite = index;
}
} // namespace ub
