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
