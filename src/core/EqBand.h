// PRISM Q — Una banda del ecualizador en tiempo de ejecución.
// Suavizado de parámetros a tasa de control y crossfade para cambios estructurales.
#pragma once

#include "Svf.h"

namespace prism
{
/** Intervalo de recálculo de coeficientes durante el suavizado (muestras). */
constexpr int kControlInterval = 16;

class EqBand
{
public:
    void prepare (double sampleRate) noexcept;
    void reset() noexcept;

    /** Nuevo objetivo (normalmente una vez por bloque). No asigna memoria. */
    void setTarget (const BandParams& p, double intensity) noexcept;

    /** Se llama cada kControlInterval muestras (contador absoluto). */
    void controlTick() noexcept;

    /** Procesa [start, start+len) de los canales indicados (1 o 2). */
    void process (double* const* ch, int numCh, int start, int len) noexcept;

    bool isActive() const noexcept { return mix > 0.0 || fadeDir > 0; }
    const BandDesign& getDesign() const noexcept { return design; }

    /** Variación dinámica aplicada ahora mismo (dB, incluida la intensidad). 0 si la banda es estática. */
    double getDynamicGainDb() const noexcept { return dynDb * targetIntensity; }
    /** Nivel actual del detector (dBFS); -inf si no hay dinámica. Para la interfaz y las pruebas. */
    double getDetectorLevelDb() const noexcept;
    bool isDynamicRunning() const noexcept { return dynRunning; }

private:
    void applyStructureAndSnap() noexcept;
    void redesign() noexcept;

    void stepInterpolation() noexcept;

    template <bool Simple, bool Dyn>
    void processRange (double* const* ch, int numCh, int start, int len) noexcept;

    bool dynamicsWanted() const noexcept { return target.dynamic && typeSupportsDynamics (structure.type); }
    void updateDetector() noexcept;
    double gainComputer() const noexcept;
    inline void detect (double x) noexcept;      // un canal
    inline void detect (double a, double b) noexcept; // estéreo enlazado (máximo)

    double fs = 48000.0;

    BandParams target;           // objetivo del usuario
    double targetIntensity = 1.0;

    BandParams structure;        // estructura en uso (tipo, pendiente, ubicación)
    bool structureValid = false;

    // Valores suavizados (dominios perceptuales)
    double curLogF = 0.0, curGainDb = 0.0, curLogQ = 0.0;
    double smoothAlpha = 0.0;    // coeficiente de un polo por tick

    double mix = 0.0;            // 0 = seco, 1 = banda completa
    int fadeDir = 0;             // -1 bajando, +1 subiendo, 0 estable
    double fadeStep = 0.0;

    BandDesign design;        // coeficientes en uso (interpolados muestra a muestra)
    BandDesign designFrom, designTo;
    int interpRemaining = 0;   // muestras restantes de interpolación lineal de coeficientes
    SectionState state[kMaxChannels][kMaxSections];

    // Dinámica (Fase 6)
    bool dynRunning = false;      // el detector corre (dinámica activa o Δ volviendo a 0)
    SectionCoeffs detCoeffs;      // filtro del detector (sigue a f y Q suavizadas)
    SectionState detState[kMaxChannels];
    double peak = 0.0;            // retención de pico con caída (liberación)
    double env = 0.0;             // envolvente final (lineal), con el ataque aplicado
    double attCoef = 0.0, relCoef = 0.0;
    double lastAttMs = -1.0, lastRelMs = -1.0;
    double dynDb = 0.0;           // Δ aplicada (sin intensidad)
};

} // namespace prism
