# Limitaciones conocidas y pendientes (Fase 1)

## Sonido / DSP
- **Compresión de la respuesta cerca de Nyquist ("cramping")**: los filtros bilineales en fase mínima
  estrechan las campanas y shelves agudos a 44,1/48 kHz (por ejemplo, Bell de 15 kHz). Está previsto un
  diseño con magnitud ajustada (Vicanek) u oversampling opcional (Fase 7).
- **Fase lineal**: produce pre-ringing (inherente) y añade 85 ms de latencia a 48 kHz. La resolución es
  fija: el error es de hasta 0,04 dB entre 25 y 60 Hz. Se ofrecerán varias resoluciones más adelante.
- En fase lineal, las bandas L/R se aplican antes que las M/S (ver D5).
- Cambiar de modo de fase hace un fundido de 10 ms de salida y entrada, y cambia la latencia reportada
  (el host la recompensa).
- El auto gain es una estimación desde la curva, no una medida de la señal (Fase 4).
- La E/S con el host es en float (el motor IIR trabaja internamente en double). No hay ruta para
  buffers de 64 bits del host.
- Solo se admiten las configuraciones mono→mono y estéreo→estéreo.

## Análisis y clasificación (Fase 2)
- **La precisión de la clasificación no está medida de forma representativa.** Solo había 13 grabaciones
  reales etiquetadas disponibles (ejemplos de librosa), y son las mismas con las que se ajustaron los pesos:
  12/12 aciertos es optimista por construcción. Hace falta evaluar con un conjunto amplio e independiente
  (p. ej. IRMAS, MedleyDB, NSynth), que no se pudo descargar desde el entorno de desarrollo.
- Sonidos ajenos (un pájaro, un perro) se asignan a la clase más parecida con confianza baja (0,37–0,40).
- El modelo MTT no conoce metales, piezas de batería, bajo, 808 ni pads: esas clases dependen de reglas
  acústicas. "Teclados" frente a "Piano" y "Guitarra acústica" frente a "eléctrica" son las distinciones más débiles.
- Los indicadores son descriptivos ("+5 dB respecto a las bandas vecinas") y no juzgan contra un objetivo
  por instrumento (eso es la Fase 3). El enmascaramiento entre pistas requiere la Fase 5.
- El análisis de 20 s tarda 3–5 s en un núcleo; no bloquea el audio ni la interfaz.

## Funciones de fases posteriores (no simuladas)
- Tarjetas A/B/C, comparación a ciegas, modo Simple, EQ dinámica, comunicación entre instancias y referencias.

## Plataforma
- **El VST3 de Windows no se compiló en este entorno** (Linux sin MSVC). Se incluye un workflow de
  GitHub Actions (`.github/workflows/build.yml`) que compila, prueba y publica el VST3 de Windows x64,
  e instrucciones para compilar localmente con Visual Studio 2022.
- No se ha probado todavía en REAPER, FL Studio, Ableton Live ni Cubase. Hacerlo requiere Windows.
- La interfaz se verificó renderizándola sin pantalla (docs/img). La interacción con ratón no se ha
  probado en un host real.
