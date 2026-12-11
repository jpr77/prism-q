# PRISM Core — especificación (borrador inicial, 11-12-2026)

**Estado:** pendiente como librería separada (fase 12). Hoy el núcleo compartible ya existe dentro de PRISM Q y se
extraerá de forma incremental y reversible, sin duplicar DSP:
- `src/core` (`prism_core`): DSP sin JUCE, probado de forma aislada. Contiene SVF, bandas, EQ dinámico, FIR de
  fase lineal, FFT y auto gain.
- `src/analysis` (`prism_analysis`): análisis, clasificador, optimizador, propuestas y perfil de nivel.

**Reglas que debe cumplir:**
- Interfaces `prepare/reset/process` con latencia y cola explícitas.
- Estados versionados.
- Sin asignaciones ni bloqueos en `process`.
- Pruebas por módulo.
- Cada producto (PRISM Q, PRISM Master) lo enlaza de forma estática y se instala sin depender del otro.

**Primeros candidatos a módulos compartidos de PRISM Master:**
- el motor paramétrico y dinámico (`FilterEngine`/`EqBand`);
- la medición BS.1770 (`Loudness`, hoy offline);
- el optimizador;
- el perfil de nivel.
