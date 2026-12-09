# ROADMAP — PRISM Q

Cada fase termina con: compilación funcional, pruebas automáticas en verde y documentación.

| Fase | Contenido | Estado |
|---|---|---|
| 1 | Motor DSP (24 bandas, 6 tipos, pendientes, estéreo/L/R/Mid/Side, fase mínima y lineal, suavizado, auto gain por curva), interfaz con gráfico y analizador, Undo/Redo, VST3 | **Completa en Linux; build Windows vía CI pendiente de ejecutar** |
| 2 | SpectrumAnalyzer offline multirresolución, PsychoacousticEngine (bandas ERB/Bark, sonoridad BS.1770), ResonanceDetector (separación armónicos vs. resonancias), InstrumentClassifier (ONNX Runtime + modelo abierto) | Pendiente |
| 3 | EQOptimizer multiobjetivo + CandidateGenerator (3 curvas independientes A/B/C, nombres por instrumento), comparación A/B/C/Original, ciego, intensidad 0–150 % | Pendiente (intensidad ya existe desde Fase 1) |
| 4 | DynamicEQ por banda, LoudnessMatcher basado en señal real, protección de transientes | Pendiente |
| 5 | InstanceCommunication (memoria compartida entre instancias del mismo proceso), detección de conflictos, propuestas complementarias con autorización | Pendiente |
| 6 | ReferenceAnalyzer (WAV/FLAC/MP3), separación de fuentes (Demucs vía ONNX, opcional y en segundo plano) | Pendiente |
| 7 | Optimización (SIMD), pruebas auditivas ciegas, instalador Windows, firma | Pendiente |

## Fase 1 — criterios de salida
- [x] Núcleo DSP sin JUCE con pruebas: respuesta en frecuencia vs. analítica, estabilidad,
      invariancia al tamaño de bloque, sin clics, sin asignaciones en el hilo de audio,
      identidad bit a bit, fase lineal (simetría y error de magnitud), auto gain, CPU.
- [x] Plugin JUCE (VST3 + Standalone) que compila (Linux); pluginval nivel 10 OK.
- [x] Pruebas de integración del procesador (latencia reportada = medida, estado, sesiones largas, múltiples instancias).
- [x] Interfaz: curva interactiva, analizador pre/post, panel de banda, medidores, Undo/Redo, redimensionable.
- [ ] Build Windows x64: workflow listo (`.github/workflows/build.yml`), falta ejecutarlo en GitHub o en un PC con Visual Studio 2022.
