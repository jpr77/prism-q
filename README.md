# PRISM Q — Intelligent Adaptive Equalizer

Ecualizador VST3 con análisis inteligente (en desarrollo por fases). Código, algoritmos e interfaz propios.

**Estado: Fase 6 (EQ dinámico, v1) integrada en `main`.** Fases 1–5 completas. Pulsa **ANALYZE** mientras suena la pista: PRISM Q identifica el
instrumento, mide la señal, detecta problemas y propone **tres ecualizaciones distintas (A/B/C)** con
nombres adaptados al instrumento. Las escuchas a igual sonoridad frente al original, también a ciegas, y
solo la que elijas pasa a las bandas (con deshacer). Desde la Fase 4 se puede personalizar todo a mano (bloquear bandas, escuchar una banda aislada,
restaurar…) y desde la Fase 5 cada propuesta explica qué corrige y por qué, a partir de lo medido. Ver
[ROADMAP.md](ROADMAP.md).

**EQ dinámico (Fase 6, v1).** Cada Bell o shelf puede actuar solo cuando su región suena fuerte (umbral, rango ±,
ratio, ataque, liberación; solo en fase mínima, sin sidechain externo todavía). Las propuestas vuelven dinámica una
banda únicamente cuando el problema medido es intermitente; es una regla basada en mediciones, no un modelo de IA
(`docs/DSP_SPEC.md`).

**Qué falta y qué no se ha probado:** PRISM Master y PRISM Core (la especificación completa está en
[MASTER_SPEC.md](MASTER_SPEC.md)), la escucha humana (no hay pruebas ciegas hechas) y la comparación con otros
ecualizadores. No se afirma que PRISM Q supere a ninguno. El estado real, requisito por requisito, está en
[docs/IMPLEMENTATION_STATUS.md](docs/IMPLEMENTATION_STATUS.md).

**Compilaciones:** el CI compila y prueba en Windows, macOS (VST3 y AU, Apple Silicon e Intel) y Linux, y pasa
pluginval y el verificador de Synkopa. Los binarios **no están firmados ni notarizados** y no hay ninguna Release
publicada; los paquetes están como artefactos del workflow `distribution` (ver [docs/DISTRIBUTION.md](docs/DISTRIBUTION.md)).

![Interfaz Fase 3](docs/img/ui_phase3.png)

## Qué hace hoy
- 24 bandas: Bell, Low Shelf, High Shelf, Low Cut, High Cut (6–96 dB/oct), Notch y Band Pass.
- EQ dinámico por banda (Bell y shelves): umbral, rango, ratio, ataque y liberación.
- Cada banda puede actuar en Stereo, Left, Right, Mid o Side.
- Fase mínima (latencia 0, SVF de 64 bits) o fase lineal (FIR, latencia reportada al host).
- Cambios de parámetros sin clics, intensidad global de 0 a 150 %, auto gain y botón Original
  alineado en tiempo.
- Analizador pre/post en tiempo real, Undo/Redo, interfaz redimensionable.

## Compilar en Windows 11 (x64)
Requisitos: Visual Studio 2022 o posterior (carga de trabajo "Desarrollo para el escritorio con C++"), CMake ≥ 3.22 y Git.

**Lo más sencillo:** doble clic en `build_windows.bat`. Compila, instala el VST3 y te indica dónde está la
versión Standalone. A mano:

```bat
git clone <este-repositorio> prism-q
cd prism-q
cmake -S . -B build -A x64
cmake --build build --config Release --target PrismQ_VST3 PrismQ_Standalone
ctest --test-dir build -C Release --output-on-failure
```

Si `third_party/JUCE` no existe, CMake descarga JUCE 9.0.7 automáticamente.

**Instalar:** copia la carpeta `build\src\plugin\PrismQ_artefacts\Release\VST3\PRISM Q.vst3`
a `C:\Program Files\Common Files\VST3\` y vuelve a escanear los plugins en tu DAW.

**Alternativa sin instalar nada:** el workflow `.github/workflows/build.yml` compila y prueba en cada push y
publica el VST3 de Windows como artefacto. El workflow `distribution` (manual) genera los paquetes de Windows, macOS
y Linux. En un repositorio público los runners estándar de GitHub son gratuitos.

**JUCE:** se usa la 9.0.7 fijada por commit, con un parche de una línea (`patches/juce`, ver D63) que CMake aplica
solo; corrige un cierre del editor en Linux.

## Compilar en Linux (pruebas)
```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build && ctest --test-dir build
./build/prism_dump_response > resp.csv && python3 tools/validation/validate_filters.py resp.csv
```
Si faltan cabeceras X11 opcionales, usa `-DPRISM_LINUX_MINIMAL_X11=ON` y define en `CXXFLAGS`
`-DJUCE_USE_XRANDR=0 -DJUCE_USE_XINERAMA=0 -DJUCE_USE_XCURSOR=0 -DJUCE_USE_XRENDER=0 -DJUCE_USE_XINPUT=0`.

## Uso del análisis (Fase 2)
1. Inserta PRISM Q en la pista y reproduce la sección más representativa.
2. Pulsa **ANALYZE**. Escucha hasta reunir 15 s de señal (o 20 s grabados con al menos 5 s de señal);
   pulsa de nuevo para analizar antes.
3. En 3–5 s aparece el resultado en la pestaña **ANÁLISIS**: instrumento y confianza, medidas e
   indicadores. En el gráfico se ven el espectro analizado (línea discontinua) y las resonancias (▼).
4. Si el instrumento no es el correcto, elígelo en el desplegable: los indicadores se recalculan.
   Todo se guarda con el proyecto. El análisis se hace en tu equipo, sin conexión.

## Propuestas A/B/C (Fase 3)
1. Tras el análisis se abre la pestaña **PROPUESTAS** con tres tarjetas. A es la más prudente, B
   equilibra y C añade carácter; los nombres dependen del instrumento (voz: Natural / Cálida / Aire y
   presencia; bajo: Profundo / Equilibrado / Pegada; batería: Orgánico / Ajustado / Moderno; etc.).
2. Pulsa una tarjeta (o las teclas **1**, **2**, **3**) para escucharla; **0** u **ORIGINAL** es la señal
   sin procesar. Todas suenan a la misma sonoridad, así eliges por el timbre y no por el volumen.
   **Esc** deja de comparar. Nada cambia en tus bandas mientras comparas.
3. **A CIEGAS** baraja las propuestas como 1, 2 y 3 y oculta sus curvas hasta que eliges una.
4. **APLICAR** (o **Intro**) copia la que suena a las bandas. Después puedes bajar o subir la
   **INTENSIDAD** (0–150 %) o editar cada banda; **Ctrl+Z** vuelve a lo anterior.
5. El botón **AVANZADO/SIMPLE** (arriba a la derecha) muestra u oculta la edición detallada.

Las curvas salen de un optimizador numérico sobre el análisis; las intenciones por instrumento son reglas
escritas a mano que se adaptan a la grabación (si ya tiene cuerpo, "Cálida" no añade más), no un modelo
entrenado, y todavía no se han validado con pruebas de escucha ciegas. Cada tarjeta explica, con los valores
medidos, qué corrige ("Suaviza una resonancia persistente en 1,3 kHz…") y qué conserva. Si el instrumento se
identificó con poca confianza, las propuestas son más prudentes y la interfaz lo avisa.

**Evaluación:** `prism_bench` compara las propuestas con las de la Fase 3 en problemas conocidos y en
grabaciones reales ([docs/BENCH_PHASE5.md](docs/BENCH_PHASE5.md), resumen en
[docs/PHASE5_AUDIT.md](docs/PHASE5_AUDIT.md)) y prepara una prueba de escucha a ciegas
(`prism_bench kit …`).

![Modo simple](docs/img/ui_phase3_simple.png)

## Edición manual (Fase 4)
Flujo: **Analizar → Comparar → Elegir → Personalizar → Aplicar**. También funciona como ecualizador manual
sin analizar.

| Acción | Cómo |
|---|---|
| Crear banda | Doble clic en el gráfico |
| Mover frecuencia y ganancia | Arrastrar el nodo (Shift = fino ×0,2; Ctrl/Cmd = solo ganancia) |
| Q | Rueda sobre el nodo (Shift = fino) |
| Valores exactos | Doble clic en el nodo (avanzado) o escribir en las cajas del panel BANDA |
| Seleccionar varias | Shift + clic; Ctrl+A todas. Arrastrar, rueda, tipo y canal actúan sobre todas |
| Escuchar una banda aislada | Alt + clic mantenido en el nodo, o SOLO en el panel BANDA (nunca sube el nivel) |
| Activar/desactivar, bloquear, restaurar, eliminar | Clic derecho en el nodo, o botones del panel BANDA; Supr elimina |
| Historial | HISTORIAL junto a UNDO/REDO: elige un punto para volver a él |
| Curva de referencia | Al modificar una propuesta aplicada se ve la original en discontinuo (clic derecho en vacío para ocultarla) |

**Personalizar una propuesta:** aplica A, B o C y edita lo que quieras. La tarjeta muestra
"APLICADA · MODIFICADA"; **TU VERSIÓN** (tecla 4) la escucha a igual sonoridad que el original y que la
propuesta sin cambios; **RESTAURAR** vuelve a la propuesta. Si cambias a otra propuesta y vuelves, tus
cambios siguen ahí.

**Bloquear bandas:** una banda bloqueada (candado en el nodo) no la cambia un análisis nuevo ni aplicar una
propuesta, y las propuestas la tienen en cuenta en lugar de contrarrestarla.

**Auto gain:** opcional; con un análisis hecho compensa la sonoridad según el espectro real de la pista, y
cambia de forma suave (150 ms) para que editar no dé saltos de volumen.

**Intensidad:** 0 % = original, 100 % = la curva tal cual, hasta 150 % para acentuarla (las ganancias
grandes crecen menos que las pequeñas, para no exagerar).

## Documentación
[ARCHITECTURE.md](ARCHITECTURE.md) · [ROADMAP.md](ROADMAP.md) · [CLAUDE.md](CLAUDE.md) ·
[docs/DECISIONS.md](docs/DECISIONS.md) · [docs/LIMITATIONS.md](docs/LIMITATIONS.md) ·
[docs/TEST_REPORT.md](docs/TEST_REPORT.md) · [docs/DEPENDENCIES.md](docs/DEPENDENCIES.md) ·
[docs/SECURITY_AUDIT.md](docs/SECURITY_AUDIT.md) · [SECURITY.md](SECURITY.md) · [PRIVACY.md](PRIVACY.md) ·
[docs/LICENSING.md](docs/LICENSING.md)

**Privacidad:** todo el procesamiento es local; sin telemetría ni envío de audio. Ver [PRIVACY.md](PRIVACY.md).

## Licencia
Pendiente de decisión del propietario (afecta a JUCE: AGPLv3 o licencia JUCE). Hasta entonces el repositorio no
tiene licencia. Ver [docs/LICENSING.md](docs/LICENSING.md) y docs/DEPENDENCIES.md.
