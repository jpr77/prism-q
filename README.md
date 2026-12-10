# PRISM Q — Intelligent Adaptive Equalizer

Ecualizador VST3 con análisis inteligente (en desarrollo por fases). Código, algoritmos e interfaz propios.

**Estado: Fase 2 completa** — ecualizador paramétrico profesional y análisis inteligente: pulsa
**ANALYZE** mientras suena la pista y PRISM Q identifica el instrumento (con confianza y corrección
manual), mide sonoridad, dinámica, estéreo y ruido, y detecta resonancias, sibilancia, exceso de graves o
de medios graves, dureza y falta de claridad o de aire. Las tres propuestas de ecualización A/B/C llegan
en la Fase 3 (ver [ROADMAP.md](ROADMAP.md)).

![Interfaz Fase 2](docs/img/ui_phase2.png)

## Qué hace hoy
- 24 bandas: Bell, Low Shelf, High Shelf, Low Cut, High Cut (6–96 dB/oct) y Notch.
- Cada banda puede actuar en Stereo, Left, Right, Mid o Side.
- Fase mínima (latencia 0, SVF de 64 bits) o fase lineal (FIR, latencia reportada al host).
- Cambios de parámetros sin clics, intensidad global de 0 a 150 %, auto gain y botón Original
  alineado en tiempo.
- Analizador pre/post en tiempo real, Undo/Redo, interfaz redimensionable.

## Compilar en Windows 11 (x64)
Requisitos: Visual Studio 2022 (carga de trabajo "Desarrollo para el escritorio con C++"), CMake ≥ 3.22 y Git.

**Lo más sencillo:** doble clic en `build_windows.bat`. Compila, instala el VST3 y te indica dónde está la
versión Standalone. A mano:

```bat
git clone <este-repositorio> prism-q
cd prism-q
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target PrismQ_VST3 PrismQ_Standalone
ctest --test-dir build -C Release --output-on-failure
```

Si `third_party/JUCE` no existe, CMake descarga JUCE 9.0.7 automáticamente.

**Instalar:** copia la carpeta `build\src\plugin\PrismQ_artefacts\Release\VST3\PRISM Q.vst3`
a `C:\Program Files\Common Files\VST3\` y vuelve a escanear los plugins en tu DAW.

**Alternativa sin instalar nada:** sube el repositorio a GitHub. El workflow `.github/workflows/build.yml`
compila y prueba en Windows y publica el VST3 como artefacto descargable.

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

## Uso del gráfico
Doble clic crea una banda y doble clic sobre un nodo la elimina. Arrastra para mover el nodo, usa la rueda
para cambiar la Q y mantén Shift para el ajuste fino. Clic derecho abre el tipo, la pendiente y el canal;
clic derecho en vacío cambia la escala. Ctrl+Z / Ctrl+Shift+Z deshacen y rehacen.

## Documentación
[ARCHITECTURE.md](ARCHITECTURE.md) · [ROADMAP.md](ROADMAP.md) · [CLAUDE.md](CLAUDE.md) ·
[docs/DECISIONS.md](docs/DECISIONS.md) · [docs/LIMITATIONS.md](docs/LIMITATIONS.md) ·
[docs/TEST_REPORT.md](docs/TEST_REPORT.md) · [docs/DEPENDENCIES.md](docs/DEPENDENCIES.md)

## Licencia
Pendiente de decisión del propietario (afecta a JUCE: AGPLv3 o licencia JUCE). Ver docs/DEPENDENCIES.md.
