# ROADMAP — PRISM Q

Cada fase termina con: compilación funcional, pruebas automáticas en verde y documentación.

| Fase | Contenido | Estado |
|---|---|---|
| 1 | Motor DSP (24 bandas, 6 tipos, pendientes, estéreo/L/R/Mid/Side, fase mínima y lineal, suavizado, auto gain por curva), interfaz con gráfico y analizador, Undo/Redo, VST3 | **Completa** (Linux; Windows vía CI) |
| 2 | Captura + análisis en segundo plano: espectro multirresolución, BS.1770/LRA, YIN, transientes (HPSS), estéreo, ruido, ResonanceDetector (armónicos vs. resonancias), InstrumentClassifier (musicnn MTT_vgg nativo + reglas acústicas), panel de resultados y corrección manual | **Completa** (Linux; Windows vía CI) |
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

## Fase 2 — criterios de salida
- [x] Grabación desde el hilo de audio sin asignaciones (verificado) y análisis en hilo de fondo.
- [x] Etiquetador preentrenado ejecutado localmente, paridad con TensorFlow ≤ 5e-7.
- [x] Sonoridad conforme a EBU Tech 3341/3342 (error ≤ 0,03 LU).
- [x] Resonancias distinguidas de armónicos en pruebas con respuesta conocida.
- [x] Clasificación de 21 categorías con confianza y corrección manual; resultado guardado en el proyecto.
- [x] pluginval nivel 10 OK con el análisis integrado.
- [ ] Evaluación de la clasificación con un conjunto etiquetado amplio e independiente (pendiente de datos).
