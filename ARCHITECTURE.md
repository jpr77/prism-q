# ARCHITECTURE — PRISM Q

## Visión general

```
             ┌──────────────────────── Hilo de audio (tiempo real) ────────────────────────┐
 entrada ──► │ PluginProcessor ─► AudioEngine ─┬─ FilterEngine (IIR SVF 64-bit, fase mínima) │ ─► salida
             │        │                         └─ LinearPhaseEngine (FIR particionado)      │
             │        │                 Auto gain · Original (crossfade) · Medidores          │
             │        └─► FIFO lock-free ─► SpectrumAnalyzer (UI)                             │
             └──────────────────────────────────────────────────────────────────────────────┘
                     ▲ atómicos (APVTS)                 ▲ IR nuevo (cola lock-free de JUCE)
             ┌───────┴──────── Hilo de mensajes ─┐ ┌────┴──── Hilo de fondo ─────────────────┐
             │ PluginEditor (UI), StateManager,   │ │ FirDesigner (diseño de FIR de fase      │
             │ UndoManager                        │ │ lineal), en Fases 2+: análisis, IA      │
             └────────────────────────────────────┘ └─────────────────────────────────────────┘
```

## Módulos

| Módulo | Ubicación | Depende de JUCE | Fase | Responsabilidad |
|---|---|---|---|---|
| FilterEngine | `src/core/Svf.*`, `src/core/EqBand.*`, `src/core/FilterEngine.*` | No | 1 | Filtros SVF (Simper/TPT) en double, 6 tipos, pendientes 6–96 dB/oct, enrutamiento Stereo/L/R/Mid/Side por banda, suavizado de parámetros a tasa de control, crossfade al activar/cambiar tipo |
| ResponseMath | `src/core/Response.*` | No | 1 | Respuesta en frecuencia exacta (analítica) de cada banda y de la curva total; base del gráfico, del auto gain y del diseño FIR |
| FirDesigner (parte de AudioEngine) | `src/core/FirDesigner.*` | No | 1 | FIR simétrico (fase lineal) a partir de la magnitud objetivo; fuera del hilo de audio |
| LoudnessMatcher | `src/core/AutoGain.*` | No | 1 (curva) / 4 (señal) | Fase 1: compensación estimada desde la curva (ruido rosa con ponderación K de BS.1770). Fase 4: basado en la señal |
| AudioEngine | `src/plugin/AudioEngine.*` | Sí | 1 | Orquesta IIR/FIR, latencia, Original, auto gain, transiciones de modo |
| SpectrumAnalyzer | `src/plugin/SpectrumAnalyzer.*` | Sí | 1 (tiempo real) / 2 (offline) | Analizador pre/post en la UI |
| StateManager | `src/plugin/Parameters.*` | Sí | 1 | Definición de parámetros (APVTS), versión de estado, Undo/Redo |
| PluginProcessor / PluginEditor | `src/plugin/` | Sí | 1 | Integración con el host, UI |
| AnalysisRecorder | `src/plugin/AnalysisRecorder.*` | Sí | 2 | Captura de la entrada en el hilo de audio, sin asignaciones |
| AnalysisController | `src/plugin/AnalysisController.*` | Sí | 2 | Escuchar → analizar (hilo de fondo) → resumen; guardado en el proyecto |
| SpectrumAnalyzer (offline) | `src/analysis/SpectralAnalysis.*` | No | 2 | Espectro multirresolución con percentiles, descriptores, HPSS, ataques, dinámica, ruido, estéreo, indicadores locales |
| PsychoacousticEngine | `src/analysis/Loudness.*`, `PitchTracker.*`, `Resampler.*` | No | 2 | BS.1770-4/LRA, YIN, remuestreo sinc-Kaiser |
| ResonanceDetector | `src/analysis/ResonanceDetector.*` | No | 2 | Resonancias persistentes que no son armónicos |
| InstrumentClassifier | `src/analysis/VggTagger.*`, `InstrumentClassifier.*` | No | 2 | musicnn MTT_vgg nativo en C++ + fusión con descriptores |
| AnalysisEngine | `src/analysis/AnalysisEngine.*` | No | 2 | Orquestación y detección de problemas según el instrumento |
| EQOptimizer | `src/analysis/EqOptimizer.*` | No | 3 | Ajuste de pocas bandas a una curva objetivo: coste multiobjetivo (error ponderado por energía, ganancia, nº de filtros, complejidad, daño tímbrico), Nelder–Mead sobre la respuesta exacta |
| CandidateGenerator | `src/analysis/CandidateGenerator.*` | No | 3 | Tres propuestas independientes A/B/C (objetivo, límites y nombre por familia), puntuaciones, descripción y cambio de sonoridad estimado |
| Banco de propuestas | `tools/bench/` (`prism_bench`) | No | 5 | Compara el generador actual con la copia congelada de la Fase 3 (`tools/bench/phase3`) y con variantes sin cada mejora; prepara el kit de escucha a ciegas |
| CompareSlots | `src/plugin/CompareSlots.h` | No (solo atómicos) | 3 | Curvas A/B/C y compensación de sonoridad para el hilo de audio, sin bloqueos (doble banco) |
| ProposalController | `src/plugin/ProposalController.*` | Sí | 3 | Genera propuestas en segundo plano, escucha comparativa, modo ciego, aplicar con deshacer |
| ProposalPanel | `src/plugin/ui/ProposalPanel.*` | Sí | 3 | Tarjetas A/B/C, Original, A ciegas, Aplicar |
| DynamicEQ | `src/core/` | No | 4 | Ganancia dinámica por banda |
| InstanceCommunication | `src/plugin/` | Sí | 5 | Registro compartido entre instancias del mismo proceso |
| ReferenceAnalyzer | `src/analysis/` | Parcial | 6 | Referencias WAV/FLAC/MP3, separación de fuentes |
| Testing | `tests/core`, `tests/plugin`, `tools/validation` | — | 1+ | Pruebas automáticas y validación en Python/SciPy |

## Decisiones clave del DSP (detalle en docs/DECISIONS.md)
- **Topología SVF (Andrew Simper, Cytomic, trapezoidal)** en lugar de biquads en forma directa: estable
  bajo modulación rápida, bajo ruido numérico en graves y su respuesta es exactamente la del prototipo
  analógico transformado por bilineal con pre-warping, lo que permite calcularla en forma cerrada.
- **Suavizado a tasa de control**: frecuencia (dominio log), ganancia (dB) y Q (log) se suavizan con
  una constante de ~20 ms; los coeficientes se recalculan cada 16 muestras solo mientras hay movimiento.
  El contador es absoluto, por lo que el resultado es independiente del tamaño de bloque del host.
- **Fase lineal**: FIR simétrico diseñado por muestreo en frecuencia (malla 4×, ventana Tukey) a partir de
  la respuesta exacta; se carga en `juce::dsp::Convolution` (particionado no uniforme, cambio de IR con
  crossfade interno). Latencia = (N−2)/2 muestras, reportada al host; el camino "Original" se retrasa igual.
- **Sin limitador ni clipper**: el motor IIR trabaja en double y no satura internamente. El medidor de salida
  marca clipping; el usuario decide.

## Hilos
- Audio: solo `processBlock`. Sin asignaciones (verificado por prueba).
- Mensajes: UI, cambio de latencia (vía `AsyncUpdater`), Undo/Redo.
- Fondo: diseño de FIR; análisis e inferencia del modelo (hilo propio, prioridad baja).

## Portabilidad
Todo el código es C++20 estándar + JUCE. Windows x64 es el objetivo principal (MSVC 2022);
la compilación Linux se usa para CI y pruebas; macOS (AU/VST3) requiere solo añadir el formato en CMake.
