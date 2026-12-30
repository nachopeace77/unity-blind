// Unity Blind Pro - Peace Audio Labs
// Modo En vivo: todas las instancias de Unity Blind dentro del DAW se enlazan solas.
// Suena solo la instancia elegida (las demas se silencian con un crossfade) y cada una se iguala con
// ganancia fija hacia abajo hasta el nivel de la mas baja. Sin compresor ni limitador.
// Sin memoria dinamica en el hilo de audio: 16 lugares fijos con atomicos.
#pragma once

#include <atomic>
#include <array>
#include <cmath>
#include <random>
#include <algorithm>
#include "dsp/Loudness.h"

namespace ub
{
class LiveHub
{
public:
    static constexpr int kSlots = 16;

    struct Slot
    {
        std::atomic<bool> used { false };
        std::atomic<float> levelDb { (float) kFloorDb };     // RMS Samply medido (zona de medicion)
        std::atomic<float> shortDb { (float) kFloorDb };     // RMS de corto plazo (pantalla)
        std::atomic<float> frozenGainDb { 0.0f };
        std::atomic<int> stars { 0 };
        std::atomic<int> letter { 0 };                       // posicion a ciegas (A, B, C...)
    };

    static LiveHub& get() { static LiveHub h; return h; }

    int acquire()
    {
        for (int i = 0; i < kSlots; ++i)
        {
            bool expected = false;
            if (slots[(size_t) i].used.compare_exchange_strong (expected, true))
            {
                auto& s = slots[(size_t) i];
                s.levelDb = (float) kFloorDb; s.shortDb = (float) kFloorDb; s.frozenGainDb = 0.0f; s.stars = 0;
                s.letter = countUsed() - 1;
                if (active.load() < 0) active = i;
                ++generation;
                return i;
            }
        }
        return -1;
    }

    void release (int i)
    {
        if (i < 0 || i >= kSlots) return;
        slots[(size_t) i].used = false;
        if (active.load() == i) { active = -1; for (int k = 0; k < kSlots; ++k) if (slots[(size_t) k].used) { active = k; break; } }
        relabel();
        ++generation;
    }

    int countUsed() const { int n = 0; for (auto& s : slots) n += s.used ? 1 : 0; return n; }
    Slot& slot (int i) { return slots[(size_t) i]; }

    /** Ganancia fija de un lugar: nivel de la mas baja - su nivel (<= 0 dB). */
    float gainDbFor (int i) const
    {
        if (i < 0 || i >= kSlots) return 0.0f;
        if (frozen.load()) return slots[(size_t) i].frozenGainDb.load();
        const float me = slots[(size_t) i].levelDb.load();
        if (me <= (float) kFloorDb + 1.0f) return 0.0f;
        float lo = 1.0e9f;
        for (auto& s : slots) if (s.used && s.levelDb.load() > (float) kFloorDb + 1.0f) lo = std::fmin (lo, s.levelDb.load());
        return lo > 1.0e8f ? 0.0f : std::fmin (0.0f, lo - me);
    }

    void setFrozen (bool f)
    {
        if (f) for (int i = 0; i < kSlots; ++i) { frozen = false; slots[(size_t) i].frozenGainDb = gainDbFor (i); }
        frozen = f;
    }

    void restartMeasure() { ++measureEpoch; frozen = false; }

    void shuffleLetters()
    {
        std::array<int, kSlots> idx {}; int n = 0;
        for (int i = 0; i < kSlots; ++i) if (slots[(size_t) i].used) idx[(size_t) n++] = i;
        std::mt19937 g (std::random_device{}());
        std::shuffle (idx.begin(), idx.begin() + n, g);
        for (int p = 0; p < n; ++p) slots[(size_t) idx[(size_t) p]].letter = p;
        ++generation;
    }

    /** Lugar que tiene la letra en la posicion p, o -1. */
    int slotAtLetter (int p) const
    {
        for (int i = 0; i < kSlots; ++i) if (slots[(size_t) i].used && slots[(size_t) i].letter.load() == p) return i;
        return -1;
    }

    std::atomic<int> active { -1 };
    std::atomic<bool> frozen { false };
    std::atomic<int> measureEpoch { 0 };
    std::atomic<bool> windowMode { false };      // false: mide mientras suena; true: ventana de 10 s
    std::atomic<int> generation { 0 };

private:
    void relabel()
    {
        int p = 0;
        for (int i = 0; i < kSlots; ++i) if (slots[(size_t) i].used) slots[(size_t) i].letter = p++;
    }
    std::array<Slot, kSlots> slots;
};
} // namespace ub
