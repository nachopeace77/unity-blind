// Unity Blind Pro - Peace Audio Labs
// Puente entre la interfaz y la interfaz de audio (Apollo, etc.). Lo pone el programa independiente;
// la vista dibuja su propia tarjeta "Interfaz de audio" con el estilo del programa (sin la ventana gris de JUCE).
#pragma once

#include <juce_core/juce_core.h>

namespace ub
{
struct AudioChoice
{
    juce::StringArray items;
    int selected = -1;
};

struct AudioState
{
    enum Field { type = 0, device, outputs, rate, buffer, numFields };
    AudioChoice fields[numFields];
    bool connected = false;
    bool hasPanel = false;        // el driver tiene panel propio (ASIO)
    juce::String deviceName;      // lo que suena ahora
    juce::String summary;         // "48 kHz · 256 muestras · 5,3 ms"
};

class AudioBridge
{
public:
    virtual ~AudioBridge() = default;
    virtual AudioState get() = 0;
    virtual void choose (int field, int index) = 0;
    virtual void testTone() = 0;
    virtual void openPanel() = 0;
    /** Busca un driver ASIO de Universal Audio (Apollo). Devuelve el nombre encontrado o vacio. */
    virtual juce::String autoDetect() = 0;
    virtual bool isFirstRun() = 0;
    virtual void markSetupDone() = 0;
};

/** nullptr dentro del DAW (plugin): ahi el audio lo maneja el DAW. */
extern AudioBridge* audioBridge;
} // namespace ub
