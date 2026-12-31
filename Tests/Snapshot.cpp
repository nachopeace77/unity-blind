// Unity Blind Pro - capturas de la interfaz real con audio de prueba (para revisar el diseno).
// Uso: UbSnapshot <carpeta de salida>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "PluginProcessor.h"
#include "gui/MainView.h"
#include "PluginEditor.h"

// Interfaz de audio de ejemplo (para las capturas): un Apollo Solo con driver ASIO.
struct MockBridge : ub::AudioBridge
{
    ub::AudioState st;
    MockBridge()
    {
        auto u = [] (const char* t) { return juce::String (juce::CharPointer_UTF8 (t)); };
        st.fields[0] = { { "ASIO (recomendado)", "Windows Audio", "Windows Audio (modo exclusivo)", "DirectSound" }, 0 };
        st.fields[1] = { { "Universal Audio Thunderbolt", "FL Studio ASIO", "SSL USB ASIO Driver", "ASIO4ALL v2" }, 0 };
        st.fields[2] = { { u ("1-2 \xc2\xb7 Monitor L / R"), u ("3-4 \xc2\xb7 Headphone L / R"), u ("5-6 \xc2\xb7 Virtual 1 / 2") }, 0 };
        st.fields[3] = { { "44,1 kHz", "48 kHz", "88,2 kHz", "96 kHz", "176,4 kHz", "192 kHz" }, 1 };
        st.fields[4] = { { u ("64 muestras \xc2\xb7 1,3 ms"), u ("128 muestras \xc2\xb7 2,7 ms"), u ("256 muestras \xc2\xb7 5,3 ms"), u ("512 muestras \xc2\xb7 10,7 ms"), u ("1024 muestras \xc2\xb7 21,3 ms") }, 2 };
        st.connected = true; st.hasPanel = true;
        st.deviceName = "Universal Audio Thunderbolt";
        st.summary = u ("48 kHz \xc2\xb7 256 muestras \xc2\xb7 5,3 ms");
    }
    ub::AudioState get() override { return st; }
    void choose (int f, int i) override { st.fields[f].selected = i; }
    void testTone() override {}
    void openPanel() override {}
    juce::String autoDetect() override { return "Universal Audio Thunderbolt"; }
    bool isFirstRun() override { return false; }
    void markSetupDone() override {}
};

static juce::File makeMaster (const juce::File& dir, const juce::String& name, double gain, int seed, double seconds)
{
    const double fs = 48000;
    juce::Random r (seed);
    juce::AudioBuffer<float> b (2, (int) (fs * seconds));
    double s1 = 0, s2 = 0;
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double t = i / fs;
        const double env = 0.45 + 0.55 * std::pow (std::abs (std::sin (t * 0.9)), 0.5) * (0.7 + 0.3 * std::abs (std::sin (t * 7.3)));
        s1 = 0.96 * s1 + 0.04 * (r.nextDouble() * 2 - 1) * 5;
        s2 = 0.85 * s2 + 0.15 * (r.nextDouble() * 2 - 1);
        const double kick = std::fmod (t, 0.5) < 0.06 ? std::sin (2 * ub::kPi * 55 * t) * 0.6 : 0.0;
        b.setSample (0, i, (float) (gain * env * (0.55 * s1 + 0.35 * s2 + kick)));
        b.setSample (1, i, (float) (gain * env * (0.5 * s1 + 0.4 * s2 + kick)));
    }
    auto f = dir.getChildFile (name);
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (f.createOutputStream());
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), fs, 2, 24, {}, 0));
    os.release();
    w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    return f;
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::File out (argc > 1 ? juce::String (argv[1]) : juce::File::getCurrentWorkingDirectory().getFullPathName());
    out.createDirectory();
    auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ubsnap");
    tmp.createDirectory();

    UnityBlindProcessor proc;
    proc.prepareToPlay (48000, 512);
    auto& s = proc.session;
    s.addFile (makeMaster (tmp, "Master_v1.wav", 0.42, 1, 230));
    s.addFile (makeMaster (tmp, "Master_v2.wav", 0.50, 2, 231));
    s.addFile (makeMaster (tmp, "Master_v3_final.wav", 0.46, 3, 229));
    s.addFile (makeMaster (tmp, "Mezcla_sin_master.wav", 0.40, 4, 230));
    s.setRegion (72.0, 162.0);
    s.measureAll();
    s.match();
    s.setStars (0, 3); s.setStars (1, 4); s.setStars (2, 5); s.setStars (3, 2);
    s.favourite = 2;
    s.selectTrack (1);
    s.play();
    juce::AudioBuffer<float> buf (2, 512);
    for (int i = 0; i < 2000; ++i) s.render (buf, 0, 512);   // avanza un poco
    s.pause();

    MockBridge mock;
    ub::audioBridge = &mock;
    ub::MainView view (proc);
    auto shot = [&] (const char* name)
    {
        view.repaint();
        auto img = view.createComponentSnapshot (view.getLocalBounds(), true, 1.0f);
        juce::PNGImageFormat png;
        auto f = out.getChildFile (name);
        f.deleteFile();
        juce::FileOutputStream os (f);
        png.writeImageToStream (img, os);
        std::printf ("%s\n", f.getFullPathName().toRawUTF8());
    };
    shot ("1-archivos.png");
    { auto o = s.getOrder(); s.startAbx (o[1], o[3], 16); }
    for (int i = 0; i < 9; ++i) s.abxAnswer (i % 3 != 0);
    view.setPage (ub::MainView::Page::abx);
    shot ("2-abx.png");
    view.setPage (ub::MainView::Page::settings);
    shot ("3-ajustes.png");
    for (int i = 0; i < 7; ++i) s.abxAnswer (true);
    s.revealed = true;
    view.setPage (ub::MainView::Page::results);
    shot ("4-resultados.png");
    view.setPage (ub::MainView::Page::live);
    shot ("5-en-vivo.png");
    view.setPage (ub::MainView::Page::files);
    view.openDemoDropdown (-1);
    shot ("6-menu-modo.png");
    view.closeDropdown();
    view.showWelcome ("Universal Audio Thunderbolt");
    shot ("7-bienvenida.png");
    view.openDemoDropdown (0);
    view.setPage (ub::MainView::Page::settings);
    view.openDemoDropdown (0);
    shot ("8-ajustes-driver.png");
    view.closeDropdown();
    view.openDemoDropdown (1);
    shot ("9-ajustes-drivers-asio.png");
    view.closeDropdown();
    for (int k = 0; k < 10; ++k)
    {
        view.startTour (k);
        shot (("tour-" + juce::String (k + 1).paddedLeft ('0', 2) + ".png").toRawUTF8());
    }
    view.closeDropdown();

    // 1.0.3: 10 versiones de 43 s (como la carpeta "1176 pureba"): Resultados con desplazamiento y tramos apagados
    {
        UnityBlindProcessor p2;
        p2.prepareToPlay (48000, 512);
        auto& s2 = p2.session;
        for (int k = 0; k < 10; ++k)
            s2.addFile (makeMaster (tmp, "Voz_1176_v" + juce::String (k + 1) + ".wav", 0.30 + 0.02 * k, 20 + k, 43));
        s2.measureAll();
        s2.match();
        s2.setStars (3, 4); s2.favourite = 3;
        ub::MainView v2 (p2);
        auto shot2 = [&] (const char* name)
        {
            v2.repaint();
            auto img = v2.createComponentSnapshot (v2.getLocalBounds(), true, 1.0f);
            juce::PNGImageFormat png;
            auto f = out.getChildFile (name);
            f.deleteFile();
            juce::FileOutputStream os (f);
            png.writeImageToStream (img, os);
            std::printf ("%s\n", f.getFullPathName().toRawUTF8());
        };
        v2.setPage (ub::MainView::Page::files);
        shot2 ("1176-archivos-43s.png");
        s2.revealed = true;
        v2.setPage (ub::MainView::Page::results);
        shot2 ("1176-resultados-arriba.png");
        juce::MouseWheelDetails wd {}; wd.deltaY = -0.14f * 3;
        v2.mouseWheelMove (juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), {}, {}, 0, 0, 0, 0, 0, &v2, &v2, juce::Time(), {}, juce::Time(), 1, false), wd);
        shot2 ("1176-resultados-abajo.png");
    }

    // Paginas a pantalla completa (1920 x 1017 -> tamano logico 1699 x 900)
    {
        view.setSize (1699, 900);
        view.setPage (ub::MainView::Page::files);   shot ("max-1-archivos.png");
        view.setPage (ub::MainView::Page::abx);     shot ("max-2-abx.png");
        view.setPage (ub::MainView::Page::settings);shot ("max-3-ajustes.png");
        view.setPage (ub::MainView::Page::results); shot ("max-4-resultados.png");
        view.showWelcome ("Universal Audio USB");   shot ("max-5-bienvenida.png");
        view.setPage (ub::MainView::Page::files);
        view.startTour (4);                         shot ("max-6-tutorial.png");
        view.startTour (-1);
        view.setSize (1300, 1300);
        view.setPage (ub::MainView::Page::files);   shot ("cuadrada-archivos.png");
        view.setSize (1300, 900);
    }

    // Ingles (1.0.3)
    {
        ub::currentLang() = ub::Lang::en;
        view.setSize (1699, 900);
        view.setPage (ub::MainView::Page::files);   shot ("en-1-files.png");
        view.setPage (ub::MainView::Page::abx);     shot ("en-2-abx.png");
        view.setPage (ub::MainView::Page::settings);shot ("en-3-settings.png");
        view.setPage (ub::MainView::Page::results); shot ("en-4-results.png");
        view.showWelcome ("Universal Audio USB");   shot ("en-5-welcome.png");
        view.setPage (ub::MainView::Page::files);
        view.startTour (2);                         shot ("en-6-tour.png");
        view.startTour (-1);
        ub::currentLang() = ub::Lang::es;
        view.setPage (ub::MainView::Page::settings);shot ("max-3b-ajustes-idioma.png");
        view.setSize (1300, 900);
    }

    // Ventana completa a distintos tamanos (escala + fondo continuo en los margenes)
    {
        UnityBlindEditor ed (proc);
        auto winShot = [&] (const char* name, int w, int h)
        {
            ed.setSize (w, h);
            auto img = ed.createComponentSnapshot (ed.getLocalBounds(), true, 1.0f);
            juce::PNGImageFormat png;
            auto f = out.getChildFile (name);
            f.deleteFile();
            juce::FileOutputStream os (f);
            png.writeImageToStream (img, os);
            std::printf ("%s\n", f.getFullPathName().toRawUTF8());
        };
        winShot ("ventana-maximizada-1920x1017.png", 1920, 1017);
        winShot ("ventana-normal-1300x900.png", 1300, 900);
        winShot ("ventana-cuadrada-900x900.png", 900, 900);
        winShot ("ventana-chica-780x540.png", 780, 540);
    }
    ub::audioBridge = nullptr;
    tmp.deleteRecursively();
    return 0;
}
