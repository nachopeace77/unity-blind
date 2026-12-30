// Unity Blind Pro - Peace Audio Labs
// Mediciones de nivel. Sin dependencias de JUCE (se prueban aparte en Tests/).
//
//  RMS "Samply" (por defecto): la misma regla de UnityLink Studio. Promedio de la energia de
//    todas las muestras de todos los canales juntos, en dBFS puro, sin gate y sin compensacion:
//       rms = 20*log10( sqrt( sum(x^2 de L y R) / (muestras de L + muestras de R) ) )
//  RMS "AES17": la lectura de Peace Monitor y bx_meter = RMS Samply + 3.0103 dB (un seno marca su pico).
//    La medicion es la misma: solo cambia el numero que se muestra.
//  LUFS integrado: ITU-R BS.1770-4 / EBU R128 con la regla de UnityLink Studio: filtro K con los
//    coeficientes exactos recalculados para la frecuencia del archivo, bloques de 400 ms con 75 %
//    de solape (tramos de 100 ms), gate absoluto -70 LUFS y gate relativo -10 LU.
//  Pico: maximo valor absoluto de muestra (dBFS). Dinamica = pico - RMS AES17 (como Peace Monitor).
#pragma once

#include <cmath>
#include <cstdint>
#include <vector>
#include <algorithm>

namespace ub
{
constexpr double kPi = 3.14159265358979323846;   // M_PI no existe en Windows (MSVC)
constexpr double kAesOffsetDb = 3.0103;
constexpr double kFloorDb = -100.0;

inline double powerToDb (double p) noexcept   { return p > 0.0 ? std::max (kFloorDb, 10.0 * std::log10 (p)) : kFloorDb; }
inline double gainToDb (double g) noexcept    { return g > 0.0 ? std::max (kFloorDb, 20.0 * std::log10 (g)) : kFloorDb; }
inline double dbToGain (double db) noexcept   { return std::pow (10.0, db / 20.0); }

struct Measurement
{
    double rmsDb  = kFloorDb;   // RMS Samply (dBFS puro)
    double lufs   = kFloorDb;   // LUFS integrado
    double peakDb = kFloorDb;   // pico de muestra
    bool valid = false;

    double rmsAesDb() const noexcept   { return rmsDb > kFloorDb ? rmsDb + kAesOffsetDb : kFloorDb; }
    /** Dinamica (factor de cresta) = pico - RMS AES17, en dB. Un seno marca 0. */
    double dynamicDb() const noexcept  { return valid ? peakDb - rmsAesDb() : 0.0; }
};

/** Filtro K de BS.1770-4 (estante de agudos + pasa-altos), coeficientes exactos para fs. */
struct KFilter
{
    double sb0, sb1, sb2, sa1, sa2;     // estante
    double ha1, ha2;                    // pasa-altos (b = 1, -2, 1)
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0, z1 = 0, z2 = 0;

    explicit KFilter (double fs)
    {
        double f0 = 1681.974450955533, G = 3.999843853973347, Q = 0.7071752369554196;
        double K = std::tan (kPi * f0 / fs);
        const double Vh = std::pow (10.0, G / 20.0), Vb = std::pow (Vh, 0.4996667741545416);
        double a0 = 1.0 + K / Q + K * K;
        sb0 = (Vh + Vb * K / Q + K * K) / a0;
        sb1 = 2.0 * (K * K - Vh) / a0;
        sb2 = (Vh - Vb * K / Q + K * K) / a0;
        sa1 = 2.0 * (K * K - 1.0) / a0;
        sa2 = (1.0 - K / Q + K * K) / a0;
        f0 = 38.13547087602444; Q = 0.5003270373238773; K = std::tan (kPi * f0 / fs);
        a0 = 1.0 + K / Q + K * K;
        ha1 = 2.0 * (K * K - 1.0) / a0;
        ha2 = (1.0 - K / Q + K * K) / a0;
    }

    inline double process (double x) noexcept
    {
        const double y = sb0 * x + sb1 * x1 + sb2 * x2 - sa1 * y1 - sa2 * y2;
        x2 = x1; x1 = x;
        const double z = y - 2.0 * y1 + y2 - ha1 * z1 - ha2 * z2;
        y2 = y1; y1 = y; z2 = z1; z1 = z;
        return z;
    }
};

/** Mide un tramo [start, start+len) de un audio de 'numCh' canales a frecuencia fs. */
inline Measurement measure (const float* const* ch, int numCh, int64_t start, int64_t len, double fs)
{
    Measurement m;
    if (numCh <= 0 || len <= 0 || fs <= 0) return m;

    // RMS Samply + pico
    double sumSq = 0.0; float pk = 0.0f;
    for (int c = 0; c < numCh; ++c)
    {
        const float* d = ch[c] + start;
        for (int64_t i = 0; i < len; ++i)
        {
            const double x = d[i];
            sumSq += x * x;
            pk = std::max (pk, std::abs (d[i]));
        }
    }
    const double n = (double) len * (double) numCh;
    m.rmsDb = sumSq > 0.0 ? 20.0 * std::log10 (std::sqrt (sumSq / n)) : kFloorDb;
    m.peakDb = gainToDb (pk);

    // LUFS integrado (regla de UnityLink Studio)
    const int64_t hop = (int64_t) std::llround (0.1 * fs);
    const int64_t block = 4 * hop;
    if (len >= block)
    {
        const int64_t nSegs = (len + hop - 1) / hop;
        const int64_t nBlocks = (len - block) / hop + 1;
        std::vector<double> blockPow ((size_t) nBlocks, 0.0);
        std::vector<double> segs ((size_t) nSegs);
        for (int c = 0; c < numCh; ++c)
        {
            std::fill (segs.begin(), segs.end(), 0.0);
            KFilter k (fs);
            const float* d = ch[c] + start;
            for (int64_t i = 0; i < len; ++i)
            {
                const double z = k.process (d[i]);
                segs[(size_t) (i / hop)] += z * z;
            }
            for (int64_t b = 0; b < nBlocks; ++b)
                blockPow[(size_t) b] += (segs[(size_t) b] + segs[(size_t) b + 1] + segs[(size_t) b + 2] + segs[(size_t) b + 3]) / (double) block;
        }
        auto loud = [] (double p) { return p > 0.0 ? -0.691 + 10.0 * std::log10 (p) : kFloorDb; };
        std::vector<double> absG;
        for (double p : blockPow) if (loud (p) > -70.0) absG.push_back (p);
        if (! absG.empty())
        {
            double mean = 0.0; for (double p : absG) mean += p; mean /= (double) absG.size();
            const double rel = loud (mean) - 10.0;
            double sum = 0.0; int cnt = 0;
            for (double p : absG) if (loud (p) > rel) { sum += p; ++cnt; }
            m.lufs = cnt > 0 ? loud (sum / cnt) : loud (mean);
        }
    }
    m.valid = true;
    return m;
}

/** Probabilidad de acertar k o mas de n intentos adivinando (binomial con p = 0.5). */
inline double abxPValue (int correct, int trials)
{
    if (trials <= 0) return 1.0;
    double p = 0.0;
    for (int k = correct; k <= trials; ++k)
    {
        double c = 1.0;   // n sobre k
        for (int i = 1; i <= k; ++i) c = c * (double) (trials - k + i) / (double) i;
        p += c;
    }
    return std::min (1.0, p / std::pow (2.0, trials));
}
} // namespace ub
