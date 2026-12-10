// PRISM Q — SpectrumAnalyzer offline: espectro multirresolución con estadísticas robustas,
// descriptores tímbricos, transientes (HPSS + flujo espectral), dinámica, ruido y estéreo.
#pragma once

#include <vector>

namespace prism::analysis
{
/** Malla logarítmica de 1/24 de octava entre 20 Hz y min(20 kHz, 0.45·fs). */
struct LogGrid
{
    std::vector<double> freqs;
    static LogGrid make (double sampleRate);
};

struct BandEnergy // fracción de energía (0–1) por zona
{
    double sub = 0, bass = 0, lowMid = 0, mid = 0, upperMid = 0, presence = 0, brilliance = 0;
};

struct SpectralProfile
{
    LogGrid grid;
    // Espectro de largo plazo por punto de la malla (dB re seno a 0 dBFS, por 1/24 oct)
    std::vector<float> meanDb, medianDb, p90Db, p10Db;
    // Espectro de largo plazo suavizado a 1/3 oct (para gráficos y detección de zonas)
    std::vector<float> smoothDb;

    // Descriptores tímbricos (sobre frames activos)
    double centroidHz = 0, rolloffHz = 0, flatness = 0, bandwidthHz = 0;
    double centroidStdHz = 0;  // variación espectral en el tiempo
    double fluxMean = 0, fluxStd = 0;
    BandEnergy bands;
    double lowEnergyRatio = 0; // energía < 150 Hz / total
    double highEnergyRatio = 0; // energía > 5 kHz / total

    // Inclinación global (dB/oct, Theil–Sen) y desviaciones LOCALES por zona: exceso medio sobre la forma
    // amplia del propio espectro (mediana en ±1 oct), solo dentro del ancho de banda activo.
    std::vector<float> localDevDb; // por punto de la malla
    double tiltDbPerOct = 0;
    double devBass = 0, devLowMid = 0, devMid = 0, devPresence = 0, devSibilance = 0, devAir = 0;

    // Transientes y percusividad
    double percussiveRatio = 0; // energía percusiva / total (HPSS, núcleo armónico de ±0,2 s)
    double transientEnergy = 0; // fracción de energía en los 60 ms posteriores a cada ataque
    double onsetRate = 0;       // ataques por segundo de audio activo
    double attackMs = 0;        // mediana de tiempo de ataque (10 %→90 %)
    double decayMs = 0;         // mediana de caída de -20 dB tras el pico
    double isolatedDecayRatio = 0;   // fracción de golpes que se extinguen antes del siguiente evento
    double onsetTimbreSpreadOct = 0; // desviación del centroide entre golpes (octavas): batería completa vs. pieza única
    std::vector<double> onsetTimes;

    // Dinámica y ruido
    double peakDbfs = -144, truePeakApproxDbfs = -144, rmsDbfs = -144, crestDb = 0;
    double dynamicRangeDb = 0;  // percentil 95 - percentil 10 de RMS de 50 ms (frames activos)
    double noiseFloorDbfs = -144;
    double activeSeconds = 0;
    double activeSpanSeconds = 0; // del primer al último frame activo
    double sibilanceIndexDb = 0; // picos de energía 5–10 kHz sobre su mediana (p95 - p50)

    // Estéreo
    bool stereo = false;
    double correlation = 1.0;   // -1..1
    double widthRatio = 0.0;    // energía Side / Mid
    double balanceDb = 0.0;     // L - R
    std::vector<float> bandWidthRatio; // por octava (63 Hz…16 kHz), Side/Mid
    std::vector<double> octaveCenters;
};

SpectralProfile analyzeSpectrum (const std::vector<float>& left, const std::vector<float>& right, double sampleRate);

} // namespace prism::analysis
