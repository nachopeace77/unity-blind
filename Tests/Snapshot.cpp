// Unity Blind Pro - capturas de la interfaz real con audio de prueba (para revisar el diseno).
// Uso: UbSnapshot <carpeta de salida>
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "PluginProcessor.h"
#include "gui/MainView.h"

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
    tmp.deleteRecursively();
    return 0;
}
