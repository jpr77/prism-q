# ROADMAP — PRISM Q

Cada fase termina con: compilación funcional, pruebas automáticas en verde y documentación.

| Fase | Contenido | Estado |
|---|---|---|
| 1 | Motor DSP (24 bandas, 6 tipos, pendientes, estéreo/L/R/Mid/Side, fase mínima y lineal, suavizado, auto gain por curva), interfaz con gráfico y analizador, Undo/Redo, VST3 | **Completa** (Linux; Windows vía CI) |
| 2 | Captura + análisis en segundo plano: espectro multirresolución, BS.1770/LRA, YIN, transientes (HPSS), estéreo, ruido, ResonanceDetector (armónicos vs. resonancias), InstrumentClassifier (musicnn MTT_vgg nativo + reglas acústicas), panel de resultados y corrección manual | **Completa** (Linux; Windows vía CI) |
| 3 | EQOptimizer multiobjetivo + CandidateGenerator (3 curvas independientes A/B/C, nombres por instrumento), comparación A/B/C/Original a igual sonoridad, ciego, aplicar con deshacer, modo Simple/Avanzado | **Completa** (Linux; Windows vía CI) |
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

## Fase 3 — criterios de salida
- [x] Optimizador con respuesta exacta del filtro: reproduce una curva conocida (error RMS 0,14 dB con 3 filtros) y usa menos filtros cuando se encarece cada filtro.
- [x] Tres propuestas con objetivos, límites y nombres propios por familia; distancia mínima entre ellas ≥ 0,8 dB en el caso de prueba; deterministas.
- [x] Comparación A/B/C/Original a igual sonoridad medida con BS.1770 (peor diferencia 0,08 LU) y sin asignaciones en el hilo de audio.
- [x] Aplicar como una sola acción deshacible; comparación a ciegas con voto guardado en el proyecto; modo Simple/Avanzado.
- [ ] Prueba auditiva ciega con usuarios (Fase 7).
