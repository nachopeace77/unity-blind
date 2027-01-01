// Unity Blind Pro - Peace Audio Labs
#include "MainView.h"
#include "Theme.h"

namespace ub
{
std::function<void()> showAudioSettings;
AudioBridge* audioBridge = nullptr;
using namespace theme;
using R = juce::Rectangle<float>;

static juce::String U (const char* t) { return juce::String (juce::CharPointer_UTF8 (t)); }
static const juce::String kMinus (juce::CharPointer_UTF8 ("\xe2\x88\x92"));
static const juce::String kAcute_o (juce::CharPointer_UTF8 ("\xc3\xb3"));

MainView::MainView (UnityBlindProcessor& p) : proc (p), s (p.session)
{
    setSize (kW, kH);
    setWantsKeyboardFocus (true);
    s.onChange = [this] { repaint(); };
    // Solo programa: el modo En vivo (plugin dentro del DAW) no existe en el programa
    if (proc.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
    {
        if (proc.getMode() == UnityBlindProcessor::live) proc.setMode (UnityBlindProcessor::files);
    }
    else if (proc.getMode() == UnityBlindProcessor::live) page = Page::live;
    startTimerHz (25);
}

MainView::~MainView()
{
    s.onChange = nullptr;
}

void MainView::timerCallback()
{
    auto errs = proc.takeErrors();
    if (! errs.isEmpty()) showMessage (errs.joinIntoString (" · "));
    spin += 0.08f;
    if (! firstRunChecked && audioBridge != nullptr)
    {
        firstRunChecked = true;
        if (audioBridge->isFirstRun())
        {
            detected = audioBridge->autoDetect();
            page = Page::welcome;
        }
    }
    repaint();
}

// ============================================================================ raton y teclado
void MainView::mouseDown (const juce::MouseEvent& e)
{
    active = nullptr;
    const auto pt = e.position;
    for (auto it = hits.rbegin(); it != hits.rend(); ++it)
        if (it->r.contains (pt)) { active = &*it; break; }
    if (active != nullptr && active->drag) active->drag (pt.x, pt.y, true);
}

void MainView::mouseDrag (const juce::MouseEvent& e)
{
    if (active != nullptr && active->drag) active->drag (e.position.x, e.position.y, false);
}

void MainView::mouseUp (const juce::MouseEvent& e)
{
    if (active != nullptr && active->release) { auto r = active->release; active = nullptr; r(); repaint(); return; }
    if (active != nullptr && active->click && active->r.contains (e.position))
    {
        auto f = active->click;   // la accion puede reconstruir la lista
        active = nullptr;
        f();
        repaint();
        return;
    }
    active = nullptr;
}

void MainView::mouseMove (const juce::MouseEvent& e)
{
    mousePt = e.position;
    if (dropdown.open) repaint();
    bool over = false;
    for (auto& h : hits) if (h.r.contains (e.position)) { over = true; break; }
    setMouseCursor (over ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
}

void MainView::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    // 1.0.3: un paso por cada muesca de la rueda (antes, un giro largo movia una sola fila) y tambien en Resultados
    const int steps = juce::jmax (1, juce::roundToInt (std::abs (w.deltaY) / 0.14f));
    const int delta = (w.deltaY < 0 ? 1 : -1) * steps;
    if (page == Page::files)        tableScroll   = juce::jmax (0, tableScroll + delta);
    else if (page == Page::results) resultsScroll = juce::jmax (0, resultsScroll + delta);
    else return;
    repaint();
}

bool MainView::keyPressed (const juce::KeyPress& k)
{
    const auto c = k.getTextCharacter();
    if (dropdown.open && k.getKeyCode() == juce::KeyPress::escapeKey) { dropdown.open = false; repaint(); return true; }
    if (tourStep >= 0)
    {
        if (k.getKeyCode() == juce::KeyPress::escapeKey) { tourStep = -1; }
        else if (k.getKeyCode() == juce::KeyPress::rightKey || k.getKeyCode() == juce::KeyPress::returnKey) { ++tourStep; }
        else if (k.getKeyCode() == juce::KeyPress::leftKey) { tourStep = juce::jmax (0, tourStep - 1); }
        repaint();
        return true;
    }
    if (page == Page::abx && s.abx.active)
    {
        if (c == '1') { s.abxListen (0); return true; }
        if (c == '2') { s.abxListen (1); return true; }
        if (c == '3') { s.abxListen (2); return true; }
        if (k.getKeyCode() == juce::KeyPress::leftKey)  { s.abxAnswer (true);  return true; }
        if (k.getKeyCode() == juce::KeyPress::rightKey) { s.abxAnswer (false); return true; }
    }
    if (c >= '1' && c <= '9') { selectPosition (c - '1'); return true; }
    if (k.getKeyCode() == juce::KeyPress::spaceKey) { togglePlay(); return true; }
    if (k.getKeyCode() == juce::KeyPress::leftKey)  { step (-1); return true; }
    if (k.getKeyCode() == juce::KeyPress::rightKey) { step (1); return true; }
    return false;
}

// ============================================================================ acciones
void MainView::setPage (Page p)
{
    page = p;
    if (p == Page::live && proc.getMode() != UnityBlindProcessor::live) proc.setMode (UnityBlindProcessor::live);
    if ((p == Page::files || p == Page::abx) && proc.getMode() != UnityBlindProcessor::files) proc.setMode (UnityBlindProcessor::files);
    if (p == Page::abx && ! s.abx.active) startAbxDefault();
    repaint();
    if (auto* parent = getParentComponent()) parent->repaint(); // el fondo de los margenes cambia con la pagina (ABX)
}

void MainView::openAddFiles()
{
    chooser = std::make_unique<juce::FileChooser> (ub::tr ("Elige las versiones a comparar"), juce::File(), Session::supportedWildcard());
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles
                              | juce::FileBrowserComponent::canSelectMultipleItems,
                          [this] (const juce::FileChooser& fc)
                          {
                              juce::Array<juce::File> files;
                              for (auto& f : fc.getResults()) files.add (f);
                              if (! files.isEmpty()) proc.loadFiles (files);
                          });
}

void MainView::selectPosition (int pos)
{
    if (page == Page::live)
    {
        auto& hub = LiveHub::get();
        const int sl = hub.slotAtLetter (pos);
        if (sl >= 0) hub.active = sl;
        return;
    }
    const auto o = s.getOrder();
    if (pos >= 0 && pos < (int) o.size()) s.selectTrack (o[(size_t) pos]);
}

void MainView::step (int d)
{
    if (page == Page::live)
    {
        auto& hub = LiveHub::get();
        const int n = hub.countUsed();
        if (n == 0) return;
        const int a = hub.active.load();
        const int cur = a >= 0 ? hub.slot (a).letter.load() : 0;
        selectPosition ((cur + d + n) % n);
        return;
    }
    const auto o = s.getOrder();
    if (o.empty()) return;
    const int cur = juce::jmax (0, s.positionOf (s.getCurrentTrack()));
    selectPosition ((cur + d + (int) o.size()) % (int) o.size());
}

void MainView::togglePlay()
{
    if (s.isPlaying()) s.pause(); else if (s.getNumTracks() > 0) s.play();
}

void MainView::startAbxDefault()
{
    const auto o = s.getOrder();
    if (o.size() < 2) { showMessage ("Carga al menos 2 versiones para la prueba ABX"); return; }
    s.startAbx (o[0], o[1], s.abxTrialsSetting);
}

std::vector<int> MainView::ranking() const
{
    auto o = s.getOrder();
    std::stable_sort (o.begin(), o.end(), [this] (int a, int b)
    {
        auto ta = s.getTrack (a), tb = s.getTrack (b);
        const int sa = ta ? ta->stars : 0, sb = tb ? tb->stars : 0;
        if (sa != sb) return sa > sb;
        return (a == s.favourite) && (b != s.favourite);
    });
    return o;
}

void MainView::exportCsv()
{
    chooser = std::make_unique<juce::FileChooser> (ub::tr ("Guardar resultados"), juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile (ub::tr ("Unity Blind - resultados.csv")), "*.csv");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [this] (const juce::FileChooser& fc)
    {
        const auto f = fc.getResult();
        if (f == juce::File()) return;
        juce::String csv = ub::tr ("Puesto;Letra;Archivo;RMS orig (Samply);RMS orig (AES17);LUFS orig;Ganancia dB;Pico dBFS;Dinamica antes;Dinamica despues;Estrellas;Favorita") + "\n";
        int place = 1;
        for (int idx : ranking())
            if (auto t = s.getTrack (idx))
            {
                csv << place++ << ";" << Session::letterFor (s.positionOf (idx)) << ";" << t->name << ";"
                    << juce::String (t->meas.rmsDb, 1) << ";" << juce::String (t->meas.rmsAesDb(), 1) << ";" << juce::String (t->meas.lufs, 1) << ";"
                    << juce::String (t->gainDb.load(), 2) << ";" << juce::String (t->meas.peakDb, 2) << ";"
                    << juce::String (t->meas.dynamicDb(), 1) << ";" << juce::String (t->meas.dynamicDb(), 1) << ";"
                    << t->stars << ";" << (s.favourite == idx ? ub::tr ("si") : juce::String()) << "\n";
            }
        if (s.abx.results.size() > 0)
            csv << "\nABX;" << s.abx.correct() << "/" << (int) s.abx.results.size() << ";p=" << juce::String (abxPValue (s.abx.correct(), (int) s.abx.results.size()), 4) << "\n";
        f.replaceWithText (csv);
        showMessage (ub::tr ("Resultados guardados en ") + f.getFileName());
    });
}

void MainView::exportWavs()
{
    chooser = std::make_unique<juce::FileChooser> (ub::tr ("Carpeta para exportar los WAV igualados"), juce::File::getSpecialLocation (juce::File::userDocumentsDirectory));
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this] (const juce::FileChooser& fc)
    {
        const auto dir = fc.getResult();
        if (! dir.isDirectory()) return;
        juce::WavAudioFormat wav;
        int n = 0;
        const auto o = s.getOrder();
        for (size_t p = 0; p < o.size(); ++p)
            if (auto t = s.getTrack (o[p]))
            {
                // la misma ganancia fija que se escucha, en 32 bits flotante (sin recorte ni dither)
                juce::AudioBuffer<float> b (t->audio);
                b.applyGain ((float) dbToGain (s.isMatched() ? t->gainDb.load() : 0.0f));
                const auto out = dir.getChildFile ((s.revealed ? t->file.getFileNameWithoutExtension() + ub::tr (" (igualado)") : "Version " + Session::letterFor ((int) p)) + ".wav");
                out.deleteFile();
                std::unique_ptr<juce::OutputStream> os (out.createOutputStream());
                if (os == nullptr) continue;
                juce::StringPairArray meta; meta.set ("UnityBlindOriginal", t->name);
                std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), t->fileRate, 2, 32, meta, 0));
                if (w == nullptr) continue;
                os.release();
                w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
                ++n;
            }
        showMessage (juce::String (n) + ub::tr (" archivos exportados en ") + dir.getFileName());
    });
}

// ============================================================================ pintura general
void MainView::paint (juce::Graphics& g)
{
    hits.clear();
    g.fillAll (bg);
    {
        juce::ColourGradient rad (page == Page::abx ? juce::Colour (0xff1e1a14) : glow, W * 0.5f, 230.0f, bg, W * 0.5f + 700.0f * W / (float) kW, 230.0f + 380.0f, true);
        g.setGradientFill (rad);
        g.fillRect (getLocalBounds());
    }
    switch (page)
    {
        case Page::files:    paintFiles (g); break;
        case Page::live:     paintLive (g); break;
        case Page::abx:      paintAbx (g); break;
        case Page::settings: paintSettings (g); break;
        case Page::results:  paintResults (g); break;
        case Page::welcome:  paintWelcome (g); break;
    }
    if (tourStep >= 0 && page == Page::files) paintTour (g);
    if (message.isNotEmpty() && juce::Time::getMillisecondCounter() < messageUntil)
    {
        R m (W * 0.5f - 300, H - 62, 600, 40);
        g.setColour (juce::Colour (0xf0101a22)); g.fillRoundedRectangle (m, 20);
        g.setColour (selEdge); g.drawRoundedRectangle (m, 20, 1);
        txt (g, message, m.reduced (16, 0), 13, text, juce::Justification::centred);
    }
    if (dropdown.open) paintDropdown (g);
}

void MainView::paintFooter (juce::Graphics& g)
{
    footer (g, R (0, H - 32, W, 32), JucePlugin_VersionString);
}

void MainView::sphere (juce::Graphics& g, R r, juce::Colour top, juce::Colour bottom, juce::Colour edge)
{
    juce::Path p; p.addEllipse (r);
    juce::DropShadow (juce::Colours::black.withAlpha (0.6f), 30, { 0, 14 }).drawForPath (g, p);
    // aro biselado
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2c3f4b), r.getCentreX(), r.getY(), juce::Colour (0xff071015), r.getCentreX(), r.getBottom(), false));
    g.fillEllipse (r);
    const auto in = r.reduced (5);
    g.setGradientFill (juce::ColourGradient (top, in.getCentreX(), in.getY() + in.getHeight() * 0.25f, bottom, in.getCentreX(), in.getBottom(), true));
    g.fillEllipse (in);
    // brillo especular
    R spec (in.getX() + in.getWidth() * 0.18f, in.getY() + in.getHeight() * 0.03f, in.getWidth() * 0.64f, in.getHeight() * 0.42f);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (0.06f), spec.getCentreX(), spec.getY(), juce::Colours::white.withAlpha (0.0f), spec.getCentreX(), spec.getBottom(), false));
    g.fillEllipse (spec);
    g.setColour (edge); g.drawEllipse (in, 1.0f);
}

void MainView::glossyCircle (juce::Graphics& g, R r, bool on)
{
    juce::Path p; p.addEllipse (r);
    if (on)
    {
        juce::DropShadow (cyan.withAlpha (0.35f), 12, { 0, 2 }).drawForPath (g, p);
        g.setGradientFill (juce::ColourGradient (blue, r.getX(), r.getY(), cyan, r.getRight(), r.getBottom(), false));
    }
    else
    {
        juce::DropShadow (juce::Colours::black.withAlpha (0.55f), 6, { 0, 3 }).drawForPath (g, p);
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff1d2a35), 0, r.getY(), juce::Colour (0xff0d151c), 0, r.getBottom(), false));
    }
    g.fillPath (p);
    g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (on ? 0.35f : 0.10f), 0, r.getY(), juce::Colours::white.withAlpha (0.0f), 0, r.getCentreY(), false));
    g.fillEllipse (r.reduced (r.getWidth() * 0.12f, r.getHeight() * 0.06f).withHeight (r.getHeight() * 0.48f));
    g.setColour (on ? juce::Colours::black.withAlpha (0.2f) : juce::Colour (0xff2a3946)); g.drawEllipse (r, 1.0f);
}

void MainView::paintHeader (juce::Graphics& g, bool)
{
    // selector de modo: el menu se abre justo debajo
    const bool standalone = proc.wrapperType == juce::AudioProcessor::wrapperType_Standalone;
    const juce::String modeName = page == Page::live ? "En vivo" : page == Page::abx ? "Prueba ABX" : "Archivos";
    R mode (28, 26, 178, 36);
    key3d (g, mode, 18);
    if (page == Page::live || page == Page::abx) { g.setColour (page == Page::live ? selEdge : juce::Colour (0xff6b4426)); g.drawRoundedRectangle (mode.reduced (0.5f), 18, 1); }
    float tx = mode.getX() + 16;
    if (page == Page::live) { dot (g, { tx + 2, mode.getCentreY() }, juce::Colour (0xffff5a5f), 3.5f); tx += 14; }
    if (page == Page::abx)  { dot (g, { tx + 2, mode.getCentreY() }, orange, 3.5f); tx += 14; }
    txt (g, ub::tr ("Modo: ") + ub::tr (modeName), R (tx, mode.getY(), mode.getRight() - tx - 26, 36), 13, soft);
    {
        juce::Path pth; const float cx = mode.getRight() - 18, cy = mode.getCentreY();
        pth.startNewSubPath (cx - 4, cy - 2); pth.lineTo (cx, cy + 2); pth.lineTo (cx + 4, cy - 2);
        g.setColour (muted); g.strokePath (pth, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    hit (mode, [this, mode, standalone]
    {
        juce::StringArray items { "Archivos", "Prueba ABX" };
        if (! standalone) items.add ("En vivo (dentro del DAW)");
        const int sel = page == Page::abx ? 1 : page == Page::live ? 2 : 0;
        openDropdown (mode, items, sel, {}, [this] (int r)
        {
            if (r == 0) setPage (Page::files); else if (r == 1) setPage (Page::abx); else if (r == 2) setPage (Page::live);
        });
    });

    logo (g, { W * 0.5f, 22 }, 30);
    spaced (g, "ESCUCHA SIN PREJUICIOS", R (0, 60, W, 14), Fonts::get().ui (10), 4.0f, faint, juce::Justification::centred);

    R sett (W - 28 - 92, 26, 92, 36), mix (sett.getX() - 8 - 104, 26, 104, 36);
    ghost (g, mix, "Mezclar", 13, soft);
    ghost (g, sett, "Ajustes", 13, soft);
    hit (mix, [this] { if (page == Page::live) LiveHub::get().shuffleLetters(); else s.shuffle(); showMessage ("Orden mezclado: las letras cambiaron de lugar"); });
    hit (sett, [this] { setPage (Page::settings); });
}

MainView::FilesLayout MainView::filesLayout() const
{
    // 1.0.3: la pagina se adapta al tamano real de la ventana (llena la pantalla al maximizar)
    FilesLayout L;
    L.level    = R (28, 84, 280, 330);
    L.choice   = R (W - 28 - 280, 84, 280, 330);
    L.stage    = R (326, 84, W - 652, 330);
    L.fragment = R (28, 428, W - 56, 94);
    L.table    = R (28, 536, W - 56, H - 632);
    return L;
}

void MainView::paintFiles (juce::Graphics& g)
{
    paintHeader (g, false);
    const auto L = filesLayout();
    paintLevelCard (g, L.level);
    paintStage (g, L.stage);
    paintChoiceCard (g, L.choice);
    paintFragment (g, L.fragment);
    paintTable (g, L.table);
    paintDock (g);
    paintFooter (g);
}

void MainView::paintLevelCard (juce::Graphics& g, R r)
{
    card (g, r);
    auto in = r.reduced (20, 18);
    label (g, "IGUALAR VOLUMEN", in.removeFromTop (16));
    in.removeFromTop (8);
    const double lo = s.lowestLevel();
    const bool anyTrack = s.getNumTracks() > 0;
    {
        auto row = in.removeFromTop (50);
        const juce::String num = anyTrack ? fmtDb (lo) : "--";
        g.setFont (Fonts::get().number (46)); g.setColour (text);
        const float w = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), num);
        g.drawText (num, row, juce::Justification::centredLeft);
        txt (g, s.unitName(), R (row.getX() + w + 6, row.getY() + 14, 80, 30), 15, cyan);
    }
    txt (g, s.isMatched() ? U ("Todas al nivel de la m\xc3\xa1s baja") : (anyTrack ? "Pulsa Igualar para nivelar" : "Carga tus versiones"),
         in.removeFromTop (18), 12, cyan);
    const juce::String note = s.meter == MeterMode::lufs ? U ("LUFS integrado \xc2\xb7 BS.1770-4 (regla Samply)")
                              : s.cal == RmsCal::samply ? U ("RMS integrado \xc2\xb7 regla Samply (UnityLink Studio)")
                                                         : U ("RMS AES17 +3 dB \xc2\xb7 regla Peace Monitor / bx_meter");
    txt (g, note, in.removeFromTop (16), 11, muted);
    in.removeFromTop (8);
    txt (g, "Medir en", in.removeFromTop (16), 11, dim);
    {
        auto seg = in.removeFromTop (34);
        well3d (g, seg, 17);
        auto a = seg.reduced (3).removeFromLeft ((seg.getWidth() - 6) * 0.5f), b = seg.reduced (3).removeFromRight ((seg.getWidth() - 6) * 0.5f);
        pill (g, a, "RMS", s.meter == MeterMode::rms);
        pill (g, b, "LUFS", s.meter == MeterMode::lufs);
        hit (a, [this] { s.meter = MeterMode::rms; if (s.isMatched()) s.match(); });
        hit (b, [this] { s.meter = MeterMode::lufs; if (s.isMatched()) s.match(); });
    }
    in.removeFromTop (8);
    {
        auto row = in.removeFromTop (24);
        const bool rmsOn = s.meter == MeterMode::rms;   // la calibracion solo aplica al RMS
        txt (g, juce::String (juce::CharPointer_UTF8 ("Calibraci\xc3\xb3n RMS")), row, 12, rmsOn ? dim : juce::Colour (0xff3a4a55));
        R seg (row.getRight() - 132, row.getY(), 132, 24);
        well3d (g, seg, 12);
        R a (seg.getX() + 2, seg.getY() + 2, 60, 20), b (a.getRight() + 2, a.getY(), 66, 20);
        if (rmsOn)
        {
            pill (g, a, "Samply", s.cal == RmsCal::samply, 11);
            pill (g, b, "AES17 +3", s.cal == RmsCal::aes17, 11);
            hit (a, [this] { s.cal = RmsCal::samply; });
            hit (b, [this] { s.cal = RmsCal::aes17; });
        }
        else
        {
            txt (g, "Samply", a, 11, juce::Colour (0xff34434d), juce::Justification::centred);
            txt (g, "AES17 +3", b, 11, juce::Colour (0xff34434d), juce::Justification::centred);
        }
    }
    in.removeFromTop (8);
    {
        auto row = in.removeFromTop (20);
        txt (g, juce::String (juce::CharPointer_UTF8 ("L\xc3\xadmite / techo")), row, 13, dim);
        txt (g, "Ninguno", row, 13, bright, juce::Justification::centredRight);
    }
    auto btn = R (r.getX() + 20, r.getBottom() - 18 - 40, r.getWidth() - 40, 40);
    if (s.isMatched())
    {
        key3d (g, btn, 20, juce::Colour (0xff163a40), juce::Colour (0xff0d2328));
        g.setColour (cyan); g.drawRoundedRectangle (btn.reduced (0.5f), 20, 1);
        txt (g, U ("Igualado  \xc2\xb7  quitar"), btn.withTrimmedLeft (28), 14, cyan, juce::Justification::centred, true);
        check (g, { btn.getCentreX() - 64, btn.getCentreY() }, 5, cyan);
        hit (btn, [this] { s.unmatch(); });
    }
    else
    {
        primary (g, btn, proc.isBusy() ? "Midiendo..." : "Igualar");
        hit (btn, [this] { if (s.getNumTracks() > 0) proc.remeasure (true); });
    }
}

void MainView::paintRing (juce::Graphics& g, juce::Point<float> c, float innerR, const std::vector<float>* ov, double progress,
                          juce::Colour lit, juce::Colour unlit, int bars, float maxLen)
{
    for (int k = 0; k < bars; ++k)
    {
        float v;
        if (ov != nullptr && ! ov->empty() && ! s.hideWaveform)
        {
            const size_t idx = (size_t) juce::jlimit (0, (int) ov->size() - 1, (int) ((double) k / bars * (double) ov->size()));
            v = (*ov)[idx];
        }
        else v = 0.35f + 0.25f * std::abs (std::sin ((float) k * 0.7f + spin * 0.2f));
        const float len = 8.0f + v * maxLen;
        const float ang = juce::MathConstants<float>::twoPi * (float) k / (float) bars - juce::MathConstants<float>::halfPi;
        const float x0 = c.x + std::cos (ang) * (innerR + 4), y0 = c.y + std::sin (ang) * (innerR + 4);
        const float x1 = c.x + std::cos (ang) * (innerR + 4 + len), y1 = c.y + std::sin (ang) * (innerR + 4 + len);
        g.setColour ((double) k / bars <= progress ? lit : unlit);
        g.drawLine (x0, y0, x1, y1, 3.0f);
    }
}

void MainView::paintStage (juce::Graphics& g, R r)
{
    const auto c = r.getCentre();
    const int n = s.getNumTracks();
    if (n == 0)
    {
        R circle (c.x - 120, c.y - 120, 240, 240);
        g.setColour (panel.withAlpha (0.6f)); g.fillEllipse (circle);
        juce::Path p; p.addEllipse (circle);
        juce::Path dashed; const float d[] = { 6.0f, 6.0f };
        juce::PathStrokeType (1.2f).createDashedStroke (dashed, p, d, 2);
        g.setColour (selEdge); g.fillPath (dashed);
        txt (g, proc.isBusy() ? "Cargando..." : juce::String (juce::CharPointer_UTF8 ("A\xc3\xb1" "adir versiones")), circle.withTrimmedTop (80).withHeight (30), 18, cyan, juce::Justification::centred, true);
        txt (g, U ("o arrastra los archivos aqu\xc3\xad"), circle.withTrimmedTop (112).withHeight (20), 12, muted, juce::Justification::centred);
        txt (g, U ("WAV \xc2\xb7 AIFF \xc2\xb7 FLAC \xc2\xb7 MP3"), circle.withTrimmedTop (134).withHeight (20), 11, faint, juce::Justification::centred);
        hit (circle, [this] { openAddFiles(); });
        return;
    }
    auto tr = s.getTrack (s.getCurrentTrack());
    const double rs = s.getRegionStart(), re = s.getRegionEnd();
    const double prog = re > rs ? (s.getPosition() - rs) / (re - rs) : 0.0;
    paintRing (g, c, 88, tr ? &tr->overview : nullptr, prog, cyan, teal2);
    R inner (c.x - 88, c.y - 88, 176, 176);
    sphere (g, inner, juce::Colour (0xff1c3a44), juce::Colour (0xff081216), juce::Colour (0xff23414b));
    spaced (g, juce::String (juce::CharPointer_UTF8 ("VERSI\xc3\x93N")), R (inner.getX(), inner.getY() + 30, inner.getWidth(), 14), Fonts::get().ui (10), 3.0f, muted, juce::Justification::centred);
    const int pos = s.positionOf (s.getCurrentTrack());
    g.setColour (cyan); g.setFont (Fonts::get().number (84));
    g.drawText (Session::letterFor (juce::jmax (0, pos)), R (inner.getX(), inner.getY() + 42, inner.getWidth(), 86), juce::Justification::centred);
    txt (g, fmtTime (s.getPosition()) + (s.keepPosition.load() ? ub::tr (" \xc2\xb7 misma posici\xc3\xb3n") : juce::String()),
         R (inner.getX(), inner.getY() + 128, inner.getWidth(), 18), 11, muted, juce::Justification::centred);
    hit (inner, [this] { togglePlay(); });
    if (! s.isPlaying()) txt (g, U ("en pausa \xc2\xb7 toca para escuchar"), R (c.x - 150, inner.getBottom() + 58, 300, 16), 11, faint, juce::Justification::centred);

    for (int sgn : { -1, 1 })
    {
        R b (c.x + sgn * 190 - 23, c.y - 23, 46, 46);
        glossyCircle (g, b, false);
        chevron (g, b.getCentre(), 6, sgn > 0, soft);
        hit (b, [this, sgn] { step (sgn); });
    }
}

void MainView::paintChoiceCard (juce::Graphics& g, R r)
{
    card (g, r);
    auto in = r.reduced (20, 18);
    label (g, juce::String (juce::CharPointer_UTF8 ("TU ELECCI\xc3\x93N")), in.removeFromTop (16));
    in.removeFromTop (10);
    const int cur = s.getCurrentTrack();
    auto tr = s.getTrack (cur);
    const juce::String L = Session::letterFor (juce::jmax (0, s.positionOf (cur)));
    txt (g, ub::tr ("Califica la versi\xc3\xb3n ") + L, in.removeFromTop (20), 13, soft);
    in.removeFromTop (10);
    {
        auto row = in.removeFromTop (40);
        for (int i = 1; i <= 5; ++i)
        {
            R b (row.getX() + (float) (i - 1) * 46, row.getY(), 40, 40);
            const bool on = tr && i <= tr->stars;
            if (on) key3d (g, b, 10, juce::Colour (0xff1b4a50), juce::Colour (0xff0f2b30)); else key3d (g, b, 10);
            starShape (g, b.getCentre(), 9, true, on ? cyan : juce::Colour (0xff3a4a55));
            hit (b, [this, cur, i] { auto t = s.getTrack (cur); s.setStars (cur, (t && t->stars == i) ? i - 1 : i); });
        }
    }
    in.removeFromTop (12);
    {
        auto b = in.removeFromTop (38);
        const bool fav = s.favourite == cur && cur >= 0;
        if (fav) { key3d (g, b, 19, juce::Colour (0xff163a40), juce::Colour (0xff0d2328)); g.setColour (cyan); g.drawRoundedRectangle (b.reduced (0.5f), 19, 1); }
        else key3d (g, b, 19);
        heart (g, { b.getCentreX() - 62, b.getCentreY() }, 6, fav, fav ? cyan : soft);
        txt (g, fav ? "Tu favorita" : "Elegir como favorita", b.withTrimmedLeft (18), 13, fav ? cyan : text, juce::Justification::centred);
        hit (b, [this, cur] { s.favourite = (s.favourite == cur ? -1 : cur); s.notify(); });
    }
    in.removeFromTop (12);
    g.setColour (border); g.fillRect (in.removeFromTop (1));
    in.removeFromTop (10);
    txt (g, "Ranking provisional (nombres ocultos)", in.removeFromTop (16), 11, dim);
    in.removeFromTop (4);
    int place = 1;
    for (int idx : ranking())
    {
        if (in.getHeight() < 22) break;
        auto row = in.removeFromTop (26);
        auto t = s.getTrack (idx);
        const juce::String nm = juce::String (place++) + ub::tr (". Versi\xc3\xb3n ") + Session::letterFor (s.positionOf (idx));
        txt (g, nm, row, 13, soft);
        if (idx == s.favourite) heart (g, { row.getX() + 100, row.getCentreY() }, 5, true, cyan);
        stars (g, R (row.getRight() - 86, row.getY(), 86, row.getHeight()), t ? t->stars : 0, juce::Colour (0xff5fa9a3), 6, 16);
    }
}

void MainView::paintFragment (juce::Graphics& g, R r)
{
    card (g, r, 14);
    auto in = r.reduced (18, 12);
    auto top = in.removeFromTop (28);
    label (g, "FRAGMENTO", top.removeFromLeft (100));
    const double L = s.getLongestLength();
    if (dragAnchor < 0.0 && (fragChip != "Personalizado" || s.isFullSong()))
    {
        const double len = s.getRegionEnd() - s.getRegionStart();
        fragChip = s.isFullSong() ? "Completa" : std::abs (len - 60) < 0.5 ? "1:00" : std::abs (len - 90) < 0.5 ? "1:30" : std::abs (len - 120) < 0.5 ? "2:00" : "Personalizado";
    }
    struct Chip { const char* label; double len; };
    const Chip chips[] = { { "Completa", 0 }, { "1:00", 60 }, { "1:30", 90 }, { "2:00", 120 }, { "Personalizado", -1 } };
    float x = top.getX();
    for (auto& ch : chips)
    {
        const juce::String name = ch.label;
        const float w = name.length() > 8 ? 112.0f : (name == "Completa" ? 82.0f : 52.0f);
        R b (x, top.getY(), w, 28);
        const double len = ch.len;
        // 1.0.3: si la cancion dura menos que el tramo (p. ej. 43 s y "1:00"), el boton queda apagado
        const bool tooLong = len > 0 && L > 0 && L < len - 0.5;
        if (tooLong) { g.setColour (juce::Colour (0xff0d141a)); g.fillRoundedRectangle (b, 14); g.setColour (border); g.drawRoundedRectangle (b.reduced (0.5f), 14, 1); txt (g, name, b, 12, faint.withAlpha (0.5f), juce::Justification::centred); x += w + 8; continue; }
        if (fragChip == name) pill (g, b, name, true, 12, true); else { key3d (g, b, 14); txt (g, name, b, 12, muted, juce::Justification::centred); }
        hit (b, [this, len, name, L]
        {
            fragChip = name;
            if (len == 0) s.setRegion (0, 0, false);
            else if (len > 0)
            {
                double st = s.isFullSong() ? (L > len + 30 ? std::floor (L * 0.3) : 0.0) : s.getRegionStart();
                if (st + len > L) st = juce::jmax (0.0, L - len);
                s.setRegion (st, st + len, false);
            }
            else if (s.isFullSong()) s.setRegion (L * 0.25, L * 0.25 + juce::jmin (60.0, L * 0.5), false);
            proc.remeasure (s.isMatched());
        });
        x += w + 8;
    }
    const juce::String range = s.isFullSong() ? (ub::tr ("Toda la canci\xc3\xb3n \xc2\xb7 0:00 \xe2\x80\x93 ") + fmtTime (L))
                                              : (ub::tr ("Desde ") + fmtTime (s.getRegionStart()) + ub::tr (" hasta ") + fmtTime (s.getRegionEnd()));
    txt (g, range, top, 12, soft, juce::Justification::centredRight);

    in.removeFromTop (8);
    auto wave = in.removeFromTop (42);
    well3d (g, wave.expanded (6, 3), 8);
    auto tr = s.getTrack (s.getCurrentTrack());
    const int bars = 140;
    const float bw = wave.getWidth() / (float) bars;
    const double rs = s.getRegionStart(), re = s.getRegionEnd();
    for (int k = 0; k < bars; ++k)
    {
        float v = 0.3f;
        if (tr && ! tr->overview.empty() && ! s.hideWaveform)
        {
            const double t0 = (double) k / bars * L;
            const double frac = tr->lengthSec > 0 ? t0 / tr->lengthSec : 1.0;
            v = frac < 1.0 ? tr->overview[(size_t) juce::jlimit (0, (int) tr->overview.size() - 1, (int) (frac * tr->overview.size()))] : 0.0f;
        }
        const double t = ((double) k + 0.5) / bars * L;
        const bool inR = L <= 0 || (t >= rs && t <= re);
        const float h = 5 + v * 32;
        g.setColour (inR ? cyan : teal2);
        g.fillRoundedRectangle (wave.getX() + k * bw + 0.5f, wave.getCentreY() - h * 0.5f, juce::jmax (1.0f, bw - 2.0f), h, 1.0f);
    }
    if (L <= 0) return;
    auto toX = [wave, L] (double t) { return wave.getX() + (float) (t / L) * wave.getWidth(); };
    auto toT = [wave, L] (float px) { return juce::jlimit (0.0, L, (double) ((px - wave.getX()) / wave.getWidth()) * L); };

    // clic en la onda: ir a ese punto. Con "Personalizado", arrastrar sobre la onda marca un fragmento nuevo.
    dragHit (wave, [this, toT] (float px, float, bool start)
             {
                 const double t = toT (px);
                 if (fragChip != "Personalizado") { if (start) s.seek (t); return; }
                 if (start) { dragAnchor = t; return; }
                 if (dragAnchor >= 0.0 && std::abs (t - dragAnchor) > 1.0)
                     s.setRegion (juce::jmin (t, dragAnchor), juce::jmax (t, dragAnchor), false);
             },
             [this]
             {
                 if (dragAnchor >= 0.0 && fragChip == "Personalizado")
                 {
                     const double startT = dragAnchor;
                     dragAnchor = -1.0;
                     if (std::abs (s.getRegionStart() - startT) < 0.01 || std::abs (s.getRegionEnd() - startT) < 0.01) proc.remeasure (s.isMatched());
                     else s.seek (startT);   // fue un clic: ir a ese punto
                 }
                 dragAnchor = -1.0;
             });

    if (! s.isFullSong())
    {
        R reg (toX (rs), wave.getY() - 6, toX (re) - toX (rs), wave.getHeight() + 12);
        g.setColour (cyan.withAlpha (0.08f)); g.fillRoundedRectangle (reg, 4);
        // bordes arrastrables con agarradera
        for (int edge = 0; edge < 2; ++edge)
        {
            const float ex = edge == 0 ? reg.getX() : reg.getRight();
            g.setColour (cyan); g.fillRect (ex - 1.0f, reg.getY(), 2.0f, reg.getHeight());
            R grip (ex - 6, reg.getCentreY() - 11, 12, 22);
            key3d (g, grip, 4, juce::Colour (0xff2fd4c8), juce::Colour (0xff1a8f88));
            g.setColour (juce::Colour (0xff06121a)); g.fillRect (ex - 0.5f, grip.getY() + 6, 1.0f, 10.0f);
            dragHit (R (ex - 10, reg.getY(), 20, reg.getHeight()),
                     [this, edge, toT] (float px, float, bool)
                     {
                         fragChip = "Personalizado";
                         const double t = toT (px);
                         if (edge == 0) s.setRegion (juce::jmin (t, s.getRegionEnd() - 2.0), s.getRegionEnd(), false);
                         else s.setRegion (s.getRegionStart(), juce::jmax (t, s.getRegionStart() + 2.0), false);
                     },
                     [this] { proc.remeasure (s.isMatched()); });
        }
    }
    const float px = toX (s.getPosition());
    g.setColour (bright); g.fillRect (px - 1, wave.getY() - 6, 2.0f, wave.getHeight() + 12);
    if (fragChip == "Personalizado")
        txt (g, "Arrastra los bordes o marca el tramo sobre la onda", R (r.getX(), r.getBottom() - 2, r.getWidth() - 18, 0).withHeight (1), 10, faint, juce::Justification::centredRight);
}

void MainView::paintTable (juce::Graphics& g, R r)
{
    card (g, r, 14);
    auto in = r;
    // tira superior
    {
        auto strip = in.removeFromTop (38).reduced (16, 0);
        const juce::String note = s.meter == MeterMode::lufs ? "Niveles en LUFS integrado"
                                  : s.cal == RmsCal::samply ? U ("Niveles en RMS \xc2\xb7 regla Samply") : U ("Niveles en RMS \xc2\xb7 AES17 +3 dB (Peace Monitor)");
        txt (g, note, strip, 11, dim);
        R b (strip.getRight() - 160, strip.getCentreY() - 13, 112, 26), add (strip.getRight() - 40, strip.getCentreY() - 13, 40, 26);
        R nm (b.getX() - 8 - 122, b.getY(), 122, 26);
        // 1.0.4: con los nombres a la vista (Ver nombres o despues de Revelar) el boton siempre sirve para volver a ocultarlos
        if (s.peekNames || s.revealed) { key3d (g, nm, 13, juce::Colour (0xff163a40), juce::Colour (0xff0d2328)); g.setColour (cyan); g.drawRoundedRectangle (nm.reduced (0.5f), 13, 1); txt (g, "Ocultar nombres", nm, 11, cyan, juce::Justification::centred); }
        else ghost (g, nm, "Ver nombres", 11, soft);
        hit (nm, [this] { if (s.revealed || s.peekNames) { s.revealed = false; s.peekNames = false; } else s.peekNames = true; });
        ghost (g, b, s.hideLevels ? "Mostrar niveles" : "Ocultar niveles", 11, soft);
        hit (b, [this] { s.hideLevels = ! s.hideLevels; });
        ghost (g, add, "+", 16, cyan);
        hit (add, [this] { openAddFiles(); });
        g.setColour (border); g.fillRect (r.getX(), strip.getBottom(), r.getWidth(), 1.0f);
    }
    const bool lufs = s.meter == MeterMode::lufs;
    // columnas
    const float x0 = r.getX() + 16;
    const float cNum = x0, cPlay = x0 + 40, cChip = x0 + 84, cFile = x0 + 260;
    const float right = r.getRight() - 16;
    const float cX = right - 24, cStars = cX - 108, cDyn = cStars - 128, cFin = cDyn - 112, cAdj = cFin - 92, cOrig = cAdj - 100;
    {
        auto head = in.removeFromTop (34);
        auto lab = [&] (const juce::String& t, float x, float w) { label (g, t, R (x, head.getY(), w, head.getHeight()), dim); };
        lab ("#", cNum, 30); lab (juce::String (juce::CharPointer_UTF8 ("VERSI\xc3\x93N")), cChip, 150); lab ("ARCHIVO", cFile, 200);
        lab (lufs ? "LUFS ORIG." : "RMS ORIG.", cOrig, 100); lab ("AJUSTE", cAdj, 90); lab (lufs ? "LUFS FINAL" : "RMS FINAL", cFin, 110);
        lab (juce::String (juce::CharPointer_UTF8 ("DIN\xc3\x81MICA")), cDyn, 120); lab ("NOTA", cStars, 100);
        g.setColour (border); g.fillRect (r.getX(), head.getBottom(), r.getWidth(), 1.0f);
    }
    const auto o = s.getOrder();
    const int rowH = 47;
    const int visible = juce::jmax (1, (int) (in.getHeight() / rowH));
    tableScroll = juce::jlimit (0, juce::jmax (0, (int) o.size() - visible), tableScroll);
    if (o.empty())
    {
        txt (g, juce::String (juce::CharPointer_UTF8 ("Sin versiones todav\xc3\xad" "a: pulsa + o arrastra tus archivos (hasta 16)")), in, 13, faint, juce::Justification::centred);
        return;
    }
    const double lo = s.lowestLevel();
    const bool matched = s.isMatched();
    for (int p = tableScroll; p < (int) o.size() && p < tableScroll + visible; ++p)
    {
        const int idx = o[(size_t) p];
        auto t = s.getTrack (idx);
        if (! t) continue;
        auto row = in.removeFromTop ((float) rowH);
        const bool on = idx == s.getCurrentTrack();
        if (on) { g.setColour (selRow); g.fillRect (row); g.setColour (cyan); g.fillRect (row.getX(), row.getY(), 3.0f, row.getHeight()); }
        else if (p % 2) { g.setColour (panelAlt); g.fillRect (row); }
        g.setColour (rowLine); g.fillRect (row.getX(), row.getBottom() - 1, row.getWidth(), 1.0f);
        const float cy = row.getCentreY();
        txt (g, juce::String (p + 1).paddedLeft ('0', 2), R (cNum, row.getY(), 30, row.getHeight()), 13, faint);
        R pb (cPlay, cy - 15, 30, 30);
        glossyCircle (g, pb, on);
        playIcon (g, pb, on ? juce::Colour (0xff06121a) : cyan, false);
        hit (pb, [this, idx] { s.selectTrack (idx); if (! s.isPlaying()) s.play(); });
        R chip (cChip, cy - 17, 160, 34);
        key3d (g, chip, 7);
        g.setColour (trackColour (p)); g.fillRect (chip.getX(), chip.getY() + 1, 3.0f, chip.getHeight() - 2);
        g.fillEllipse (chip.getX() + 14, cy - 4.5f, 9, 9);
        txt (g, ub::tr ("Versi\xc3\xb3n ") + Session::letterFor (p), chip.withTrimmedLeft (32), 14, text);
        hit (chip, [this, idx] { s.selectTrack (idx); });
        const R fileR (cFile, row.getY(), cOrig - cFile - 10, row.getHeight());
        if (s.revealed || s.peekNames) txt (g, t->name, fileR, 13, s.revealed ? soft : cyan);
        else
        {
            spaced (g, juce::String (juce::CharPointer_UTF8 ("\xe2\x80\xa2\xe2\x80\xa2\xe2\x80\xa2\xe2\x80\xa2\xe2\x80\xa2\xe2\x80\xa2\xe2\x80\xa2\xe2\x80\xa2\xe2\x80\xa2\xe2\x80\xa2")), fileR, Fonts::get().ui (14), 3.0f, faint);
            txt (g, "oculto", fileR.withTrimmedLeft (118), 12, faint);
        }
        const double lv = s.levelOf (t->meas);
        const double gdb = matched ? t->gainDb.load() : 0.0;
        if (s.hideLevels)
        {
            txt (g, "oculto", R (cOrig, row.getY(), 100, row.getHeight()), 13, faint);
            txt (g, "oculto", R (cAdj, row.getY(), 90, row.getHeight()), 13, faint);
        }
        else
        {
            txt (g, fmtDb (lv), R (cOrig, row.getY(), 100, row.getHeight()), 14, soft);
            txt (g, std::abs (gdb) < 0.05 ? juce::String ("0.0 dB") : fmtDb (gdb) + " dB", R (cAdj, row.getY(), 90, row.getHeight()), 14, soft);
        }
        const double fin = matched ? lo : lv;
        txt (g, fmtDb (fin), R (cFin, row.getY(), 60, row.getHeight()), 14, matched ? cyan : muted);
        if (matched) check (g, { cFin + 58, cy }, 4.5f, cyan);
        txt (g, "Conservada", R (cDyn, row.getY(), 90, row.getHeight()), 13, green);
        check (g, { cDyn + 84, cy }, 4.5f, green);
        R starR (cStars, row.getY(), 100, row.getHeight());
        stars (g, starR, t->stars, on ? cyan : star, 6.5f, 17);
        for (int k = 1; k <= 5; ++k)
            hit (R (cStars + (float) (k - 1) * 17, cy - 10, 17, 20), [this, idx, k] { auto tt = s.getTrack (idx); s.setStars (idx, (tt && tt->stars == k) ? k - 1 : k); });
        R xb (cX, cy - 10, 20, 20);
        cross (g, xb.getCentre(), 4.5f, dim);
        hit (xb, [this, idx] { s.removeTrack (idx); });
    }
    if ((int) o.size() > visible)
        txt (g, juce::String (tableScroll + 1) + "-" + juce::String (juce::jmin ((int) o.size(), tableScroll + visible)) + ub::tr (" de ") + juce::String ((int) o.size()) + ub::tr ("  (rueda del rat\xc3\xb3n)"),
             R (r.getX(), r.getBottom() - 4, r.getWidth() - 20, 0).withHeight (1), 10, faint, juce::Justification::centredRight);
}

void MainView::paintDock (juce::Graphics& g)
{
    const float w = 640, h = 52;
    R dock ((W - w) * 0.5f, H - 88, w, h);
    key3d (g, dock, h * 0.5f, juce::Colour (0xff15202a), juce::Colour (0xff0c1319));
    R play (dock.getX() + 6, dock.getY() + 5, 42, 42);
    glossyCircle (g, play, true);
    playIcon (g, play, juce::Colour (0xff06121a), s.isPlaying());
    hit (play, [this] { togglePlay(); });
    R keep (play.getRight() + 10, dock.getY(), 250, h);
    txt (g, s.keepPosition.load() ? juce::String (juce::CharPointer_UTF8 ("Al cambiar: misma posici\xc3\xb3n")) : juce::String ("Al cambiar: inicio del fragmento"), keep, 12, soft);
    if (s.keepPosition.load()) check (g, { keep.getX() + 152, keep.getCentreY() }, 4.5f, cyan);
    hit (keep, [this] { s.keepPosition = ! s.keepPosition.load(); });
    g.setColour (line); g.fillRect (keep.getRight(), dock.getY() + 15, 1.0f, 26.0f);
    R abxB (keep.getRight() + 10, dock.getY() + 6, 110, 40);
    txt (g, "Prueba ABX", abxB, 13, soft, juce::Justification::centred);
    hit (abxB, [this] { setPage (Page::abx); });
    R rev (dock.getRight() - 6 - 168, dock.getY() + 6, 168, 40);
    primary (g, rev, "Revelar nombres");
    hit (rev, [this] { s.revealed = true; setPage (Page::results); });
}

// ============================================================================ En vivo
void MainView::paintLive (juce::Graphics& g)
{
    paintHeader (g, false);
    auto& hub = LiveHub::get();
    const int n = hub.countUsed();
    // izquierda: sesion conectada
    {
        R r (28, 84, 270, 330); card (g, r);
        auto in = r.reduced (20, 18);
        label (g, juce::String (juce::CharPointer_UTF8 ("SESI\xc3\x93N CONECTADA")), in.removeFromTop (16));
        in.removeFromTop (8);
        auto num = in.removeFromTop (48);
        g.setColour (text); g.setFont (Fonts::get().number (44)); g.drawText (juce::String (n), num, juce::Justification::centredLeft);
        txt (g, n == 1 ? "instancia" : "instancias", num.withTrimmedLeft (n >= 10 ? 52 : 30).withTrimmedTop (14), 15, cyan);
        txt (g, "Enlazadas dentro del DAW", in.removeFromTop (18), 12, cyan);
        in.removeFromTop (8); g.setColour (border); g.fillRect (in.removeFromTop (1)); in.removeFromTop (8);
        auto row = [&] (const juce::String& a, const juce::String& b)
        {
            auto rr = in.removeFromTop (24);
            txt (g, a, rr, 13, dim); txt (g, b, rr, 13, text, juce::Justification::centredRight);
        };
        row ("Frecuencia", juce::String (proc.getSampleRateSafe() / 1000.0, 1) + " kHz");
        row ("Cambio", juce::String ("Crossfade ") + juce::String ((int) s.crossfadeMs.load()) + " ms");
        row ("Silencio inactivas", juce::String (juce::CharPointer_UTF8 ("S\xc3\xad")));
        row (U ("Igualaci\xc3\xb3n"), "Ganancia fija");
        txt (g, "Pon Unity Blind al final de cada pista o bus que quieras comparar.", R (r.getX() + 20, r.getBottom() - 54, r.getWidth() - 40, 40), 11, faint);
    }
    // centro: escenario
    {
        const juce::Point<float> c (650, 250);
        const int a = hub.active.load();
        const float sh = a >= 0 ? hub.slot (a).shortDb.load() : -100.0f;
        std::vector<float> fake;
        for (int k = 0; k < 72; ++k) fake.push_back (juce::jlimit (0.05f, 1.0f, (sh + 40.0f) / 40.0f * (0.6f + 0.4f * std::abs (std::sin (k * 0.9f + spin)))));
        paintRing (g, c, 88, &fake, 1.0, cyan, teal2);
        R inner (c.x - 88, c.y - 88, 176, 176);
        sphere (g, inner, juce::Colour (0xff1c3a44), juce::Colour (0xff081216), juce::Colour (0xff23414b));
        spaced (g, juce::String (juce::CharPointer_UTF8 ("\xe2\x97\x8f EN VIVO")), R (inner.getX(), inner.getY() + 30, inner.getWidth(), 14), Fonts::get().ui (10), 3.0f, juce::Colour (0xffff8a8e), juce::Justification::centred);
        g.setColour (cyan); g.setFont (Fonts::get().number (84));
        g.drawText (a >= 0 ? Session::letterFor (hub.slot (a).letter.load()) : "-", R (inner.getX(), inner.getY() + 42, inner.getWidth(), 86), juce::Justification::centred);
        txt (g, fmtDb (sh) + " RMS-S", R (inner.getX(), inner.getY() + 128, inner.getWidth(), 18), 11, muted, juce::Justification::centred);
        for (int sgn : { -1, 1 })
        {
            R b (c.x + sgn * 190 - 23, c.y - 23, 46, 46);
            g.setColour (panel); g.fillEllipse (b); g.setColour (line); g.drawEllipse (b, 1);
            chevron (g, b.getCentre(), 6, sgn > 0, soft);
            hit (b, [this, sgn] { step (sgn); });
        }
    }
    // derecha: igualacion en vivo
    {
        R r (1002, 84, 270, 330); card (g, r);
        auto in = r.reduced (20, 18);
        label (g, juce::String (juce::CharPointer_UTF8 ("IGUALACI\xc3\x93N EN VIVO")), in.removeFromTop (16));
        in.removeFromTop (10);
        auto seg = in.removeFromTop (32);
        g.setColour (well); g.fillRoundedRectangle (seg, 16); g.setColour (line); g.drawRoundedRectangle (seg.reduced (0.5f), 16, 1);
        auto a = seg.reduced (3).removeFromLeft ((seg.getWidth() - 6) * 0.5f), b = seg.reduced (3).removeFromRight ((seg.getWidth() - 6) * 0.5f);
        pill (g, a, "Mientras suena", ! hub.windowMode.load()); pill (g, b, "Ventana 10 s", hub.windowMode.load());
        hit (a, [] { LiveHub::get().windowMode = false; LiveHub::get().restartMeasure(); });
        hit (b, [] { LiveHub::get().windowMode = true; LiveHub::get().restartMeasure(); });
        in.removeFromTop (10);
        int measured = 0; for (int i = 0; i < LiveHub::kSlots; ++i) if (hub.slot (i).used && hub.slot (i).levelDb.load() > -99.0f) ++measured;
        txt (g, juce::String (measured) + ub::tr (" de ") + juce::String (n) + ub::tr (" medidas"), in.removeFromTop (18), 12, soft);
        auto bar = in.removeFromTop (6);
        g.setColour (juce::Colour (0xff16252f)); g.fillRoundedRectangle (bar, 3);
        g.setGradientFill (brandGradient (bar)); g.fillRoundedRectangle (bar.withWidth (n > 0 ? bar.getWidth() * (float) measured / (float) n : 0.0f), 3);
        in.removeFromTop (12);
        auto fr = in.removeFromTop (24);
        txt (g, "Congelar ganancias", fr, 13, text);
        R tg (fr.getRight() - 40, fr.getCentreY() - 11, 40, 22);
        const bool fz = hub.frozen.load();
        g.setColour (fz ? cyan : line); g.fillRoundedRectangle (tg, 11);
        g.setColour (fz ? juce::Colour (0xff06121a) : muted); g.fillEllipse (fz ? tg.getRight() - 19 : tg.getX() + 3, tg.getY() + 3, 16, 16);
        hit (fr, [] { auto& h = LiveHub::get(); h.setFrozen (! h.frozen.load()); });
        txt (g, U ("Al congelar, la ganancia deja de moverse aunque cambie la m\xc3\xbasica."), in.removeFromTop (34), 11, faint);
        R mb (r.getX() + 20, r.getBottom() - 18 - 38, r.getWidth() - 40, 38);
        g.setColour (cyan.withAlpha (0.06f)); g.fillRoundedRectangle (mb, 19); g.setColour (selEdge); g.drawRoundedRectangle (mb.reduced (0.5f), 19, 1);
        txt (g, "Medir de nuevo", mb, 13, cyan, juce::Justification::centred);
        hit (mb, [] { LiveHub::get().restartMeasure(); });
    }
    // tabla de instancias
    {
        R r (28, 432, 1244, 356); card (g, r, 14);
        auto in = r;
        auto head = in.removeFromTop (40);
        const float x0 = r.getX() + 16;
        auto lab = [&] (const juce::String& t, float x) { label (g, t, R (x, head.getY(), 200, head.getHeight()), dim); };
        lab ("#", x0); lab ("INSTANCIA", x0 + 84); lab ("PISTA EN EL DAW", x0 + 280); lab ("RMS-S", x0 + 640); lab ("RMS MEDIDO", x0 + 760); lab ("GANANCIA", x0 + 900); lab ("NOTA", x0 + 1040);
        g.setColour (border); g.fillRect (r.getX(), head.getBottom(), r.getWidth(), 1.0f);
        if (n == 0) txt (g, "Abre Unity Blind en el modo En vivo en cada pista o bus a comparar.", in, 13, faint, juce::Justification::centred);
        for (int p = 0; p < n && in.getHeight() >= 40; ++p)
        {
            const int sl = hub.slotAtLetter (p);
            if (sl < 0) continue;
            auto& st = hub.slot (sl);
            auto row = in.removeFromTop (46.0f);
            const bool on = hub.active.load() == sl;
            if (on) { g.setColour (selRow); g.fillRect (row); g.setColour (cyan); g.fillRect (row.getX(), row.getY(), 3.0f, row.getHeight()); }
            g.setColour (rowLine); g.fillRect (row.getX(), row.getBottom() - 1, row.getWidth(), 1.0f);
            const float cy = row.getCentreY();
            txt (g, juce::String (p + 1).paddedLeft ('0', 2), R (x0, row.getY(), 30, row.getHeight()), 13, faint);
            R pb (x0 + 40, cy - 15, 30, 30);
            g.setColour (on ? cyan : juce::Colour (0xff16222c)); g.fillEllipse (pb);
            playIcon (g, pb, on ? juce::Colour (0xff06121a) : cyan, false);
            hit (pb, [sl] { LiveHub::get().active = sl; });
            R chip (x0 + 84, cy - 17, 170, 34);
            g.setColour (well); g.fillRoundedRectangle (chip, 7); g.setColour (line); g.drawRoundedRectangle (chip.reduced (0.5f), 7, 1);
            g.setColour (trackColour (p)); g.fillRect (chip.getX(), chip.getY() + 1, 3.0f, chip.getHeight() - 2); g.fillEllipse (chip.getX() + 14, cy - 4.5f, 9, 9);
            txt (g, ub::tr ("Instancia ") + Session::letterFor (p), chip.withTrimmedLeft (32), 14, text);
            txt (g, "oculto", R (x0 + 280, row.getY(), 200, row.getHeight()), 12, faint);
            txt (g, fmtDb (st.shortDb.load()), R (x0 + 640, row.getY(), 100, row.getHeight()), 14, soft);
            txt (g, fmtDb (st.levelDb.load()), R (x0 + 760, row.getY(), 100, row.getHeight()), 14, soft);
            txt (g, fmtDb (hub.gainDbFor (sl)) + " dB", R (x0 + 900, row.getY(), 100, row.getHeight()), 14, cyan);
            stars (g, R (x0 + 1040, row.getY(), 100, row.getHeight()), st.stars.load(), on ? cyan : star, 6.5f, 17);
            for (int k = 1; k <= 5; ++k)
                hit (R (x0 + 1040 + (float) (k - 1) * 17, cy - 10, 17, 20), [sl, k] { auto& ss = LiveHub::get().slot (sl); ss.stars = ss.stars.load() == k ? k - 1 : k; });
        }
    }
    R dock ((W - 520) * 0.5f, H - 96, 520, 52);
    key3d (g, dock, 26, juce::Colour (0xff15202a), juce::Colour (0xff0c1319));
    txt (g, juce::String (juce::CharPointer_UTF8 ("El DAW controla la reproducci\xc3\xb3n \xc2\xb7 teclas 1\xe2\x80\x93" "9 para cambiar")), dock.reduced (24, 0), 13, soft, juce::Justification::centred);
    paintFooter (g);
}

// ============================================================================ Prueba ABX
void MainView::paintAbx (juce::Graphics& g)
{
    paintHeader (g, false);
    auto& x = s.abx;
    const auto o = s.getOrder();
    auto letterOf = [this] (int idx) { return idx >= 0 ? Session::letterFor (s.positionOf (idx)) : juce::String ("-"); };
    // configuracion
    {
        R r (28, 84, 270, H - 250); card (g, r);
        auto in = r.reduced (20, 18);
        label (g, juce::String (juce::CharPointer_UTF8 ("CONFIGURACI\xc3\x93N")), in.removeFromTop (16));
        in.removeFromTop (12);
        txt (g, "Comparar estas dos versiones de la tabla", in.removeFromTop (18), 12, dim);
        auto row = in.removeFromTop (40);
        for (int k = 0; k < 2; ++k)
        {
            R chip (row.getX() + k * 124.0f, row.getY(), 106, 40);
            const int idx = k == 0 ? x.a : x.b;
            const int pos = juce::jmax (0, s.positionOf (idx));
            key3d (g, chip, 8);
            g.setColour (trackColour (pos)); g.fillRect (chip.getX(), chip.getY() + 1, 3.0f, chip.getHeight() - 2);
            g.fillEllipse (chip.getX() + 12, chip.getCentreY() - 4.5f, 9, 9);
            txt (g, ub::tr ("Versi\xc3\xb3n ") + letterOf (idx), chip.withTrimmedLeft (28).withTrimmedRight (16), 13, text);
            {
                juce::Path pth; const float cx = chip.getRight() - 12, cy = chip.getCentreY();
                pth.startNewSubPath (cx - 3.5f, cy - 2); pth.lineTo (cx, cy + 2); pth.lineTo (cx + 3.5f, cy - 2);
                g.setColour (muted); g.strokePath (pth, juce::PathStrokeType (1.5f));
            }
            hit (chip, [this, k, o, chip]
            {
                if (o.size() < 2) return;
                const int other = k == 0 ? s.abx.b : s.abx.a, mine = k == 0 ? s.abx.a : s.abx.b;
                juce::StringArray items; std::vector<int> map; int sel = -1;
                for (size_t p = 0; p < o.size(); ++p)
                    if (o[p] != other)
                    {
                        if (o[p] == mine) sel = items.size();
                        items.add (ub::tr ("Versi\xc3\xb3n ") + Session::letterFor ((int) p));
                        map.push_back (o[p]);
                    }
                openDropdown (chip, items, sel, {}, [this, k, map] (int r)
                {
                    const int pick = map[(size_t) r];
                    s.startAbx (k == 0 ? pick : s.abx.a, k == 0 ? s.abx.b : pick, s.abx.trials);
                });
            });
            if (k == 0) txt (g, "vs", R (chip.getRight(), row.getY(), 18, 40), 12, dim, juce::Justification::centred);
        }
        in.removeFromTop (14);
        txt (g, "Intentos", in.removeFromTop (18), 12, dim);
        auto seg = in.removeFromTop (32);
        well3d (g, seg, 16);
        const int opts[] = { 8, 16, 25 };
        for (int k = 0; k < 3; ++k)
        {
            R b (seg.getX() + 3 + k * (seg.getWidth() - 6) / 3.0f, seg.getY() + 3, (seg.getWidth() - 6) / 3.0f, 26);
            pill (g, b, juce::String (opts[k]), x.trials == opts[k], 12, false, orange);
            const int v = opts[k];
            hit (b, [this, v] { s.abxTrialsSetting = v; if (s.abx.a >= 0) s.startAbx (s.abx.a, s.abx.b, v); });
        }
        in.removeFromTop (14);
        auto line2 = [&] (const juce::String& a, const juce::String& b) { auto rr = in.removeFromTop (26); txt (g, a, rr, 13, dim); txt (g, b, rr, 13, text, juce::Justification::centredRight); };
        line2 ("Confianza", "95 %");
        line2 ("Al cambiar", s.keepPosition.load() ? juce::String (juce::CharPointer_UTF8 ("Misma posici\xc3\xb3n")) : juce::String ("Inicio"));
        line2 ("Fragmento", s.isFullSong() ? juce::String ("Completa") : fmtTime (s.getRegionStart()) + juce::String (juce::CharPointer_UTF8 (" \xe2\x80\x93 ")) + fmtTime (s.getRegionEnd()));
        line2 (juce::String (juce::CharPointer_UTF8 ("Igualaci\xc3\xb3n")), s.isMatched() ? "Igualadas" : "Sin igualar");
        txt (g, U ("Escucha las dos versiones y la X las veces que quieras. La X es en secreto una de las dos: decide cu\xc3\xa1l es. El marcador se muestra al terminar."), R (r.getX() + 20, r.getBottom() - 80, r.getWidth() - 40, 60), 11, faint);
    }
    // centro
    {
        const juce::Point<float> c (W * 0.5f, 330 + (H - (float) kH) * 0.4f);
        const int done = (int) x.results.size();
        spaced (g, x.finished() ? juce::String ("PRUEBA TERMINADA") : ub::tr ("INTENTO ") + juce::String (juce::jmin (done + 1, x.trials)) + ub::tr (" DE ") + juce::String (x.trials),
                R (W * 0.5f - 350, 110, 700, 20), Fonts::get().ui (12, true), 3.0f, muted, juce::Justification::centred);
        // los dos circulos llevan la MISMA letra y color que la tabla (por ejemplo B y D)
        const juce::String la = letterOf (x.a), lb = letterOf (x.b);
        for (int k = 0; k < 2; ++k)
        {
            R b (c.x + (k == 0 ? -250.0f : 166.0f), c.y - 42, 84, 84);
            const bool on = x.listening == k;
            const juce::Colour tc = trackColour (juce::jmax (0, s.positionOf (k == 0 ? x.a : x.b)));
            juce::Path pp; pp.addEllipse (b);
            juce::DropShadow (on ? tc.withAlpha (0.45f) : juce::Colours::black.withAlpha (0.55f), on ? 18 : 8, { 0, 3 }).drawForPath (g, pp);
            g.setGradientFill (juce::ColourGradient (on ? tc.brighter (0.2f) : juce::Colour (0xff1d2a35), b.getCentreX(), b.getY(), on ? tc.darker (0.35f) : juce::Colour (0xff0d151c), b.getCentreX(), b.getBottom(), false));
            g.fillEllipse (b);
            g.setGradientFill (juce::ColourGradient (juce::Colours::white.withAlpha (on ? 0.30f : 0.08f), 0, b.getY(), juce::Colours::white.withAlpha (0.0f), 0, b.getCentreY(), false));
            g.fillEllipse (b.reduced (10, 4).withHeight (40));
            g.setColour (on ? juce::Colours::black.withAlpha (0.25f) : tc); g.drawEllipse (b, on ? 1.0f : 1.6f);
            g.setColour (on ? juce::Colour (0xff06121a) : tc); g.setFont (Fonts::get().number (40));
            g.drawText (k == 0 ? la : lb, b, juce::Justification::centred);
            txt (g, ub::tr ("Versi\xc3\xb3n ") + (k == 0 ? la : lb), R (b.getX() - 30, b.getBottom() + 8, b.getWidth() + 60, 16), 12, muted, juce::Justification::centred);
            hit (b, [this, k] { s.abxListen (k); if (! s.isPlaying()) s.play(); });
        }
        const bool xOn = x.listening == 2;
        std::vector<float> fake; for (int k = 0; k < 60; ++k) fake.push_back (0.3f + 0.7f * std::abs (std::sin (k * 0.6f + done) * std::cos (k * 0.2f)));
        paintRing (g, c, 80, &fake, 1.0, xOn ? orange : juce::Colour (0xff3a2a1a), juce::Colour (0xff3a2a1a), 60, 30);
        R xb (c.x - 80, c.y - 80, 160, 160);
        g.setGradientFill (juce::ColourGradient (xOn ? juce::Colour (0xff3a2a1a) : panel, c.x, c.y - 25, juce::Colour (0xff140f0a), c.x, c.y + 80, true));
        g.fillEllipse (xb); g.setColour (xOn ? juce::Colour (0xff6b4426) : line); g.drawEllipse (xb, 1);
        g.setColour (orangeLt); g.setFont (Fonts::get().number (80)); g.drawText ("X", xb.withTrimmedBottom (20), juce::Justification::centred);
        spaced (g, U ("\xc2\xbf" "CU\xc3\x81L ES?"), R (xb.getX(), xb.getBottom() - 46, xb.getWidth(), 14), Fonts::get().ui (10), 3.0f, juce::Colour (0xffc9b79f), juce::Justification::centred);
        hit (xb, [this] { s.abxListen (2); if (! s.isPlaying()) s.play(); });
        txt (g, ub::tr ("Sonando: ") + (x.listening == 2 ? ub::tr ("X (es ") + la + ub::tr (" o ") + lb + ub::tr (", no se sabe)") : ub::tr ("Versi\xc3\xb3n ") + (x.listening == 0 ? la : lb)) + (s.isPlaying() ? juce::String() : ub::tr ("  (pausa)")),
             R (W * 0.5f - 350, c.y + 120, 700, 20), 13, muted, juce::Justification::centred);
        for (int k = 0; k < 2; ++k)
        {
            R b (c.x + (k == 0 ? -200.0f : 10.0f), c.y + 160, 190, 54);
            g.setColour (orange.withAlpha (0.08f)); g.fillRoundedRectangle (b, 27);
            g.setColour (orange.withAlpha (x.finished() ? 0.3f : 1.0f)); g.drawRoundedRectangle (b.reduced (0.5f), 27, 1);
            txt (g, ub::tr ("X es ") + (k == 0 ? la : lb), b, 16, orangeLt.withAlpha (x.finished() ? 0.4f : 1.0f), juce::Justification::centred, true);
            hit (b, [this, k] { s.abxAnswer (k == 0); });
        }
        txt (g, ub::tr ("Teclas: 1 = ") + la + ub::tr (" \xc2\xb7 2 = ") + lb + ub::tr (" \xc2\xb7 3 = X \xc2\xb7 \xe2\x86\x90 / \xe2\x86\x92 responder \xc2\xb7 espacio reproduce"),
             R (W * 0.5f - 350, c.y + 228, 700, 18), 11, faint, juce::Justification::centred);
    }
    // marcador
    {
        R r (W - 298, 84, 270, H - 250); card (g, r);
        auto in = r.reduced (20, 18);
        label (g, "MARCADOR", in.removeFromTop (16));
        in.removeFromTop (12);
        const bool fin = x.finished();
        const int c = x.correct(), done = (int) x.results.size();
        auto boxes = in.removeFromTop (78);
        for (int k = 0; k < 2; ++k)
        {
            R b (boxes.getX() + k * (boxes.getWidth() + 8) * 0.5f, boxes.getY(), (boxes.getWidth() - 8) * 0.5f, 78);
            g.setColour (well); g.fillRoundedRectangle (b, 12);
            g.setColour (k == 0 && fin ? juce::Colour (0xff6b4426) : line); g.drawRoundedRectangle (b.reduced (0.5f), 12, 1);
            g.setColour (k == 0 ? orangeLt : dim); g.setFont (Fonts::get().number (44));
            g.drawText (fin ? juce::String (k == 0 ? c : done - c) : juce::String ("?"), b.withTrimmedBottom (22), juce::Justification::centred);
            spaced (g, k == 0 ? "ACIERTOS" : "FALLOS", R (b.getX(), b.getBottom() - 26, b.getWidth(), 14), Fonts::get().ui (10), 2.0f, muted, juce::Justification::centred);
        }
        in.removeFromTop (12);
        auto grid = in.removeFromTop (x.trials > 16 ? 72.0f : 46.0f);
        const int cols = 8;
        const float cw = (grid.getWidth() - 4 * (cols - 1)) / cols;
        for (int k = 0; k < x.trials; ++k)
        {
            R cell (grid.getX() + (k % cols) * (cw + 4), grid.getY() + (k / cols) * 22.0f, cw, 16);
            juce::Colour col = juce::Colour (0xff121b23);
            if (k < done) col = fin ? (x.results[(size_t) k] ? orange : juce::Colour (0xff2a3640)) : juce::Colour (0xff3a4a55);
            g.setColour (col); g.fillRoundedRectangle (cell, 4);
            if (k == done && ! fin) { g.setColour (orangeLt); g.drawRoundedRectangle (cell, 4, 1); }
        }
        in.removeFromTop (10); g.setColour (border); g.fillRect (in.removeFromTop (1)); in.removeFromTop (12);
        txt (g, "Probabilidad de acertar adivinando", in.removeFromTop (18), 12, dim);
        const double pv = abxPValue (c, done);
        g.setColour (orangeLt); g.setFont (Fonts::get().number (32));
        g.drawText (fin ? juce::String (pv * 100.0, 1) + " %" : juce::String ("--"), in.removeFromTop (40), juce::Justification::centredLeft);
        juce::String verdict = fin ? (pv < 0.05 ? juce::String (juce::CharPointer_UTF8 ("S\xc3\xad oyes la diferencia con 95 % de confianza."))
                                                : juce::String ("No hay prueba de que oigas la diferencia: puede ser azar."))
                                   : juce::String ("Termina los intentos para ver el resultado.");
        txt (g, verdict, in.removeFromTop (40), 12, fin && pv < 0.05 ? orangeLt : soft);
    }
    // progreso
    {
        R r (28, H - 148, W - 56, 64); card (g, r, 14);
        label (g, "PROGRESO", R (r.getX() + 18, r.getY(), 100, r.getHeight()));
        R bar (r.getX() + 130, r.getCentreY() - 3, r.getWidth() - 484, 6);
        g.setColour (juce::Colour (0xff16252f)); g.fillRoundedRectangle (bar, 3);
        g.setGradientFill (juce::ColourGradient (orange, bar.getX(), 0, orangeLt, bar.getRight(), 0, false));
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * (float) x.results.size() / (float) juce::jmax (1, x.trials)), 3);
        txt (g, juce::String ((int) x.results.size()) + " / " + juce::String (x.trials), R (bar.getRight() + 12, r.getY(), 60, r.getHeight()), 13, soft);
        R re (r.getRight() - 18 - 150 - 10 - 100, r.getCentreY() - 20, 100, 40);
        ghost (g, re, "Reiniciar", 13, text);
        hit (re, [this] { if (s.abx.a >= 0) s.startAbx (s.abx.a, s.abx.b, s.abx.trials); });
        R vr (r.getRight() - 18 - 150, r.getCentreY() - 20, 150, 40);
        g.setGradientFill (juce::ColourGradient (orange, vr.getX(), 0, orangeLt, vr.getRight(), 0, false)); g.fillRoundedRectangle (vr, 20);
        txt (g, "Ver resultado", vr, 13, juce::Colour (0xff1a0f06), juce::Justification::centred, true);
        hit (vr, [this] { s.revealed = true; setPage (Page::results); });
    }
    paintFooter (g);
}

// ============================================================================ Ajustes
void MainView::paintSettings (juce::Graphics& g)
{
    R back (28, 26, 40, 40);
    g.setColour (panel); g.fillEllipse (back); g.setColour (line); g.drawEllipse (back, 1);
    chevron (g, back.getCentre(), 6, false, soft);
    hit (back, [this] { setPage (proc.getMode() == UnityBlindProcessor::live ? Page::live : Page::files); });
    g.setColour (text); g.setFont (Fonts::get().brandLight (26));
    g.drawText (ub::tr ("AJUSTES"), R (82, 22, 300, 30), juce::Justification::centredLeft);
    txt (g, U ("Se guardan autom\xc3\xa1ticamente"), R (82, 50, 400, 16), 11, faint);
    logo (g, { W * 0.5f, 28 }, 20);

    // 1.0.3: idioma de todo el programa (por defecto el del sistema)
    {
        R seg (W - 28 - 236, 28, 236, 36);
        label (g, "IDIOMA", R (seg.getX() - 92, seg.getY(), 84, seg.getHeight()), dim, juce::Justification::centredRight);
        key3d (g, seg, 18, juce::Colour (0xff0b1117), juce::Colour (0xff0e151c));
        R es (seg.getX() + 3, seg.getY() + 3, (seg.getWidth() - 6) * 0.5f, seg.getHeight() - 6), en (es.getRight(), es.getY(), es.getWidth(), es.getHeight());
        pill (g, es, juce::String (juce::CharPointer_UTF8 ("Espa\xc3\xb1ol")), ! isEnglish(), 12);
        pill (g, en, "English", isEnglish(), 12);
        auto setLang = [this] (Lang l)
        {
            if (currentLang() == l) return;
            currentLang() = l;
            if (auto& f = onLanguageChanged()) f (l);
            if (auto* parent = getParentComponent()) parent->repaint();
            repaint();
        };
        hit (es, [setLang] { setLang (Lang::es); });
        hit (en, [setLang] { setLang (Lang::en); });
    }

    auto toggle = [&] (juce::Rectangle<float> row, const juce::String& lab, const juce::String& hint, bool on, juce::Colour acc, std::function<void()> f)
    {
        txt (g, lab, R (row.getX(), row.getY(), row.getWidth() - 50, hint.isEmpty() ? row.getHeight() : 20), 13, text);
        if (hint.isNotEmpty()) txt (g, hint, R (row.getX(), row.getY() + 18, row.getWidth() - 50, 16), 11, faint);
        R tg (row.getRight() - 40, row.getCentreY() - 11, 40, 22);
        g.setColour (on ? acc : line); g.fillRoundedRectangle (tg, 11);
        g.setColour (on ? juce::Colour (0xff06121a) : muted); g.fillEllipse (on ? tg.getRight() - 19 : tg.getX() + 3, tg.getY() + 3, 16, 16);
        hit (row, std::move (f));
    };
    auto segment = [&] (juce::Rectangle<float> seg, juce::StringArray opts, int sel, juce::Colour acc, std::function<void (int)> f)
    {
        well3d (g, seg, seg.getHeight() * 0.5f);
        const float w = (seg.getWidth() - 6) / (float) opts.size();
        for (int k = 0; k < opts.size(); ++k)
        {
            R b (seg.getX() + 3 + k * w, seg.getY() + 3, w, seg.getHeight() - 6);
            pill (g, b, opts[k], k == sel, 12, false, acc);
            hit (b, [f, k] { f (k); });
        }
    };
    auto head = [&] (R r, const juce::String& t, juce::Colour c) { card (g, r); dot (g, { r.getX() + 24, r.getY() + 26 }, c, 4); label (g, t, R (r.getX() + 38, r.getY() + 18, 250, 16), text); return r.reduced (20, 0).withTrimmedTop (52); };

    paintAudioCard (g, R (28, 88, W - 56, 148), false);
    const float cw = (W - 56 - 32) / 3.0f;
    const float row2H = juce::jmax (262.0f, H - 638);
    {   // sonoridad
        auto in = head (R (28, 252, cw, 282), "SONORIDAD", cyan);
        txt (g, "Medir en", in.removeFromTop (18), 12, dim);
        segment (in.removeFromTop (32), { "RMS", "LUFS" }, (int) s.meter, cyan, [this] (int k) { s.meter = (MeterMode) k; if (s.isMatched()) s.match(); });
        in.removeFromTop (12);
        txt (g, juce::String (juce::CharPointer_UTF8 ("Calibraci\xc3\xb3n RMS")), in.removeFromTop (18), 12, dim);
        if (s.meter == MeterMode::rms) segment (in.removeFromTop (32), { "Samply", "AES17 +3 dB" }, (int) s.cal, cyan, [this] (int k) { s.cal = (RmsCal) k; });
        else { auto off = in.removeFromTop (32); well3d (g, off, 16); txt (g, "Solo para RMS", off, 12, juce::Colour (0xff3a4a55), juce::Justification::centred); }
        in.removeFromTop (12);
        auto rr = in.removeFromTop (24); txt (g, "Igualar a", rr, 13, text); txt (g, juce::String (juce::CharPointer_UTF8 ("La m\xc3\xa1s baja")), rr, 13, soft, juce::Justification::centredRight);
        rr = in.removeFromTop (24); txt (g, juce::String (juce::CharPointer_UTF8 ("L\xc3\xadmite / techo")), rr, 13, text); txt (g, "Ninguno", rr, 13, soft, juce::Justification::centredRight);
        rr = in.removeFromTop (24); txt (g, "Sube volumen", rr, 13, text); txt (g, "Nunca", rr, 13, soft, juce::Justification::centredRight);
        txt (g, "Ganancia fija: sin compresor ni limitador.", in.removeFromTop (30), 11, faint);
    }
    {   // reproduccion
        auto in = head (R (28 + cw + 16, 252, cw, 282), juce::String (juce::CharPointer_UTF8 ("REPRODUCCI\xc3\x93N")), blue);
        auto rr = in.removeFromTop (20);
        txt (g, "Crossfade al cambiar", rr, 12, dim);
        txt (g, juce::String ((int) s.crossfadeMs.load()) + " ms", rr, 12, text, juce::Justification::centredRight);
        auto sl = in.removeFromTop (24);
        R tr (sl.getX(), sl.getCentreY() - 2, sl.getWidth(), 4);
        g.setColour (juce::Colour (0xff16252f)); g.fillRoundedRectangle (tr, 2);
        const float f = s.crossfadeMs.load() / 50.0f;
        g.setColour (blue); g.fillRoundedRectangle (tr.withWidth (tr.getWidth() * f), 2);
        g.setColour (text); g.fillEllipse (tr.getX() + tr.getWidth() * f - 8, tr.getCentreY() - 8, 16, 16);
        dragHit (sl, [this, tr] (float px, float, bool) { s.crossfadeMs = (float) juce::roundToInt (juce::jlimit (0.0f, 1.0f, (px - tr.getX()) / tr.getWidth()) * 50.0f); });
        in.removeFromTop (14);
        txt (g, U ("Al cambiar de versi\xc3\xb3n"), in.removeFromTop (18), 12, dim);
        segment (in.removeFromTop (32), { juce::String (juce::CharPointer_UTF8 ("Misma posici\xc3\xb3n")), "Inicio del fragmento" }, s.keepPosition.load() ? 0 : 1, blue,
                 [this] (int k) { s.keepPosition = k == 0; });
        in.removeFromTop (12);
        toggle (in.removeFromTop (30), "Loop del fragmento", {}, s.loopOn.load(), blue, [this] { s.loopOn = ! s.loopOn.load(); });
        auto q = in.removeFromTop (26); txt (g, "Calidad SRC", q, 13, text); txt (g, "Premium (sinc Kaiser)", q, 13, soft, juce::Justification::centredRight);
        txt (g, U ("La conversi\xc3\xb3n solo se usa si un archivo viene en otra frecuencia que la sesi\xc3\xb3n."), in.removeFromTop (34), 11, faint);
    }
    {   // modo ciego
        auto in = head (R (28 + 2 * (cw + 16), 252, cw, 282), "MODO CIEGO", juce::Colour (0xffa98be8));
        const juce::Colour pur (0xffa98be8);
        toggle (in.removeFromTop (40), "Ocultar niveles", "RMS original y ajuste hasta revelar", s.hideLevels, pur, [this] { s.hideLevels = ! s.hideLevels; });
        in.removeFromTop (8);
        toggle (in.removeFromTop (40), "Ocultar formas de onda", U ("Evita reconocer una versi\xc3\xb3n por su forma"), s.hideWaveform, pur, [this] { s.hideWaveform = ! s.hideWaveform; });
        in.removeFromTop (8);
        auto mx = in.removeFromTop (40);
        txt (g, "Mezclar el orden", R (mx.getX(), mx.getY(), mx.getWidth(), 20), 13, text);
        txt (g, "Cambia las letras de lugar", R (mx.getX(), mx.getY() + 18, mx.getWidth(), 16), 11, faint);
        R mb (mx.getRight() - 90, mx.getCentreY() - 14, 90, 28); ghost (g, mb, "Mezclar", 12, text);
        hit (mb, [this] { s.shuffle(); showMessage ("Orden mezclado"); });
        in.removeFromTop (8);
        auto rv = in.removeFromTop (40);
        txt (g, "Volver a ocultar", R (rv.getX(), rv.getY(), rv.getWidth(), 20), 13, text);
        txt (g, "Tapa de nuevo los nombres reales", R (rv.getX(), rv.getY() + 18, rv.getWidth(), 16), 11, faint);
        R hb (rv.getRight() - 90, rv.getCentreY() - 14, 90, 28); ghost (g, hb, "Ocultar", 12, text);
        hit (hb, [this] { s.revealed = false; s.shuffle(); });
    }
    {   // pruebas
        auto in = head (R (28, 550, cw, row2H), "PRUEBAS", orange);
        txt (g, "Intentos ABX", in.removeFromTop (18), 12, dim);
        segment (in.removeFromTop (32), { "8", "16", "25" }, s.abxTrialsSetting == 8 ? 0 : s.abxTrialsSetting == 25 ? 2 : 1, orange,
                 [this] (int k) { s.abxTrialsSetting = k == 0 ? 8 : k == 2 ? 25 : 16; });
        in.removeFromTop (12);
        auto rr = in.removeFromTop (24); txt (g, "Nivel de confianza", rr, 13, text); txt (g, "95 %", rr, 13, soft, juce::Justification::centredRight);
        rr = in.removeFromTop (24); txt (g, juce::String (juce::CharPointer_UTF8 ("Calificaci\xc3\xb3n")), rr, 13, text); txt (g, "Estrellas 1-5", rr, 13, soft, juce::Justification::centredRight);
        txt (g, "La prueba ABX muestra el marcador solo al terminar, para que no te influya.", in.removeFromTop (34), 11, faint);
    }
    {   // monitoreo
        auto in = head (R (28 + cw + 16, 550, cw, row2H), "MONITOREO", juce::Colour (0xff7fbf6a));
        const juce::Colour gr (0xff7fbf6a);
        segment (in.removeFromTop (34), { juce::String (juce::CharPointer_UTF8 ("Est\xc3\xa9reo")), "Mono", "Side", "L", "R" }, s.monitor.load(), gr, [this] (int k) { s.monitor = k; });
        in.removeFromTop (14);
        toggle (in.removeFromTop (30), "Invertir polaridad", {}, s.invertPolarity.load(), gr, [this] { s.invertPolarity = ! s.invertPolarity.load(); });
        in.removeFromTop (8);
        toggle (in.removeFromTop (30), "Dim (-20 dB)", {}, s.dim.load(), gr, [this] { s.dim = ! s.dim.load(); });
        txt (g, "Solo afecta a lo que escuchas, no a las mediciones.", in.removeFromTop (30), 11, faint);
    }
    {   // salida
        auto in = head (R (28 + 2 * (cw + 16), 550, cw, row2H), "SALIDA", juce::Colour (0xffe8c25a));
        auto rr = in.removeFromTop (40);
        txt (g, "Exportar WAV igualados", R (rr.getX(), rr.getY(), rr.getWidth(), 20), 13, text);
        txt (g, "32 bits flotante, misma ganancia fija", R (rr.getX(), rr.getY() + 18, rr.getWidth(), 16), 11, faint);
        R eb (rr.getRight() - 90, rr.getCentreY() - 14, 90, 28); ghost (g, eb, "Exportar", 12, text);
        hit (eb, [this] { exportWavs(); });
        in.removeFromTop (8);
        rr = in.removeFromTop (40);
        txt (g, "Informe de resultados", R (rr.getX(), rr.getY(), rr.getWidth(), 20), 13, text);
        txt (g, "CSV (Excel, Numbers, Google Sheets)", R (rr.getX(), rr.getY() + 18, rr.getWidth(), 16), 11, faint);
        R cb (rr.getRight() - 90, rr.getCentreY() - 14, 90, 28); ghost (g, cb, "Guardar", 12, text);
        hit (cb, [this] { exportCsv(); });
        if (audioBridge != nullptr)
        {
            in.removeFromTop (8);
            rr = in.removeFromTop (40);
            txt (g, "Tutorial", R (rr.getX(), rr.getY(), rr.getWidth(), 20), 13, text);
            txt (g, U ("Recorrido por todos los botones"), R (rr.getX(), rr.getY() + 18, rr.getWidth(), 16), 11, faint);
            R tb (rr.getRight() - 90, rr.getCentreY() - 14, 90, 28); ghost (g, tb, "Ver", 12, cyan);
            hit (tb, [this] { startTour (0); });
        }
        in.removeFromTop (8);
        rr = in.removeFromTop (40);
        txt (g, "Vaciar la prueba", R (rr.getX(), rr.getY(), rr.getWidth(), 20), 13, text);
        txt (g, "Quita todas las versiones", R (rr.getX(), rr.getY() + 18, rr.getWidth(), 16), 11, faint);
        R vb (rr.getRight() - 90, rr.getCentreY() - 14, 90, 28); ghost (g, vb, "Vaciar", 12, juce::Colour (0xffff8a8e));
        hit (vb, [this] { s.clear(); });
    }
    paintFooter (g);
}

// ============================================================================ Resultados
void MainView::paintResults (juce::Graphics& g)
{
    g.setColour (text); g.setFont (Fonts::get().brandLight (26));
    g.drawText (ub::tr ("RESULTADOS"), R (28, 22, 400, 30), juce::Justification::centredLeft);
    txt (g, juce::Time::getCurrentTime().formatted ("%d/%m/%Y"), R (28, 50, 400, 16), 11, faint);
    logo (g, { W * 0.5f, 28 }, 20);
    R back (W - 28 - 180, 26, 180, 38);
    ghost (g, back, juce::String (juce::CharPointer_UTF8 ("Volver a la prueba")), 13, muted);
    hit (back, [this] { setPage (Page::files); });

    const auto rk = ranking();
    // podio
    {
        R r (28, 84, W - 370, 300); card (g, r);
        label (g, "TU RANKING A CIEGAS", R (r.getX() + 24, r.getY() + 18, 300, 16));
        const int order3[] = { 1, 0, 2 };
        const float heights[] = { 150, 110, 84 };
        for (int k = 0; k < 3; ++k)
        {
            const int place = order3[k];
            if (place >= (int) rk.size()) continue;
            const int idx = rk[(size_t) place];
            auto t = s.getTrack (idx);
            if (! t) continue;
            const float cx = r.getCentreX() + (k - 1) * 250.0f;
            R block (cx - 115, r.getBottom() - 20 - heights[place], 230, heights[place]);
            g.setGradientFill (juce::ColourGradient (place == 0 ? cyan.withAlpha (0.22f) : muted.withAlpha (0.12f), cx, block.getY(), juce::Colours::transparentBlack, cx, block.getBottom(), false));
            g.fillRoundedRectangle (block, 12);
            g.setColour (place == 0 ? selEdge : line); g.drawRoundedRectangle (block, 12, 1);
            g.setColour (place == 0 ? cyan : soft); g.setFont (Fonts::get().number (42));
            g.drawText (juce::String (place + 1), block, juce::Justification::centred);
            stars (g, R (cx - 44, block.getY() - 76, 100, 16), t->stars, place == 0 ? cyan : juce::Colour (0xff7fbf6a), 6, 18);
            txt (g, t->name, R (cx - 140, block.getY() - 56, 280, 20), 14, text, juce::Justification::centred, true);
            txt (g, ub::tr ("era la versi\xc3\xb3n ") + Session::letterFor (s.positionOf (idx)) + (idx == s.favourite ? ub::tr ("  \xc2\xb7  favorita") : juce::String()),
                 R (cx - 140, block.getY() - 34, 280, 16), 11, dim, juce::Justification::centred);
        }
        if (rk.empty()) txt (g, "Sin versiones", r, 14, faint, juce::Justification::centred);
    }
    // ABX
    {
        R r (W - 324, 84, 296, 300); card (g, r, 18, juce::Colour (0xff6b4426));
        auto in = r.reduced (20, 18);
        label (g, "PRUEBA ABX", in.removeFromTop (16));
        in.removeFromTop (8);
        auto& x = s.abx;
        if (x.results.empty()) { txt (g, "No se hizo prueba ABX.", in.removeFromTop (20), 13, soft); }
        else
        {
            auto ta = s.getTrack (x.a), tb = s.getTrack (x.b);
            txt (g, (ta ? ta->name : juce::String ("-")) + "  vs  " + (tb ? tb->name : juce::String ("-")), in.removeFromTop (20), 12, soft);
            const int c = x.correct(), n = (int) x.results.size();
            g.setColour (orangeLt); g.setFont (Fonts::get().number (52));
            g.drawText (juce::String (c) + "/" + juce::String (n), in.removeFromTop (60), juce::Justification::centredLeft);
            auto grid = in.removeFromTop (40);
            const float cw = (grid.getWidth() - 28) / 8.0f;
            for (int k = 0; k < n; ++k)
            {
                g.setColour (x.results[(size_t) k] ? orange : juce::Colour (0xff2a3640));
                g.fillRoundedRectangle (grid.getX() + (k % 8) * (cw + 4), grid.getY() + (k / 8) * 20.0f, cw, 14, 4);
            }
            const double pv = abxPValue (c, n);
            txt (g, pv < 0.05 ? juce::String (juce::CharPointer_UTF8 ("S\xc3\xad oyes la diferencia")) : juce::String ("Puede ser azar"), in.removeFromTop (20), 13, pv < 0.05 ? orangeLt : soft);
            txt (g, ub::tr ("Probabilidad de lograrlo adivinando: ") + juce::String (pv * 100.0, 1) + " %", in.removeFromTop (34), 11, dim);
        }
    }
    // tabla final
    {
        R r (28, 400, W - 56, H - 504); card (g, r, 14);
        auto in = r;
        auto head = in.removeFromTop (40);
        const float x0 = r.getX() + 16;
        const float cs = (r.getWidth() - 32) / (1244.0f - 32);   // columnas repartidas en todo el ancho
        auto cx = [x0, cs] (float off) { return x0 + off * cs; };
        const bool lufs = s.meter == MeterMode::lufs;
        auto lab = [&] (const juce::String& t, float x) { label (g, t, R (x, head.getY(), 200, head.getHeight()), dim); };
        lab ("PUESTO", x0); lab ("LETRA", x0 + 80); lab ("ARCHIVO REAL", cx (160)); lab (lufs ? "LUFS ORIG." : "RMS ORIG.", cx (620));
        lab ("AJUSTE", cx (740)); lab ("PICO", cx (840)); lab (juce::String (juce::CharPointer_UTF8 ("DIN\xc3\x81MICA")), cx (940)); lab ("NOTA", cx (1090));
        g.setColour (border); g.fillRect (r.getX(), head.getBottom(), r.getWidth(), 1.0f);
        // 1.0.3: con mas de 8 versiones la tabla se desplaza con la rueda (antes las ultimas no se veian)
        const int visibleRows = juce::jmax (1, (int) ((in.getHeight() - 12.0f) / 42.0f));
        resultsScroll = juce::jlimit (0, juce::jmax (0, (int) rk.size() - visibleRows), resultsScroll);
        if ((int) rk.size() > visibleRows)
            txt (g, juce::String (resultsScroll + 1) + "-" + juce::String (juce::jmin ((int) rk.size(), resultsScroll + visibleRows)) + ub::tr (" de ") + juce::String ((int) rk.size()) + ub::tr ("  (rueda del rat\xc3\xb3n)"),
                 R (r.getX(), r.getBottom() - 4, r.getWidth() - 20, 0).withHeight (1), 10, faint, juce::Justification::centredRight);
        int place = 1;
        for (int idx : rk)
        {
            if (place <= resultsScroll) { ++place; continue; }
            if (place > resultsScroll + visibleRows) break;
            auto t = s.getTrack (idx);
            if (! t) continue;
            auto row = in.removeFromTop (42);
            if (place == 1) { g.setColour (selRow); g.fillRect (row); g.setColour (cyan); g.fillRect (row.getX(), row.getY(), 3.0f, row.getHeight()); }
            g.setColour (rowLine); g.fillRect (row.getX(), row.getBottom() - 1, row.getWidth(), 1.0f);
            g.setColour (place == 1 ? cyan : muted); g.setFont (Fonts::get().number (20));
            g.drawText (juce::String (place), R (x0, row.getY(), 60, row.getHeight()), juce::Justification::centredLeft);
            const int pos = s.positionOf (idx);
            g.setColour (trackColour (pos)); g.fillEllipse (x0 + 80, row.getCentreY() - 4.5f, 9, 9);
            txt (g, Session::letterFor (pos), R (x0 + 96, row.getY(), 40, row.getHeight()), 14, text);
            txt (g, t->name, R (cx (160), row.getY(), 450 * cs, row.getHeight()), 14, text);
            txt (g, fmtDb (s.levelOf (t->meas)), R (cx (620), row.getY(), 100, row.getHeight()), 14, soft);
            const double gdb = s.isMatched() ? t->gainDb.load() : 0.0;
            txt (g, std::abs (gdb) < 0.05 ? juce::String ("0.0 dB") : fmtDb (gdb) + " dB", R (cx (740), row.getY(), 90, row.getHeight()), 14, soft);
            txt (g, fmtDb (t->meas.peakDb) + " dBFS", R (cx (840), row.getY(), 100, row.getHeight()), 14, soft);
            const juce::String dyn = juce::String (t->meas.dynamicDb(), 1);
            txt (g, dyn + juce::String (juce::CharPointer_UTF8 (" \xe2\x86\x92 ")) + dyn + " dB", R (cx (940), row.getY(), 140, row.getHeight()), 14, green);
            stars (g, R (cx (1090), row.getY(), 100, row.getHeight()), t->stars, juce::Colour (0xff5fa9a3), 6.5f, 17);
            ++place;
        }
    }
    R dock ((W - 600) * 0.5f, H - 92, 600, 52);
    key3d (g, dock, 26, juce::Colour (0xff15202a), juce::Colour (0xff0c1319));
    R a (dock.getX() + 12, dock.getY() + 6, 150, 40), b (a.getRight() + 4, a.getY(), 170, 40), c (dock.getRight() - 6 - 160, dock.getY() + 6, 160, 40);
    txt (g, "Exportar CSV", a, 13, soft, juce::Justification::centred); hit (a, [this] { exportCsv(); });
    txt (g, "Exportar WAV igualados", b, 13, soft, juce::Justification::centred); hit (b, [this] { exportWavs(); });
    primary (g, c, "Nueva prueba");
    hit (c, [this]
    {
        for (int i = 0; i < s.getNumTracks(); ++i) s.setStars (i, 0);
        s.forgetRestored();
        s.favourite = -1; s.abx = {}; s.revealed = false; s.shuffle();
        setPage (Page::files);
    });
    paintFooter (g);
}

// ============================================================================ lista desplegable propia
void MainView::openDropdown (R anchor, const juce::StringArray& items, int selected, const juce::String& title, std::function<void (int)> pick)
{
    if (items.isEmpty()) return;
    dropdown.open = true;
    dropdown.anchor = anchor;
    dropdown.items = items;
    dropdown.selected = selected;
    dropdown.title = title;
    dropdown.pick = std::move (pick);
    repaint();
}

void MainView::paintDropdown (juce::Graphics& g)
{
    // todo lo de atras queda bloqueado: un clic fuera cierra la lista
    hit (R (0, 0, W, H), [this] { dropdown.open = false; });
    auto& d = dropdown;
    const float rowH = 36, pad = 6;
    float w = juce::jmax (d.anchor.getWidth(), 230.0f);
    {
        const juce::Font f = Fonts::get().ui (13);
        for (auto& it : d.items) w = juce::jmax (w, juce::GlyphArrangement::getStringWidth (f, it) + 60.0f);
    }
    const float titleH = d.title.isNotEmpty() ? 30.0f : 0.0f;
    const float h = titleH + pad * 2 + rowH * (float) d.items.size();
    float x = juce::jlimit (8.0f, W - w - 8, d.anchor.getX());
    float y = d.anchor.getBottom() + 6;
    if (y + h > H - 8) y = juce::jmax (8.0f, d.anchor.getY() - 6 - h);
    R box (x, y, w, h);
    {
        juce::Path pth; pth.addRoundedRectangle (box, 14);
        juce::DropShadow (juce::Colours::black.withAlpha (0.75f), 28, { 0, 12 }).drawForPath (g, pth);
        juce::DropShadow (cyan.withAlpha (0.10f), 18, { 0, 0 }).drawForPath (g, pth);
    }
    card (g, box, 14, selEdge);
    auto in = box.reduced (pad);
    if (titleH > 0)
    {
        label (g, d.title, in.removeFromTop (titleH).withTrimmedLeft (10), muted);
    }
    for (int i = 0; i < d.items.size(); ++i)
    {
        R row = in.removeFromTop (rowH);
        const bool sel = i == d.selected, over = row.contains (mousePt);
        if (sel || over)
        {
            g.setColour (sel ? selFill : juce::Colour (0xff142029)); g.fillRoundedRectangle (row, 9);
            if (sel) { g.setColour (selEdge); g.drawRoundedRectangle (row.reduced (0.5f), 9, 1); }
        }
        g.setColour (sel ? bright : soft); g.setFont (Fonts::get().ui (13));
        g.drawText (ub::tr (d.items[i]), row.withTrimmedLeft (14).withTrimmedRight (34), juce::Justification::centredLeft, true);
        if (sel) check (g, { row.getRight() - 18, row.getCentreY() }, 4.5f, cyan);
        hit (row, [this, i] { auto f = dropdown.pick; dropdown.open = false; if (f) f (i); });
    }
}

void MainView::openDemoDropdown (int field)
{
    if (field < 0)
    {
        openDropdown (R (28, 26, 178, 36), { "Archivos", "Prueba ABX" }, 0, {}, nullptr);
        return;
    }
    page = Page::settings;
    if (audioBridge == nullptr) return;
    const auto st = audioBridge->get();
    const float w = (1244 - 40 - 4 * 14) / 5.0f;
    openDropdown (R (48 + field * (w + 14), 88 + 74, w, 40), st.fields[field].items, st.fields[field].selected, {}, nullptr);
}

// ============================================================================ interfaz de audio
void MainView::selectBox (juce::Graphics& g, R box, const juce::String& lab, const AudioChoice& c, int field, bool large)
{
    R labR = large ? box.removeFromLeft (170) : box.removeFromTop (20);
    if (! large) box.removeFromTop (4);
    label (g, lab, large ? labR.withTrimmedTop (0) : labR, muted);
    key3d (g, box, 10);
    const bool any = c.items.size() > 0;
    const juce::String v = any && juce::isPositiveAndBelow (c.selected, c.items.size()) ? c.items[c.selected] : (any ? U ("Elegir\xe2\x80\xa6") : U ("\xe2\x80\x94"));
    g.setColour (any ? text : faint); g.setFont (Fonts::get().ui (13));
    g.drawText (ub::tr (v), box.withTrimmedLeft (14).withTrimmedRight (30), juce::Justification::centredLeft, true);
    {
        juce::Path pth; const float cx = box.getRight() - 16, cy = box.getCentreY();
        pth.startNewSubPath (cx - 4, cy - 2); pth.lineTo (cx, cy + 2); pth.lineTo (cx + 4, cy - 2);
        g.setColour (any ? cyan : faint); g.strokePath (pth, juce::PathStrokeType (1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    if (any)
        hit (box, [this, box, c, field, lab]
        {
            openDropdown (box, c.items, c.selected, {}, [field] (int i) { if (audioBridge != nullptr) audioBridge->choose (field, i); });
        });
}

void MainView::paintAudioCard (juce::Graphics& g, R r, bool large)
{
    card (g, r);
    auto in = r.reduced (20, 16);
    auto top = in.removeFromTop (22);
    dot (g, { top.getX() + 4, top.getCentreY() }, cyan, 4);
    label (g, "INTERFAZ DE AUDIO", top.withTrimmedLeft (18), text);
    if (audioBridge == nullptr)
    {
        txt (g, U ("Dentro del DAW, la salida de audio la maneja tu DAW."), in.withTrimmedTop (12), 13, muted);
        return;
    }
    const auto st = audioBridge->get();
    {   // estado a la derecha
        const juce::String status = st.connected ? st.deviceName + U ("  \xc2\xb7  ") + st.summary : U ("Sin interfaz: elige un driver y un dispositivo");
        g.setFont (Fonts::get().ui (12));
        const float sw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), status);
        R sr (top.getRight() - sw - 20, top.getY(), sw + 20, top.getHeight());
        dot (g, { sr.getX() + 4, sr.getCentreY() }, st.connected ? green : juce::Colour (0xffff5a5f), 3.5f);
        txt (g, status, sr.withTrimmedLeft (16), 12, st.connected ? soft : juce::Colour (0xffff8a8e));
    }
    in.removeFromTop (large ? 18 : 12);
    const char* labs[] = { "DRIVER", "DISPOSITIVO", "SALIDA", "FRECUENCIA", "BUFFER (LATENCIA)" };
    if (large)
    {
        for (int f = 0; f < AudioState::numFields; ++f)
        {
            selectBox (g, in.removeFromTop (42), labs[f], st.fields[f], f, true);
            in.removeFromTop (10);
        }
        in.removeFromTop (6);
    }
    else
    {
        auto row = in.removeFromTop (64);
        const float w = (row.getWidth() - 4 * 14) / 5.0f;
        for (int f = 0; f < AudioState::numFields; ++f)
            selectBox (g, R (row.getX() + f * (w + 14), row.getY(), w, 64), labs[f], st.fields[f], f, false);
        in.removeFromTop (10);
    }
    auto bar = in.removeFromTop (30);
    R test (bar.getX(), bar.getY(), 150, 30);
    key3d (g, test, 15);
    playIcon (g, R (test.getX() + 12, test.getY() + 7, 16, 16), cyan, false);
    txt (g, "Probar sonido", test.withTrimmedLeft (36), 12, text);
    hit (test, [] { if (audioBridge != nullptr) audioBridge->testTone(); });
    float hx = test.getRight() + 12;
    if (st.hasPanel)
    {
        R pan (hx, bar.getY(), 150, 30);
        ghost (g, pan, "Panel del driver", 12, soft);
        hit (pan, [] { if (audioBridge != nullptr) audioBridge->openPanel(); });
        hx = pan.getRight() + 12;
    }
    txt (g,
        #if JUCE_MAC
             U ("Para tu Apollo elige CoreAudio y la Apollo. La entrada no se usa: Unity Blind Pro solo reproduce."),
        #else
             U ("Para tu Apollo elige ASIO. La entrada no se usa: Unity Blind Pro solo reproduce."),
        #endif
             R (hx + 6, bar.getY(), bar.getRight() - hx - 6, 30), 11, faint);
}

// ============================================================================ asistente inicial
void MainView::finishSetup (bool withTour)
{
    if (audioBridge != nullptr) audioBridge->markSetupDone();
    setPage (Page::files);
    tourStep = withTour ? 0 : -1;
}

void MainView::paintWelcome (juce::Graphics& g)
{
    logo (g, { W * 0.5f, 34 }, 34);
    g.setColour (text); g.setFont (Fonts::get().brandLight (30));
    g.drawText (ub::tr ("BIENVENIDO"), R (0, 92, W, 36), juce::Justification::centred);
    txt (g, U ("Antes de empezar, elige con qu\xc3\xa9 interfaz de audio vas a escuchar."), R (0, 130, W, 20), 14, muted, juce::Justification::centred);

    {   // pasos
        const float cx = W * 0.5f, y = 176;
        auto stepDot = [&] (float x, int n, const juce::String& t, bool on)
        {
            R c (x - 14, y - 14, 28, 28);
            if (on) glossyCircle (g, c, true); else { well3d (g, c, 14); }
            txt (g, juce::String (n), c, 12, on ? juce::Colour (0xff06121a) : muted, juce::Justification::centred, true);
            txt (g, t, R (x + 22, y - 10, 220, 20), 13, on ? text : faint);
        };
        stepDot (cx - 250, 1, "Interfaz de audio", true);
        g.setColour (line); g.fillRect (cx - 50, y, 70.0f, 1.0f);
        stepDot (cx + 60, 2, "Recorrido por los botones", false);
    }
    const float ox = (W - (float) kW) * 0.5f;
    R area (300 + ox, 212, 700, 0);
    // 1.0.3: el aviso solo se muestra si de verdad quedo conectada esa interfaz (antes decia "Apollo FireWire" aunque no abriera)
    const bool detectedConnected = detected.isNotEmpty() && audioBridge != nullptr
                                   && audioBridge->get().connected && audioBridge->get().deviceName == detected;
    if (detectedConnected)
    {
        R banner (300 + ox, 212, 700, 46);
        g.setColour (juce::Colour (0xff0f2420)); g.fillRoundedRectangle (banner, 12);
        g.setColour (selEdge); g.drawRoundedRectangle (banner.reduced (0.5f), 12, 1);
        check (g, { banner.getX() + 24, banner.getCentreY() }, 5, green);
        txt (g, ub::tr ("Detectamos ") + detected + ub::tr (
        #if JUCE_MAC
                 " y ya qued\xc3\xb3 seleccionada. Puedes cambiarlo si quieres."
        #else
                 " (ASIO) y ya qued\xc3\xb3 seleccionada. Puedes cambiarlo si quieres."
        #endif
                 ), banner.withTrimmedLeft (44).withTrimmedRight (14), 13, soft);
        area.setY (270);
    }
    paintAudioCard (g, R (300 + ox, area.getY(), 700, 390), true);

    const float by = area.getY() + 390 + 24;
    R skip (300 + ox, by, 170, 46), go (1000 + ox - 250, by, 250, 46);
    ghost (g, skip, "Omitir tutorial", 13, muted);
    hit (skip, [this] { finishSetup (false); });
    primary (g, go, U ("Continuar al tutorial  \xe2\x86\x92"));
    hit (go, [this] { finishSetup (true); });
    txt (g, U ("Esto se puede cambiar siempre en Ajustes."), R (470 + ox, by, 280, 46), 11, faint, juce::Justification::centred);
    paintFooter (g);
}

// ============================================================================ recorrido por los botones
void MainView::paintTour (juce::Graphics& g)
{
    struct Step { R target; const char* title; const char* body; };
    const float dockW = 640;
    const R mix (W - 28 - 92 - 8 - 104, 26, 104, 36), sett (W - 28 - 92, 26, 92, 36);
    const auto FL = filesLayout();
    const Step steps[] = {
        { R (28, 26, 178, 36), "Modo",
          "Cambia entre Archivos (comparar tus versiones a ciegas) y Prueba ABX (comprobar si de verdad distingues dos versiones)." },
        { mix, "Mezclar",
          "Cambia las letras de lugar al azar. As\xc3\xad no sabes qu\xc3\xa9 versi\xc3\xb3n es cada letra." },
        { sett, "Ajustes",
          "Tu interfaz de audio, la medici\xc3\xb3n (RMS Samply, AES17 o LUFS), el crossfade, el monitoreo, exportar, el idioma y este tutorial." },
        { FL.level, "Igualar volumen",
          "Baja todas las versiones al nivel de la m\xc3\xa1s baja con una ganancia fija. Sin compresor ni limitador: la din\xc3\xa1mica se conserva." },
        { FL.stage, "Escenario",
          "Muestra la versi\xc3\xb3n que suena. Toca una letra o usa las teclas 1 a 9; las flechas pasan a la siguiente y Espacio reproduce o pausa." },
        { FL.choice, "Tu elecci\xc3\xb3n",
          "Pon estrellas y marca tu favorita mientras escuchas. Todo se guarda para el resultado final." },
        { FL.fragment, "Fragmento",
          "Escucha la canci\xc3\xb3n completa, 1:00, 1:30, 2:00 o Personalizado: arrastra sobre la onda o mueve las l\xc3\xadneas de inicio y fin." },
        { FL.table, "Tabla de versiones",
          "RMS original, ajuste, RMS final, din\xc3\xa1mica y nota de cada versi\xc3\xb3n. \"Ver nombres\" muestra los nombres reales, \"Ocultar niveles\" tapa los n\xc3\xbameros y \"+\" a\xc3\xb1""ade archivos." },
        { R ((W - dockW) * 0.5f, H - 88, dockW, 52), "Barra de escucha",
          "Reproducir o pausar, cambiar en la misma posici\xc3\xb3n, ir a la Prueba ABX y, al final, Revelar nombres para ver el resultado." },
        { R(), "\xc2\xa1Listo!",
          "Arrastra tus archivos a la ventana para empezar. Puedes repetir este recorrido cuando quieras desde Ajustes." },
    };
    const int n = (int) (sizeof (steps) / sizeof (steps[0]));
    if (tourStep >= n) { tourStep = -1; return; }
    const auto& st = steps[tourStep];
    const bool spot = ! st.target.isEmpty();
    const R t = st.target.expanded (8);

    // oscurece todo menos el elemento
    juce::Path dimP; dimP.addRectangle (0, 0, W, H);
    if (spot) { dimP.setUsingNonZeroWinding (false); dimP.addRoundedRectangle (t, 16); }
    g.setColour (juce::Colours::black.withAlpha (0.72f)); g.fillPath (dimP);
    if (spot)
    {
        juce::Path ring; ring.addRoundedRectangle (t, 16);
        {   // brillo solo por fuera: el elemento se ve con sus colores reales
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (dimP);
            juce::DropShadow (cyan.withAlpha (0.55f), 22, {}).drawForPath (g, ring);
        }
        g.setColour (cyan); g.strokePath (ring, juce::PathStrokeType (2.0f));
    }
    hit (R (0, 0, W, H), [] {});   // bloquea lo de atras

    // burbuja
    const float bw = 400, bh = 172;
    float bx, by;
    if (! spot) { bx = (W - bw) * 0.5f; by = (H - bh) * 0.5f; }
    else
    {
        bx = juce::jlimit (20.0f, W - bw - 20, t.getCentreX() - bw * 0.5f);
        if (t.getBottom() + 18 + bh < H - 20) by = t.getBottom() + 18;
        else if (t.getY() - 18 - bh > 20) by = t.getY() - 18 - bh;
        else { by = juce::jlimit (20.0f, H - bh - 20, t.getCentreY() - bh * 0.5f); bx = t.getRight() + 18 + bw < W ? t.getRight() + 18 : juce::jmax (20.0f, t.getX() - 18 - bw); }
        if (t.getWidth() > 900 && t.getHeight() > 200) { by = t.getY() + 20; bx = t.getRight() - bw - 24; }   // la tabla: burbuja dentro
    }
    R b (bx, by, bw, bh);
    {
        juce::Path pth; pth.addRoundedRectangle (b, 16);
        juce::DropShadow (juce::Colours::black.withAlpha (0.8f), 30, { 0, 12 }).drawForPath (g, pth);
    }
    card (g, b, 16, selEdge);
    auto in = b.reduced (22, 18);
    auto head = in.removeFromTop (22);
    txt (g, juce::String (tourStep + 1) + " / " + juce::String (n), head.removeFromRight (60), 12, cyan, juce::Justification::centredRight, true);
    g.setColour (text); g.setFont (Fonts::get().ui (17, true));
    g.drawText (ub::tr (U (st.title)), head, juce::Justification::centredLeft);
    in.removeFromTop (8);
    txt (g, U (st.body), in.removeFromTop (56), 13, soft, juce::Justification::topLeft);
    // puntos de progreso
    {
        auto dots = in.removeFromTop (14);
        for (int i = 0; i < n; ++i)
        {
            g.setColour (i == tourStep ? cyan : line);
            g.fillRoundedRectangle (dots.getX() + i * 14.0f, dots.getCentreY() - 2, i == tourStep ? 10.0f : 4.0f, 4, 2);
        }
    }
    auto btns = in.removeFromBottom (34);
    const bool last = tourStep == n - 1;
    R next (btns.getRight() - 130, btns.getY(), 130, 34);
    primary (g, next, last ? U ("Empezar") : U ("Siguiente  \xe2\x86\x92"), 13);
    hit (next, [this] { ++tourStep; });
    if (tourStep > 0)
    {
        R prev (next.getX() - 10 - 100, btns.getY(), 100, 34);
        ghost (g, prev, "Anterior", 12, soft);
        hit (prev, [this] { tourStep = juce::jmax (0, tourStep - 1); });
    }
    if (! last)
    {
        R sk (btns.getX(), btns.getY(), 70, 34);
        txt (g, "Saltar", sk, 12, faint);
        hit (sk, [this] { tourStep = -1; });
    }
}
} // namespace ub
