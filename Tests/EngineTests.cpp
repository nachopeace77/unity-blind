// Unity Blind Pro - pruebas del motor (sin interfaz). Si una falla, el programa termina con error.
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_events/juce_events.h>
#include "engine/Session.h"
#include "dsp/Loudness.h"
#include <cstdio>

static int failures = 0;
static void check (const char* what, double got, double want, double tol)
{
    const bool ok = std::abs (got - want) <= tol;
    std::printf ("[%s] %-62s %10.4f  (esperado %.4f +- %.4f)\n", ok ? " OK " : "FALLA", what, got, want, tol);
    if (! ok) ++failures;
}

static juce::AudioBuffer<float> sine (double fs, double seconds, double freq, double amp)
{
    juce::AudioBuffer<float> b (2, (int) (fs * seconds));
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const float v = (float) (amp * std::sin (2.0 * ub::kPi * freq * i / fs));
        b.setSample (0, i, v); b.setSample (1, i, v);
    }
    return b;
}

/** "Musica" de prueba: ruido rosado aproximado con dinamica (sube y baja). */
static juce::AudioBuffer<float> music (double fs, double seconds, double gain, int seed)
{
    juce::Random r (seed);
    juce::AudioBuffer<float> b (2, (int) (fs * seconds));
    double s1 = 0, s2 = 0;
    for (int i = 0; i < b.getNumSamples(); ++i)
    {
        const double env = 0.35 + 0.65 * std::abs (std::sin (i / fs * 1.7));
        s1 = 0.97 * s1 + 0.03 * (r.nextDouble() * 2 - 1) * 6;
        s2 = 0.90 * s2 + 0.10 * (r.nextDouble() * 2 - 1);
        b.setSample (0, i, (float) (gain * env * (0.6 * s1 + 0.4 * s2)));
        b.setSample (1, i, (float) (gain * env * (0.55 * s1 + 0.45 * s2)));
    }
    return b;
}

static juce::File writeWav (const juce::AudioBuffer<float>& b, double fs, const juce::String& name)
{
    auto f = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ubtest_" + name + ".wav");
    f.deleteFile();
    juce::WavAudioFormat wav;
    std::unique_ptr<juce::OutputStream> os (f.createOutputStream());
    std::unique_ptr<juce::AudioFormatWriter> w (wav.createWriterFor (os.get(), fs, 2, 32, {}, 0));
    os.release();
    w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    return f;
}

static ub::Measurement meas (const juce::AudioBuffer<float>& b, double fs)
{
    const float* ch[2] = { b.getReadPointer (0), b.getReadPointer (1) };
    return ub::measure (ch, 2, 0, b.getNumSamples(), fs);
}

int main()
{
    std::printf ("Unity Blind Pro - pruebas del motor\n\n");

    // ---------------------------------------------------------------- mediciones
    {
        auto b = sine (48000, 10, 1000, 0.5);
        auto m = meas (b, 48000);
        check ("Seno 1 kHz pico 0.5: RMS Samply (dBFS puro)", m.rmsDb, 20 * std::log10 (0.5 / std::sqrt (2.0)), 0.01);
        check ("Seno 1 kHz pico 0.5: RMS AES17 (= pico, regla Peace Monitor)", m.rmsAesDb(), 20 * std::log10 (0.5), 0.01);
        check ("Seno 1 kHz pico 0.5: dinamica (seno = 0 dB)", m.dynamicDb(), 0.0, 0.02);
    }
    {
        // EBU Tech 3341: seno de 1 kHz a -23 dBFS en los dos canales = -23.0 LUFS
        auto b = sine (48000, 20, 1000, std::pow (10.0, -23.0 / 20.0));
        check ("EBU 3341: seno 1 kHz -23 dBFS estereo = -23.0 LUFS (48 kHz)", meas (b, 48000).lufs, -23.0, 0.1);
        auto c = sine (44100, 20, 1000, std::pow (10.0, -23.0 / 20.0));
        check ("EBU 3341: seno 1 kHz -23 dBFS estereo = -23.0 LUFS (44.1 kHz)", meas (c, 44100).lufs, -23.0, 0.1);
    }

    // ---------------------------------------------------------------- igualacion transparente
    {
        const double fs = 48000;
        auto a = music (fs, 8, 0.25, 7);              // la mas baja
        juce::AudioBuffer<float> bb (a); bb.applyGain (1.5f);   // la misma, +3.52 dB
        auto fa = writeWav (a, fs, "A"), fb = writeWav (bb, fs, "B");
        ub::Session s;
        s.prepare (fs, 512);
        s.addFile (fa); s.addFile (fb);
        s.match();
        auto tb = s.getTrack (1), ta = s.getTrack (0);
        check ("Ganancia de la mas baja (no se toca)", ta->gainDb.load(), 0.0, 1.0e-6);
        check ("Ganancia de la version +3.52 dB", tb->gainDb.load(), -20 * std::log10 (1.5), 0.001);
        check ("Dinamica A = dinamica B (la ganancia no la cambia)", tb->meas.dynamicDb() - ta->meas.dynamicDb(), 0.0, 0.01);

        // prueba nula: B igualada debe ser identica a A
        s.crossfadeMs = 0.0f;
        s.selectTrack (1);
        s.play();
        juce::AudioBuffer<float> out (2, 48000);
        s.render (out, 0, out.getNumSamples());
        double maxDiff = 0.0;
        for (int i = 10; i < out.getNumSamples(); ++i)
            maxDiff = std::max (maxDiff, (double) std::abs (out.getSample (0, i) - a.getSample (0, i)));
        const double nullDb = 20.0 * std::log10 (maxDiff + 1.0e-30);
        std::printf ("       (residuo real de la prueba nula: %.1f dBFS)\n", nullDb);
        check ("Prueba nula: B igualada - A original, por debajo de -120 dBFS", nullDb < -120.0 ? 1.0 : 0.0, 1.0, 0.0);

        // cambio en la misma posicion: tras cambiar a A, la reproduccion sigue donde iba
        const double before = s.getPosition();
        s.selectTrack (0);
        juce::AudioBuffer<float> out2 (2, 480);
        s.render (out2, 0, out2.getNumSamples());
        check ("Cambio de version: sigue en la misma posicion (s)", s.getPosition() - before, 480.0 / fs, 1.0e-6);

        // fragmento: solo cuenta ese tramo
        s.setRegion (2.0, 5.0);
        s.match();
        check ("Fragmento: la ganancia sigue siendo exacta", s.getTrack (1)->gainDb.load(), -20 * std::log10 (1.5), 0.001);
        fa.deleteFile(); fb.deleteFile();
    }

    // ---------------------------------------------------------------- conversion de frecuencia
    {
        auto a = sine (44100, 4, 1000, 0.5);
        auto fa = writeWav (a, 44100, "SRC");
        ub::Session s;
        s.prepare (48000, 512);
        s.addFile (fa);
        s.play();
        juce::AudioBuffer<float> out (2, 96000);
        s.render (out, 0, out.getNumSamples());
        const float* ch[2] = { out.getReadPointer (0, 9600), out.getReadPointer (1, 9600) };
        auto m = ub::measure (ch, 2, 0, 48000, 48000);
        check ("44.1 kHz en sesion de 48 kHz: el nivel no cambia (dB)", m.rmsDb - meas (a, 44100).rmsDb, 0.0, 0.02);
        fa.deleteFile();
    }

    // ---------------------------------------------------------------- ABX
    check ("ABX 12/16: probabilidad de adivinar", ub::abxPValue (12, 16), 0.0384, 0.0005);
    check ("ABX 8/16: probabilidad de adivinar", ub::abxPValue (8, 16), 0.5982, 0.0005);

    std::printf ("\n%s (%d fallas)\n", failures == 0 ? "TODO BIEN" : "HAY FALLAS", failures);
    return failures == 0 ? 0 : 1;
}
