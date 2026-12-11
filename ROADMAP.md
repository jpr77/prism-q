# ROADMAP — PRISM Q

Cada fase termina con: compilación funcional, pruebas automáticas en verde y documentación.

| Fase | Contenido | Estado |
|---|---|---|
| 1 | Motor DSP (24 bandas, 6 tipos, pendientes, estéreo/L/R/Mid/Side, fase mínima y lineal, suavizado, auto gain por curva), interfaz con gráfico y analizador, Undo/Redo, VST3 | **Completa** (Linux; Windows vía CI) |
| 2 | Captura + análisis en segundo plano: espectro multirresolución, BS.1770/LRA, YIN, transientes (HPSS), estéreo, ruido, ResonanceDetector (armónicos vs. resonancias), InstrumentClassifier (musicnn MTT_vgg nativo + reglas acústicas), panel de resultados y corrección manual | **Completa** (Linux; Windows vía CI) |
| 3 | EQOptimizer multiobjetivo + CandidateGenerator (3 curvas independientes A/B/C, nombres por instrumento), comparación A/B/C/Original a igual sonoridad, ciego, aplicar con deshacer, modo Simple/Avanzado | **Completa** (Linux; Windows vía CI) |
| 4 | Control manual profesional y experiencia híbrida: edición gráfica completa, Band Pass, activar/desactivar, selección múltiple, valores exactos, personalización de propuestas, bloqueo de bandas, Band Solo, deshacer por gesto, auto gain sobre la señal | **Completa** (Linux; Windows vía CI) |
| 5 | Inteligencia musical y psicoacústica de las propuestas: hallazgos nasal y brillo, ruido de fondo corregido, intenciones adaptativas, estrategia conservadora, explicaciones, banco de evaluación frente a la Fase 3 y kit de escucha a ciegas | **Completa** (Linux; Windows vía CI) |
| 5.1 | Auditoría y estabilización: especificación maestra, línea base congelada, matrices Pro-Q 4/smart:EQ 4/Ozone 12/Synkopa, plan de validación | **Completa** (rama `fase6-dynamic-eq`) |
| 6 | EQ dinámico por banda: detector, umbral/rango/ratio/ataque/liberación, integración con A/B/C y decisión automática estática/dinámica | **v1 implementada y probada** (rama); falta sidechain externo, expansión descendente y validación en CI y perceptual |
| 6B | DSP profesional: Nyquist, Tilt/All Pass/Brickwall, Natural Phase, fase lineal avanzada (incluida la dinámica) | Pendiente |
| 6C | Dinámica espectral | Pendiente |
| 7 | Intelligent Mix Network: comunicación entre instancias, enmascaramiento, coordinación, rollback | Pendiente |
| 8 / 8B | Reference Intelligence (EQ Match, perfiles) / Auto Adaptive, Lock & Reoptimize, Quick/Advanced/Deep | Pendiente |
| 9 | Carácter (saturación opcional validada) | Pendiente |
| 10 | UX profesional | Pendiente |
| 11 | PRISM Q Professional: rendimiento, compatibilidad (CLAP), candidato de lanzamiento | Pendiente |
| 12 | PRISM Core como librería compartida | Pendiente |
| 13–15 | PRISM Master (Essential, Advanced, Intelligent Mastering, Professional) | Pendiente |
| 16–17 | Integración de la suite y compilación, validación y entrega finales | Pendiente |

La numeración anterior (fases 6–9 de la versión inicial del ROADMAP) queda absorbida por esta secuencia
(`MASTER_SPEC.md` §15).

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
- [ ] Prueba auditiva ciega con usuarios (Fase 9).

## Fase 4 — criterios de salida
- [x] Band Pass validado contra RBJ y SciPy; estabilidad en 1008 combinaciones extremas.
- [x] Arrastre (una o varias bandas), rueda y valores escritos = una acción de deshacer cada uno (probado con eventos de ratón sobre el gráfico real).
- [x] Sesión real de la Fase 3 abre sin pérdidas.
- [x] Bloqueo, personalización conservada, restauración, "tu versión" a igual sonoridad, persistencia.
- [x] Band Solo sin subida de nivel, sin saltos y sin asignaciones; auto gain sobre la señal analizada.
- [x] pluginval nivel 10.

## Fase 5 — criterios de salida
- [x] Auditoría documentada (docs/PHASE5_AUDIT.md) y banco reproducible frente al algoritmo de la Fase 3 congelado.
- [x] Cada mejora medida por separado; lo que no mostró beneficio (ponderación ERB, cambios del detector de resonancias) no se adoptó.
- [x] Explicaciones derivadas de la curva final; estrategia conservadora con confianza baja.
- [x] Silencio rechazado; señal 30 dB más baja → mismas propuestas; pico tras igualar sonoridad +1,2 dB de media.
- [x] Kit de escucha a ciegas a −23 LUFS preparado.
- [ ] Resultados de la escucha a ciegas con personas.


## Fase 6 — criterios de salida (v1)
- [x] Criterios definidos antes de medir (`docs/DSP_SPEC.md`) y cumplidos: neutralidad, computador de ganancia
      < 0,1 dB, balística ±25 %, sin clics, estabilidad, invariancia al bloque, 0 asignaciones, CPU.
- [x] Proyectos antiguos sin cambios (migración explícita de parámetros ausentes, D60).
- [x] Decisión automática estática/dinámica verificada con el motor real; abstención en material sano (banco).
- [x] pluginval strictness 10 (Linux, sin red).
- [ ] CI de Windows y Linux en la rama; distribución con macOS.
- [ ] Sidechain externo, expansión descendente, dinámica en fase lineal.
- [ ] Escucha humana (G5).
