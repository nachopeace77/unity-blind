// Unity Blind Pro - Peace Audio Labs
// Sesion de comparacion (modo Archivos): versiones cargadas, igualacion por ganancia fija,
// reproduccion con cambio sin corte en la misma posicion, fragmento en loop, notas y prueba ABX.
//
// Igualacion: SOLO ganancia fija hacia abajo (una multiplicacion por muestra). Sin compresor,
// sin limitador y sin techo: cada version baja hasta el nivel de la mas baja, que queda intacta.
// La forma de onda, la dinamica y los armonicos de cada version no cambian.
#pragma once

#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_data_structures/juce_data_structures.h>
#include <juce_events/juce_events.h>
#include <atomic>
#include <memory>
#include <vector>
#include "dsp/Loudness.h"
#include "dsp/SincResampler.h"

namespace ub
{
enum class MeterMode { rms = 0, lufs = 1 };
enum class RmsCal    { samply = 0, aes17 = 1 };

struct Track
{
    juce::String name;                    // nombre real del archivo (oculto hasta revelar)
    juce::File file;
    juce::AudioBuffer<float> audio;       // audio original, a su frecuencia, estereo
    double fileRate = 48000.0;
    double lengthSec = 0.0;
    std::vector<float> overview;          // picos para dibujar la forma de onda (0..1)
    SincResampler resampler;              // solo se usa si la frecuencia del archivo != la de la sesion
    bool needsSrc = false;

    Measurement fullMeas;                 // toda la cancion
    Measurement meas;                     // fragmento elegido (lo que se usa para igualar)
    std::atomic<float> gainDb { 0.0f };   // ganancia fija aplicada (<= 0 dB)
    int stars = 0;
};

class Session
{
public:
    Session();

    // ------------------------------------------------------------------ ajustes
    MeterMode meter = MeterMode::rms;
    RmsCal cal = RmsCal::samply;
    std::atomic<float> crossfadeMs { 20.0f };
    std::atomic<bool> keepPosition { true };
    std::atomic<bool> loopOn { true };
    bool hideLevels = false;
    bool hideWaveform = false;
    int abxTrialsSetting = 16;
    std::atomic<int> monitor { 0 };          // 0 estereo, 1 mono, 2 side, 3 solo L, 4 solo R
    std::atomic<bool> invertPolarity { false };
    std::atomic<bool> dim { false };          // -20 dB

    // ------------------------------------------------------------------ archivos
    static juce::String supportedWildcard();
    /** Carga un archivo (hilo de fondo). Devuelve un texto de error vacio si salio bien. */
    juce::String addFile (const juce::File& f);
    void removeTrack (int trackIndex);
    void clear();
    /** Olvida las notas y la favorita guardadas de la sesion anterior (Vaciar / Nueva prueba). */
    void forgetRestored();
    int getNumTracks() const;
    std::shared_ptr<Track> getTrack (int trackIndex) const;

    // ------------------------------------------------------------------ orden a ciegas
    /** Orden en pantalla: posicion -> indice de pista. La letra es la posicion (A, B, C...). */
    std::vector<int> getOrder() const;
    void shuffle();
    static juce::String letterFor (int position) { return juce::String::charToString ((juce::juce_wchar) ('A' + position)); }
    int positionOf (int trackIndex) const;
    bool revealed = false;
    bool peekNames = false;       // ver los nombres en la tabla sin ir a Resultados

    // ------------------------------------------------------------------ fragmento
    void setRegion (double startSec, double endSec, bool remeasure = true);   // end <= 0 = cancion completa
    double getRegionStart() const { return regionStart.load(); }
    double getRegionEnd() const;                        // fin efectivo
    bool isFullSong() const { return regionEndRaw.load() <= 0.0; }
    double getLongestLength() const;

    // ------------------------------------------------------------------ igualacion
    /** Mide el fragmento de cada version (hilo de fondo) y calcula las ganancias. */
    void measureAll();
    void match();                  // aplica: todas al nivel de la mas baja
    void unmatch();
    bool isMatched() const { return matched.load(); }
    /** Nivel de una medicion en la unidad elegida (RMS Samply/AES17 o LUFS). */
    double levelOf (const Measurement& m) const;
    double lowestLevel() const;
    juce::String unitName() const;

    // ------------------------------------------------------------------ reproduccion
    void prepare (double sampleRate, int blockSize);
    void render (juce::AudioBuffer<float>& out, int startSample, int numSamples);
    void play()  { playing = true; }
    void pause() { playing = false; }
    bool isPlaying() const { return playing.load(); }
    void selectTrack (int trackIndex);         // cambia de version (misma posicion + crossfade)
    int getCurrentTrack() const { return currentTrack.load(); }
    double getPosition() const { return position.load(); }
    void seek (double sec);

    // ------------------------------------------------------------------ notas
    void setStars (int trackIndex, int stars);
    int favourite = -1;

    // ------------------------------------------------------------------ prueba ABX
    struct Abx
    {
        bool active = false;
        int a = -1, b = -1;                 // indices de pista
        int trials = 16;
        std::vector<bool> results;          // acierto / fallo por intento
        int xIsB = 0;                       // 0: X es A, 1: X es B (secreto)
        int listening = 2;                  // 0 A, 1 B, 2 X
        int correct() const { int c = 0; for (bool r : results) c += r ? 1 : 0; return c; }
        bool finished() const { return (int) results.size() >= trials; }
    };
    Abx abx;
    void startAbx (int trackA, int trackB, int trials);
    void abxListen (int which);              // 0 A, 1 B, 2 X
    void abxAnswer (bool xIsA);
    void stopAbx();

    // ------------------------------------------------------------------ estado guardado
    juce::ValueTree toValueTree() const;
    /** Restaura ajustes y devuelve los archivos que hay que volver a cargar. */
    juce::Array<juce::File> fromValueTree (const juce::ValueTree& v);
    void applyRestoredTo (Track& t, int index);

    std::function<void()> onChange;           // se llama en el hilo de mensajes
    void notify();

private:
    struct Voice { int track = -1; double t = 0.0; float gain = 0.0f; float step = 0.0f; };
    float sampleAt (Track& tr, int ch, double t) const noexcept;
    void startVoiceSwitch (int newTrack, double newT);

    mutable juce::SpinLock lock;
    std::vector<std::shared_ptr<Track>> tracks;
    std::vector<int> order;
    juce::AudioFormatManager formats;

    std::atomic<double> regionStart { 0.0 }, regionEndRaw { 0.0 };
    std::atomic<bool> matched { false }, playing { false };
    std::atomic<int> currentTrack { -1 };
    std::atomic<double> position { 0.0 };
    std::atomic<int> pendingSwitch { -1 };
    std::atomic<double> pendingSeek { -1.0 };

    double sr = 48000.0;
    Voice cur, old;
    juce::Random rng;

    // guardado por pista (se aplica cuando terminan de cargar)
    juce::StringArray restoredPaths;
    juce::Array<int> restoredStars;
    juce::String restoredFavPath;
};
} // namespace ub
