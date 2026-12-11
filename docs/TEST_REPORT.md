# Informe de pruebas — Fase 1 (2026-12-09)

Entorno: Linux x86-64, GCC 13.3, Release, JUCE 9.0.7 (VST3 SDK 3.8.0). Todas las cifras provienen de
ejecuciones reales (`ctest`, `prism_core_tests`, `prism_plugin_tests`, `validate_filters.py`, pluginval).

## Núcleo DSP (17 pruebas, 0 fallos)
| Medida | Resultado | Criterio |
|---|---|---|
| SVF vs. biquads RBJ independientes (6 tipos × 6 fs × 320 combinaciones) | 1,7e-8 dB | < 1e-6 |
| Respuesta al impulso medida vs. analítica, 44,1–192 kHz | 7,5e-10 dB | < 1e-6 |
| Ganancia exacta en fc (Bell), −3,01 dB en fc (todos los cortes), pendientes 6–96 dB/oct | OK | — |
| Identidad sin bandas / con 24 Bell a 0 dB | bit a bit | bit a bit |
| Invariancia al tamaño de bloque (1…4096, con automatización) | bit a bit | bit a bit |
| Residuo > 6 kHz: salto de ganancia −12→+12 dB | −67,7 dB | < −60 |
| Residuo > 6 kHz: salto de frecuencia 1→4 kHz | −73,8 dB | < −60 |
| Residuo > 6 kHz: desactivar banda / cambio de tipo | −68,7 dB | < −60 |
| THD+N con 24 bandas activas (seno 1 kHz) | −234 dB | < −200 |
| 120 s de automatización aleatoria extrema: salida finita / decaimiento tras silencio | sí / −489 dBFS | finita / < −200 |
| Asignaciones de memoria en `process()` | 0 | 0 |
| FIR fase lineal: error 60 Hz–20 kHz / 25–60 Hz / desviación de fase | 0,0014 dB / 0,042 dB / 2,2e-12 rad | < 0,1 / < 1 / < 1e-6 |
| Matriz M/S en fase lineal | 1,2e-14 dB | < 0,1 |
| CPU: 24 bandas estéreo a 48 kHz | 0,68 % de un núcleo | < 10 % |
| CPU: 32 instancias × 8 bandas | 7,9 % de un núcleo | < 60 % |

## Validación independiente con SciPy
`scipy.signal.bilinear_zpk` con pre-warping, 252 casos: error máximo de magnitud **1,4e-6 dB**, de fase **5,6e-9 rad**.

## Procesador completo (8 pruebas, 0 fallos)
| Medida | Resultado |
|---|---|
| Bell +6 dB medido (5 fs × 3 tamaños de bloque, incluidos bloques mayores que el anunciado) | error 5,5e-5 dB |
| Identidad bit a bit sin bandas | sí |
| Latencia reportada / pico del impulso medido (fase lineal, 48 kHz) | 4095 / 4095 muestras |
| Error de magnitud en fase lineal (procesador, convolución en float) | 0,0014 dB |
| "Original" en fase lineal vs. entrada retrasada | error 0 |
| Banda Side en fase lineal sobre señal Mid pura | 2e-6 dB |
| Estado guardado/restaurado (173 parámetros) | idéntico |
| Bypass del host mantiene la latencia | 4095 muestras |
| 16 instancias (4 en fase lineal) | 9,1 % de un núcleo |
| Sesión de 10 min con automatización y cambios de modo: asignaciones en el hilo de audio | **0** |
| Sesión de 10 min: CPU media del hilo de audio | 1,4 % |

## pluginval (Tracktion), nivel de rigor 10, VST3 Linux
**SUCCESS** (25 grupos de pruebas, incluido el validador oficial de Steinberg; se omitieron las
pruebas de GUI porque no hay pantalla). Log: `docs/pluginval_linux_strictness10.log`.
Defectos encontrados y corregidos gracias a pluginval:
1. Interruptores `AudioParameterBool`: el valor restaurado difería del guardado → ahora son parámetros Off/On cuantizados.
2. Programa por defecto sin nombre (validador de Steinberg) → ahora se llama "Default".

## No verificado todavía
- La compilación y pluginval en Windows (el workflow de CI los ejecuta).
- REAPER, FL Studio, Ableton Live y Cubase en Windows.
- Pruebas auditivas ciegas.

---

# Informe de pruebas — Fase 2 (2026-12-09)

Mismo entorno. 13 pruebas de análisis + 9 de integración del plugin + pluginval. Todas las cifras son de
ejecuciones reales.

## Modelo preentrenado (paridad con la implementación de referencia)
| Medida | Resultado |
|---|---|
| Log-mel C++ vs. librosa | diferencia máx. 2,8e-4 (cuantización float16) |
| Probabilidades C++ vs. TensorFlow (MTT_vgg) | diferencia máx. **4,5e-7** |
| Activaciones pool5 C++ vs. TensorFlow | 3,0e-6 |
| Tiempo por fragmento de 3 s (1 núcleo) | 90–140 ms |

## Psicoacústica y señal
| Medida | Resultado | Referencia |
|---|---|---|
| Sonoridad integrada, EBU Tech 3341 (pruebas 1–3, 44,1/48/96 kHz) | error máx. 0,031 LU | ±0,1 LU |
| LRA, EBU Tech 3342 prueba 1 | 10,0 LU | 10 ± 1 |
| Remuestreo 48→16 kHz: error / rechazo de aliasing | −112 dB / −105 dB | — |
| YIN: error de f0 (55–880 Hz) / falsos positivos en ruido | 0,34 % / 0 % | — |
| Inclinación: ruido blanco / rosa | +2,92 / −0,06 dB/oct | +3 / 0 |
| Indicador de graves con Bell +8 dB @140 Hz (Q 0,7) | +3,5 dB (otras zonas < 0,9 dB) | — |
| Indicador de presencia con Bell +6 dB @3,5 kHz (Q 1) | +3,9 dB | — |
| Ataques por segundo (esperado 4) | 3,95 (batería) / 3,88 (melodía) | — |

## Resonancias frente a armónicos
| Caso | Resultado |
|---|---|
| Melodía + resonancia fija (Bell +12 dB, Q 15, 1,3 kHz) | detectada en **1301 Hz**, +8,9 dB, persistencia 0,79; sin otras |
| Misma melodía sin resonancia | 0 resonancias |
| Nota sostenida (armónicos fijos todo el tiempo) | 0 resonancias; 16 picos identificados como armónicos |

## Clasificación
- Fuentes sintéticas (bombo, caja, hi-hat, 808, bajo): **5/5**.
- Grabaciones reales de los ejemplos de librosa (voces habladas masculinas y femeninas, cuerdas
  orquestales, piano, caja, trompeta, batería con bajo, mezclas pop y jazz, vals): **12/12**, pero
  **son las mismas grabaciones con las que se ajustaron los pesos**, así que esto no mide la precisión.
- Sonidos ajenos sin usar en el ajuste: ballena → Pad 0,77; pájaro → Hi-hat 0,37; perro → Toms 0,40.
  La confianza es baja en los casos erróneos, pero el clasificador no los rechaza.

## Integración en el plugin
| Medida | Resultado |
|---|---|
| Flujo completo Analyze (escucha → análisis → resultado) con hi-hat sintético | Hi-hat, confianza 0,97; 18,2 s analizados en 3,8 s |
| Asignaciones en processBlock durante la escucha | **0** |
| Análisis + corrección manual guardados y restaurados con el proyecto | sí |
| Analyze sin reproducción en el DAW | mensaje claro, sin bloquearse |
| Análisis de 20 s estéreo a 48 kHz (hilo de fondo) | 4,2 s |
| pluginval nivel 10 con el análisis integrado | **SUCCESS** |

# Fase 3 — Propuestas A/B/C

Todas las cifras salen de ejecutar `ctest` (4/4 suites en verde) y pluginval en Linux el 10-12-2026.

## Optimizador (`prism_analysis_tests`)
| Prueba | Resultado |
|---|---|
| Reproducir una curva conocida (campana −6 dB @300 Hz Q 2, campana +3 dB @3 kHz, shelf +2 dB @9 kHz) | error RMS **0,14 dB** con 3 filtros; 1304 evaluaciones; 15 ms |
| Mismo objetivo de 4 campanas con coste por filtro bajo / alto | 4 / 1 filtros (las penalizaciones actúan) |

## Generador de propuestas
| Caso | Resultado |
|---|---|
| Voz sintética con joroba de +6 dB @450 Hz y resonancia de +9 dB @1,3 kHz | A Natural −0,9 / −1,4 dB (2 bandas) · B Cálida −2,1 / −4,7 dB (4) · C Aire y presencia −3,7 / −4,2 dB (4) en 450 Hz / 1,3 kHz |
| Distancia mínima entre propuestas (RMS ponderado por energía) | 1,03 dB |
| Realce por debajo de 90 Hz en voz | ≤ 0,25 dB (solo falda de campanas) |
| Determinismo (misma entrada, dos ejecuciones) | idéntico bit a bit |
| Mezcla de ruido rosa limpio sin hallazgos | A Transparente: 0 bandas; C Energía: 2 bandas |
| Estimación de sonoridad: campana +6 dB sobre la energía / al 50 % / lejos de la energía | +6,00 / +3,00 / +0,17 dB |
| Tiempo de generación de las tres propuestas | 40–100 ms |

En las 13 grabaciones de ejemplo (`prism_analyze`) las propuestas tardan 10–110 ms. Estas grabaciones
se usaron para ajustar los pesos, así que no sirven como evaluación.

## Integración en el plugin (`Proposals_CompareApplyUndoBlind`)
| Medida | Resultado |
|---|---|
| Ruido rosa + resonancia de 1,3 kHz, analizado y forzado a "Voz femenina" | A: resonancia −1,5 dB · B: resonancia −5,8 dB, +3,7 dB @241 Hz · C: resonancia −5,6 dB, +2,1 dB sobre 3 kHz |
| Sonoridad medida (BS.1770) al escuchar A/B/C frente al Original | −16,68 / −16,72 / −16,61 frente a −16,65 LUFS: peor diferencia **0,08 LU** |
| Asignaciones en processBlock durante la comparación y los cambios de propuesta | **0** |
| Aplicar B: bandas resultantes frente a la propuesta | idénticas |
| Deshacer / Rehacer tras aplicar | 0 bandas / 2 bandas (una sola acción) |
| Modo ciego: la posición elegida suena con la propuesta asignada; voto guardado y restaurado del proyecto | sí |
| Propuestas regeneradas al abrir el proyecto | sí |
| pluginval nivel 10 (Linux, sin pruebas de interfaz) | **SUCCESS** |

No verificado: escucha humana de las propuestas, uso con ratón en Windows y en DAWs reales.

# Fase 4 — Control manual

Cifras de la ejecución real del 10-12-2026 (Linux).

## Filtros
| Prueba | Resultado |
|---|---|
| Band Pass frente a biquads RBJ independientes (6 frecuencias de muestreo, 5 frecuencias, 4 Q) | incluido en la máx. diferencia global < 1e-6 dB |
| Validación con SciPy (`bilinear_zpk`), ahora con Band Pass | 279 casos, magnitud 1,4e-6 dB, fase 5,6e-9 rad |
| Band Pass: ganancia en fc / máximo en todo el espectro | 0 dB exactos / ≤ 0 dB |
| Estabilidad: 7 tipos × 6 frecuencias de muestreo × f (10 Hz, 20 Hz, 0,45·fs, 30 kHz) × Q (0,025, 0,707, 40) × ±30 dB al 150 % | 1008 casos, todos finitos; pico ≤ 8,7 × la ganancia analítica máxima (ruido filtrado con Q 40) |
| Intensidad 150 %: campana de 6 dB / 18 dB | 7,5 dB / 20,25 dB (continua en 100 %) |

## Plugin
| Prueba | Resultado |
|---|---|
| Sesión real guardada con la Fase 3 | 4 bandas, intensidad 80 %, salida −1,5 dB, análisis y propuestas restaurados; parámetro nuevo "active" por defecto |
| Arrastre de un nodo con 120 movimientos (eventos de ratón sobre el gráfico real) | **1** acción de deshacer; deshacer devuelve 1000 Hz / 0 dB |
| Ctrl + arrastre | solo cambia la ganancia |
| Selección múltiple (Shift + clic) y arrastre | las dos bandas +2,5 dB, una acción |
| Ráfaga de 6 eventos de rueda | 1 acción |
| Bloqueo + análisis + aplicar | la banda bloqueada no cambia |
| Personalizar A → aplicar B → volver a A | versión personalizada recuperada |
| "Tu versión" frente al Original | −0,03 LU (igual sonoridad) |
| Restaurar banda / deshacer / restaurar todo | correcto |
| Persistencia de bloqueos, propuesta aplicada y versiones personalizadas | correcto |
| Band Solo (44,1 y 96 kHz), banda +6 dB @1 kHz Q 2 | en 1 kHz igual que sin solo (+6,00 dB); 100 Hz −25,9 dB; 10 kHz −26 a −28 dB |
| Activar/desactivar el solo con una sinusoide sonando | pendiente máxima 0,85 × la de la señal (sin saltos) |
| Asignaciones en processBlock con el solo | 0 |
| Auto gain con espectro analizado (campana +6 dB y shelf −4 dB) | sonoridad −0,02 LU respecto a sin curva |
| Band Pass 2 kHz Q 2 en el plugin | 0,00 dB en 2 kHz; −26 dB en 200 Hz |
| Interfaz a 1000×680 (mínimo) y 1240×800 | revisada en capturas; sin solapes tras ajustar la cabecera |

# Fase 5 — Propuestas: análisis y evaluación

Cifras de la ejecución real del 10-12-2026 (Linux). Detalle del banco en `docs/BENCH_PHASE5.md`.

## Pruebas automáticas nuevas
| Prueba | Resultado |
|---|---|
| Ruido de fondo con pausas en silencio digital | −144 dBFS (no medido) y sin indicador de ruido |
| Ruido de fondo con ruido rosa en las pausas | −80 dBFS medido |
| "Nasal" con el mismo espectro: voz y piano sí; vientos, cuerdas y guitarra eléctrica no | correcto |
| Explicaciones de B y C en la voz de prueba mencionan la resonancia de 1,3 kHz y los medios graves | correcto |
| Intención "Cálida" con +5 dB de cuerpo ya presente en 220 Hz | +1,0 dB adaptada frente a +2,9 dB fija; explicación "(reducida: esa zona ya sobresale)" |
| Confianza 0,2 frente a 1,0 | intenciones genéricas, máx. diferencia C−A 3,2 dB frente a 4,7 dB; la resonancia se sigue corrigiendo |
| Suites completas | ctest 4/4 (análisis 24 pruebas, núcleo 18, SciPy, plugin 15) |
| pluginval nivel 10 (Linux, sin pruebas de interfaz) | SUCCESS |

## Banco (resumen)
| Medida | Fase 3 | Fase 5 |
|---|---|---|
| Corrección útil en 6 problemas inyectados (dB) | 0,64 | 0,68 |
| Corrección colateral (dB) | 0,98 | 1,03 |
| Mezcla equilibrada: distancia mínima entre propuestas | 0,00 | 0,84 |
| Grabaciones reales: distancia mínima media / peor (dB) | 1,58 / 0,76 | 1,54 / 0,72 |
| Pico tras igualar sonoridad (media) | +1,18 dB | +1,18 dB |
| Tiempo de generación | 56 ms | 58 ms |
| Silencio | rechazado con mensaje | rechazado con mensaje |
| Misma señal 30 dB más baja | — | propuestas idénticas (0,00 dB) |

No detectado todavía (ambas versiones): dureza y brillo como realces anchos, y una resonancia que coincide con
armónicos de la melodía en la mitad de las notas.


## Fase 6 — EQ dinámico (11-12-2026, rama `fase6-dynamic-eq`, Linux x86_64, GCC 13, Release, `ctest` sin red)

`ctest` 4/4. Recuento por suite:

| Suite | Pruebas |
|---|---|
| Núcleo | 26 (+8 de dinámica) |
| Análisis | 28 (+4) |
| Plugin | 39 (+3) |

pluginval strictness 10 sin red: SUCCESS.

Criterios de `DSP_SPEC.md`, fijados antes de medir:

| Criterio | Medido | Resultado |
|---|---|---|
| 1. Dinámica desactivada = camino de la Fase 5 | igual bit a bit | OK |
| 1. Por debajo del umbral = estática | diferencia 0 (exacta) | OK (< −120 dBFS) |
| 2. Computador de ganancia (27 casos: 3 fs × 3 ratios × 3 rangos) | error máx. 0,004 dB; detector 0,021 dB | OK (< 0,1 dB) |
| 3. Balística: ataque 5/20/50 ms | 5/20/50 ms | OK (±25 %) |
| 3. Balística: liberación 100/400/1000 ms | 95/379/918 ms | OK (±25 %) |
| 4. Sin clics (ataque 1 ms, escalón de 24 dB) | energía > 8 kHz −5,66 dB, frente a −5,68 dB sin dinámica | OK (+0,01 dB) |
| 5. Estabilidad con automatización extrema | finita; cola de −14,8 dBFS a 0 en 10 s | OK (D57) |
| 6. Invariancia al bloque (1/64/512/4096) | diferencia 0 | OK |
| 7. Asignaciones; CPU con 24 Bell dinámicas estéreo @48 kHz | 0; 1,47 % de un núcleo (estáticas: 0,67 %) | OK (< 5 %) |
| 8. Plugin: Bell dinámica a −12 dBFS, umbral −30, rango −8 | −8,00 dB en 1 kHz; −0,00 dB en 5 kHz; 0,00 con umbral 0 | OK |
| 8. Proyecto de la Fase 3 sobre una instancia con dinámica | 0 bandas dinámicas, valores por defecto | OK (D60) |
| 8. Estado y propuestas guardadas | ida y vuelta exacta; banda estática en el formato antiguo de 7 campos | OK |

**Automatización** (`TestDynamicsAdvisor`, verificada procesando el audio con el motor real):

| Caso | Resultado |
|---|---|
| Sibilancia intermitente (6,5 kHz, 150 ms de cada segundo) | Se vuelve dinámica (umbral −25,4 dBFS, rango −6). En la zona: **−4,94 dB con el problema y −0,00 dB sin él**. La banda estática equivalente recorta −4,97 y −2,68 dB |
| El mismo problema constante (p90 − p50 = 1,3 dB) | Sigue estática |
| Sin hallazgo asociado, o resonancia persistente (0,9) | Sigue estática |
| Resonancia ocasional (0,3) | Dinámica |
| Realces y cortes | Nunca se vuelven dinámicos |
| Coste del perfil de nivel, 20 s estéreo a 48 kHz | 0,14 s |

**Banco con grabaciones reales** (`docs/BENCH_PHASE6.md`):
- Las propuestas estáticas son idénticas a las de la Fase 5 (las 118 filas).
- Con el perfil de nivel, solo 1 de 17 grabaciones recibe bandas dinámicas: una mezcla, con sibilancia a 7,3 kHz
  y una resonancia a 326 Hz que varían 5,0 y 3,4 dB más que la señal completa.
- Las voces habladas, la batería y los instrumentos solistas siguen estáticos.
- Es una medida objetiva, no una escucha.

**CI en la rama** (commit `b0a1631`, https://github.com/jpr77/prism-q/actions/runs/48738362580):

| Plataforma | ctest | pluginval strictness 10 | Auditoría del binario |
|---|---|---|---|
| Windows x64 | 4/4 | SUCCESS | sin problemas; commit incrustado |
| Linux x64 | 4/4 sin red | SUCCESS | sin problemas; commit incrustado |

El escaneo de secretos de ese commit también fue correcto. macOS no se ha compilado en esta rama: lo hace el workflow
`distribution`, que se lanza a mano por su coste.

## Parche X11 de JUCE (D63) y distribución tras la Fase 6

**Reproducción local** (`synkopa-plugin-check` @ 5353f418, Xvfb con `-noreset`, VST3 de Linux):

| Servidor X | Sin parche | Con parche |
|---|---|---|
| Limpio | works | works |
| Con `_KDE_NET_WM_WINDOW_TYPE_OVERRIDE` y sin `_NET_WM_WINDOW_TYPE` | **BadAtom, el editor se cierra** (código 2) | works (código 0) |

`ctest` completo sin red con el parche: 4/4.

**CI** (rama `fix-x11-badatom`, commit `9290109`, https://github.com/jpr77/prism-q/actions/runs/48819675563):
- Windows, macOS (Universal) y Linux: `ctest` 4/4 y pluginval SUCCESS. En macOS, auval SUCCEEDED en arm64 y en
  x86_64.
- Synkopa: "works" en Windows y en Linux. La regresión X11 de Linux da código 0.
- Auditoría de los cuatro paquetes: commit incrustado, sin problemas.
- SHA-256:
  - `PRISM-Q-VST3-Windows-x64.zip` `bec32dc0dbe14ed0925fb30f9a4b07c7517dd990a46eef8d129d4d3c01c246fd`
  - `PRISM-Q-VST3-macOS-Universal.zip` `e67bec579c5d245a814a756b72a9a22a7530dd22049c4f7696c4fbd8fe89bad0`
  - `PRISM-Q-AU-macOS-Universal.zip` `3b42f281939af686c7878ba8b3e9e560c42695557f7a46609f784afb385d57ed`
  - `PRISM-Q-VST3-Linux-x64.zip` `233fec643c02466e1c18c3fe64dfea5e1bf97f5748f88b60d3aedb1927ec6e3a`
- Paquete: `PRISM-Q-distribucion-92901090…` (artefacto 16543583252, sin Release pública).

Antes del parche, la ejecución de distribución sobre `main` (`6f90b90`, run 48813058996) pasó en todo salvo en
Synkopa Linux, donde el editor se cerró con `BadAtom`.
