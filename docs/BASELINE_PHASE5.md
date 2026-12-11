# Línea base congelada — Fase 5 (11-12-2026)

Referencia verificable a partir de la cual se mide todo cambio posterior. Si una fase nueva altera algo de esta lista,
debe justificarlo y, cuando afecte al sonido de proyectos guardados, migrarlo de forma explícita.

## Identificación
- **Commit:** `32a4f81` (main). Tag local no destructivo `baseline-fase5` (anotado; no se ha publicado).
- **Rama de trabajo nueva:** `fase6-dynamic-eq`. `main` queda intacta hasta validar.
- **Artefactos compilados de esta base** (commit de código idéntico `369175d`; solo cambian archivos de CI/docs):
  ejecución https://github.com/jpr77/prism-q/actions/runs/48665752363
  - Windows x64 VST3: `9a44fdb606bd26996d7b1728da2fb0f41a913383cbc9d07e77c1ea047758d96c`
  - macOS Universal VST3: `b7b39fd1e3dbe3856117ca65511fa1e67766b895e4edc16153da64c0fbc9b768`
  - macOS Universal AU: `2f1e0f15f08a11d00eacdda0d4dd1a5c1703e33193d49a89073aca3539c2bcbc`
  - Linux x64 VST3: `30c38cc9ea0422a1294c049995e046a003f6ab31735279b7665aba5d0a65f626`

## Identificadores que no deben cambiar
- **Plugin:** fabricante `Prsm`, código `Prq1`, BUNDLE_ID `com.prismaudio.prismq`, nombre "PRISM Q", empresa
  "PRISM Audio".
- **Parámetros:** `bNN_on|type|freq|gain|q|slope|place|active` para NN = 01..24, más los globales.
  - En total, 198 parámetros, tal como los cuenta el verificador de Synkopa.
- **Estado:** `kStateVersion = 2`. Árbol `PROPOSALS` con versiones personalizadas, bloqueos y voto ciego.
  - `tests/data/state_phase3.bin` es una sesión real de la Fase 3 que debe seguir abriéndose sin pérdidas.

## Pruebas (ejecución real del 11-12-2026, Linux x86_64, GCC 13, Release, sin red con `unshare -n`)

| Suite | Resultado |
|---|---|
| `prism_core_tests` | 18 pruebas, 0 fallos |
| `prism_analysis_tests` | 24 pruebas, 0 fallos |
| `scipy_validation` (respuesta de los filtros frente a SciPy) | OK |
| `prism_plugin_tests` | 36 pruebas, 0 fallos |
| `ctest` total | 4/4, 84,9 s |

No hay fallos preexistentes. Bajo ASan, la única aserción que falla es el límite de tiempo del análisis
(23,2 s frente a 20 s), por la sobrecarga de la instrumentación (ver SECURITY_AUDIT.md).

### Rendimiento medido en las pruebas (Linux x86_64 del entorno de desarrollo; no es hardware de referencia)

| Medida | Valor |
|---|---|
| CPU, 24 bandas Bell estéreo @48 kHz | 0,67 % de un núcleo |
| CPU, 32 instancias × 8 bandas estéreo @48 kHz | 7,6 % |
| CPU, 16 instancias (4 en fase lineal) | 8,3 % |
| Sesión de 10 min con automatización | 0 asignaciones en `processBlock`; CPU media 1,39 % |
| Latencia en fase lineal | 4095 muestras (reportada = medida) |
| Análisis completo, 20 s estéreo a 48 kHz | 4,3 s |
| Inferencia de musicnn por parche de 3 s | 114 ms |
| Generación de las tres propuestas | 103 ms |

## Propuestas (banco de la Fase 5)
`prism_bench resources/models/mtt_vgg.pqnn <wav> /tmp/bench_baseline.md` se volvió a ejecutar sobre las mismas 11
grabaciones. Las 118 filas de resultados coinciden **exactamente** con `docs/BENCH_PHASE5.md`. Solo cambian los
tiempos en ms, que dependen de la carga de la máquina.

Resumen:
- corrección útil 0,68 dB, frente a 0,64 dB de la Fase 3;
- colateral 1,03 dB, frente a 0,98;
- distancia mínima media entre propuestas 1,54 dB.

Las grabaciones están fuera del repositorio (`tools-dl/wav`), así que este banco no es reproducible por terceros
sin ese material. Ver `VALIDATION_PLAN.md`.

## Funciones presentes en la base (verificadas en el código)
- **24 bandas.** Bell, Low/High Shelf, Low/High Cut (6, 12, 18, 24, 36, 48, 72, 96 dB/oct), Notch, Band Pass.
  Canal Stereo, L, R, M o S.
- **Fase mínima:** SVF de Simper en double, latencia cero.
- **Fase lineal:** FIR con latencia reportada.
- **Controles globales:** intensidad 0–150 %, auto gain y ganancia de salida.
- **Visualización:** analizador pre/post y curva dibujada desde el DSP real.
- **Edición:**
  - undo/redo por gesto;
  - selección múltiple, valores exactos y rueda;
  - solo de banda (Alt), activar/desactivar y bloqueo.
- **Interfaz:** modos Simple/Avanzado, redimensionable, historial.
- **Análisis:** espectro multirresolución, sonoridad BS.1770 y LRA, tonalidad YIN, transientes, estéreo, ruido en
  pausas, resonancias frente a armónicos, y clasificador de 21 categorías (musicnn MTT_vgg nativo + reglas).
- **Propuestas:**
  - optimizador multiobjetivo y propuestas A/B/C con nombres por instrumento;
  - explicaciones derivadas de la curva final;
  - estrategia conservadora con confianza baja.
- **Comparación:** a igual sonoridad, a ciegas, Original y "tu versión".
- **Edición de propuestas:** personalización conservada por propuesta, bloqueos que el optimizador respeta,
  restauración.

**Ausentes en la base** (ver las matrices de diferencias): EQ dinámico, dinámica espectral, Natural Phase, Tilt,
All Pass, Brickwall, pendientes continuas, EQ Match, Sketch, carácter, red entre instancias, CLAP, PRISM Master.
