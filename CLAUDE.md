# CLAUDE.md — Reglas permanentes del proyecto PRISM Q

**Especificación principal:** `MASTER_SPEC.md` (PRISM Q + PRISM Master). Al empezar una sesión, leer también
`docs/IMPLEMENTATION_STATUS.md`, `docs/NEXT_TASK.md`, `ROADMAP.md` y las decisiones recientes. El trabajo nuevo se
hace en ramas; `main` solo recibe cambios validados.

Estas reglas aplican a cualquier persona o agente que trabaje en este repositorio.

## Prioridades (en orden)
1. Calidad sonora · 2. Musicalidad · 3. Inteligencia de análisis · 4. Estabilidad ·
5. Facilidad de uso · 6. Rendimiento · 7. Estética

## Reglas del hilo de audio (no negociables)
- Nada de `new`/`malloc`/`std::vector::push_back`/`resize`, locks, I/O de disco, logging,
  inferencia de IA ni llamadas al sistema dentro de `processBlock` o de cualquier función
  que se llame desde él. Todo buffer se reserva en `prepare()`.
- La prueba `NoAllocationInProcess` (tests/core) cuenta llamadas a `operator new` durante el
  procesamiento: debe seguir en cero.
- Comunicación audio ⇄ UI/background solo con atómicos o FIFOs lock-free.
- Procesamiento interno en `double` en el motor IIR.
- Toda variación de parámetro debe ser suavizada o hacer crossfade. Nunca saltos.

## Reglas de sonido
- No añadir saturación, dither, limitador, coloración ni ruido que el usuario no haya pedido.
- Con todas las bandas desactivadas (o a 0 dB) la salida es idéntica bit a bit a la entrada
  (modo de fase mínima). Existe una prueba para esto.
- No "aplanar" espectros: la ecualización automática (Fases 2–3) debe preservar el timbre.

## Honestidad técnica
- No inventar resultados de pruebas. Los números que se reporten deben salir de una ejecución real.
- No declarar que PRISM Q supera a CARBON Q, Pro-Q o smart:EQ sin pruebas ciegas a igual
  sonoridad reproducibles.
- Funciones no implementadas se muestran deshabilitadas e identificadas con su fase, nunca simuladas.
- Si la "IA" se sustituye por heurísticas o reglas, se dice explícitamente en UI y documentación.

## Código
- C++20, CMake, JUCE 9.0.7 (en `third_party/JUCE`; si no está, CMake lo descarga).
- El núcleo DSP (`src/core`) NO depende de JUCE: se prueba de forma aislada.
- Un módulo por responsabilidad (ver ARCHITECTURE.md). Nada de archivos-dios.
- Toda decisión técnica relevante se registra en `docs/DECISIONS.md`.
- Toda limitación conocida se registra en `docs/LIMITATIONS.md`.
- Antes de commitear: compilar y ejecutar `ctest` completo.

## Permisos
- Permitido: crear archivos del proyecto, dependencias dentro de `third_party/`, compilar, probar.
- Pedir autorización antes de: cambios globales del sistema, instalar software fuera del
  proyecto, cualquier costo.
