# PRISM Q frente a FabFilter Pro-Q 4 — matriz de diferencias

**Fuente:** página oficial de producto, consultada el 11-12-2026
(https://www.fabfilter.com/products/pro-q-4-equalizer-plug-in). No muestra número de versión menor.

**Alcance de la comparación:** paridad **funcional**. No se ha comparado el sonido con Pro-Q 4, porque no hay
licencia disponible en este entorno; esa comparación queda pendiente (G5). No se copia código, interfaz ni marca.

**Estados posibles:** implementada · parcial · ausente.
**Prioridad:** P1 = siguiente fase · P2 = antes del candidato de PRISM Q · P3 = extensión.

| Función de Pro-Q 4 | PRISM Q (base `32a4f81`) | Evidencia | Propuesta / algoritmo | Riesgo | Criterio de aceptación | Fase | Prioridad |
|---|---|---|---|---|---|---|---|
| Hasta 24 bandas | implementada | `kMaxBands = 24` | — | — | — | — | — |
| Bell, Notch, Low/High Shelf, Low/High Cut, Band Pass | implementada | `FilterType`, validación SciPy | — | — | — | — | — |
| Tilt Shelf, Flat Tilt | ausente | — | Inclinación de primer orden en cascada con un shelf; Flat Tilt como pendiente constante en dB/oct sobre 20 Hz–20 kHz | Medio | Error < 0,1 dB frente a la curva analítica en 20 Hz–20 kHz | 6B | P2 |
| All Pass | ausente | — | SVF all-pass de 2.º orden | Bajo | \|H\| = 1 ± 1e-9; fase analítica | 6B | P3 |
| Pendientes continuas hasta 96 dB/oct | parcial: 8 pendientes discretas | `kSlopeDbPerOct` | Interpolar entre órdenes enteros con un shelf de compensación; investigar | Alto (precisión, estabilidad) | Pendiente monótona y error < 0,5 dB/oct | 6B | P3 |
| Brickwall LP/HP | ausente | — | Solo en fase lineal (FIR largo); en fase mínima, el máximo es 96 dB/oct, documentado | Medio | Rechazo > 90 dB a 1/6 oct; pre-ringing medido | 6B | P2 |
| Zero Latency | implementada | SVF de Simper | Corregir el warping cerca de Nyquist (6B) | Medio | Error < 0,1 dB hasta 0,45·fs en Bell | 6B | P1 |
| Natural Phase | ausente | — | Respuesta de magnitud y fase analógica de referencia por FIR corto o IIR+corrección | Alto | Magnitud y fase frente al prototipo analógico; latencia documentada | 6B | P2 |
| Linear phase con latencia ajustable | parcial: una resolución | `FirDesigner` + convolución en AudioEngine, 4095 muestras | Varias resoluciones, convolución particionada | Medio | Latencia reportada = medida en todas | 6B | P2 |
| EQ dinámico en Bell y Shelf, attack/release, filtro del sidechain, disparo externo | ausente | — | Ver `DSP_SPEC.md` §Dinámica | Medio | Ver DSP_SPEC | **6** | **P1** |
| Dinámica espectral por frecuencia dentro de la banda | ausente | — | STFT con reconstrucción perfecta, máscara suavizada en tiempo y frecuencia | Alto | Reconstrucción < −100 dB; sin musical noise en las pruebas | 6C | P2 |
| EQ Match frente a otra instancia o señal externa | ausente | — | Diferencia suavizada → ajuste a filtros paramétricos con el optimizador existente | Medio | Error de ajuste y número de bandas; editable | 8 | P2 |
| EQ Sketch | ausente | — | Curva dibujada → `EqOptimizer::fit` (ya existe) | Bajo | Error RMS < 0,5 dB con ≤ 8 bandas | 10 | P2 |
| Carácter Gentle/Warm | ausente | — | Saturación suave opcional con oversampling | Medio | Clean = bit a bit; THD/aliasing medidos | 9 | P3 |
| Analizador pre/post | implementada | EqGraph | Añadir externo, rango, velocidad, resolución, inclinación y freeze | Bajo | — | 10 | P2 |
| Detección de colisiones | ausente | — | Con la red de instancias | Medio | — | 7 | P2 |
| Escalas 3/6/12/30 dB | parcial: `dbRange` fijo | `EqGraph::dbRange` | Selector de escala | Bajo | — | 10 | P2 |
| Lista de instancias | ausente | — | Red local entre instancias | Alto | — | 7 | P2 |
| M/S y L/R por banda | implementada | `Placement` | — | — | — | — | — |
| Surround hasta 9.1.6 | ausente | — | Progresivo; sin certificación Dolby | Alto | — | 11+ | P3 |
| Solo inteligente | parcial: solo de banda por Band Pass | AudioEngine | — | — | — | — | — |
| Spectrum Grab | ausente | — | Bandas desde picos del espectro | Bajo | — | 10 | P2 |
| Auto Gain y Gain Scale | implementada | intensidad 0–150 %, auto gain | — | — | — | — | — |
| Piano roll (notas) | ausente | — | Rejilla de notas en el gráfico | Bajo | — | 10 | P3 |
| Phase Invert | ausente | — | Inversión de polaridad global | Bajo | Bit a bit × −1 | 6B | P3 |
| Copiar/pegar bandas, presets | ausente | — | Presets JUCE (XML) y portapapeles | Bajo | — | 10 | P2 |
| Valor exacto, undo/redo, comparación A/B | implementada | Fase 4 | — | — | — | — | — |
| MIDI Learn | ausente | — | Donde el host lo permita | Medio | — | 10 | P3 |
| Automatización con precisión de muestra | parcial: suavizado por bloque | AudioEngine | Evaluar subbloques | Medio | — | 11 | P3 |
| Redimensionable; pantalla completa | parcial: redimensionable | Editor | Pantalla completa | Bajo | — | 10 | P3 |
| Formatos VST3, AU, CLAP, AAX | parcial: VST3 (Win/mac/Linux), AU (mac), Standalone | Fase anterior | CLAP con clap-juce-extensions (MIT; JUCE 9.0.7 no trae CLAP). AAX: requiere SDK y firma, se evalúa aparte | Medio | clap-validator OK; probado en Synkopa | 11 | P2 |

**Extensiones propias de PRISM, sin equivalente en Pro-Q 4:**
- análisis musical con clasificador;
- propuestas A/B/C explicadas;
- comparación ciega a igual sonoridad;
- bloqueo frente al optimizador;
- estrategia conservadora.
