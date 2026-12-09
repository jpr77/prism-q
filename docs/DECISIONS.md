# Registro de decisiones técnicas

Formato: **Dn — decisión.** Motivo. Evidencia/consecuencias.

**D1 — Filtros SVF trapezoidales (Simper/Cytomic) en double, no biquads en forma directa.**
Estables bajo modulación rápida, con bajo ruido de redondeo en graves, y su respuesta es exactamente la
del prototipo analógico transformado por bilineal con pre-warping. Evidencia: diferencia máxima con
biquads RBJ independientes 1,7e-8 dB; con SciPy (bilinear_zpk) 1,4e-6 dB (252 casos); THD+N con
24 bandas activas −234 dB.

**D2 — Suavizado a tasa de control con interpolación lineal de coeficientes muestra a muestra.**
Los parámetros se suavizan en dominios perceptuales (log-frecuencia, dB, log-Q; τ = 20 ms) y los
coeficientes se recalculan cada 16 muestras. La primera versión sin interpolación dejaba residuos
de −40 dB (salto de ganancia) y −46 dB (salto de frecuencia) por encima de 6 kHz sobre un seno de 1 kHz.
Con la interpolación quedaron en −67,7 dB y −73,8 dB. El contador de control es absoluto, así que el
resultado es idéntico bit a bit con cualquier tamaño de bloque (verificado).

**D3 — Cambios estructurales (tipo, pendiente, canal, activar/desactivar) con crossfade de 10 ms.**
No se puede suavizar un cambio de topología. Peor residuo medido: −68,7 dB.

**D4 — Fase lineal: FIR simétrico por muestreo en frecuencia (malla 4×, ventana Tukey α = 0,5).**
Longitud ≈ 170 ms (8191 taps a 44,1/48 kHz, 16383 a 96 kHz). Latencia (N−1)/2 = 4095 muestras a 48 kHz.
Error medido: 0,0014 dB entre 60 Hz y 20 kHz, ≤ 0,042 dB entre 25 y 60 Hz.

**D5 — Bandas L/R y M/S combinadas en una matriz 2×2 de FIR de fase cero (una sola etapa).**
Mantiene la latencia constante sin importar qué bandas existan. Se usa un segundo convolucionador
"cruzado" solo cuando hay bandas Mid/Side. Error de la matriz: 1,2e-14 dB. Consecuencia: en fase lineal
las bandas L/R se aplican antes que las M/S. En fase mínima se respeta el orden de las bandas.

**D6 — Diseño del FIR en un hilo de fondo; entrega al audio por una ranura atómica sin bloqueos.**
El hilo de audio solo mueve el buffer a `juce::dsp::Convolution::loadImpulseResponse`, que JUCE declara
wait-free y que hace crossfade interno entre IR. Verificado: 0 asignaciones en el hilo de audio durante
10 minutos de automatización con 407 rediseños y cambios de modo.

**D7 — Auto gain (Fase 1) estimado desde la curva, no desde la señal.**
Calcula el cambio de sonoridad sobre ruido rosa con ponderación K (BS.1770). En estéreo asume 80 % de
energía en Mid y 20 % en Side. Es determinista (sin bombeo). La Fase 4 añadirá igualación basada en la
sonoridad medida de la señal.

**D8 — Sin limitador, clipper ni dither.**
El motor IIR en double no satura internamente. El medidor de salida marca clipping y el usuario decide.

**D9 — "Original" alineado en tiempo y sin ganancia de salida; bypass del host con la misma latencia.**
Permite comparar sin desplazamientos temporales. Verificado: error 0 frente a la entrada retrasada.

**D10 — JUCE 9.0.7 (estable, 2026-12-07) en lugar de JUCE 8.**
JUCE 9 mantiene la misma licencia y precios que JUCE 8, y pluginval actual usa JUCE 9. El cambio se hizo
al inicio, cuando costaba poco. Todas las pruebas pasan igual con 8.0.15 y con 9.0.7.

**D11 — Modelos de Essentia descartados para el clasificador.**
Están bajo licencia CC BY-NC-SA 4.0 (no comercial). Candidatos para la Fase 2: YAMNet (Apache-2.0) y
PANNs (MIT) vía ONNX Runtime (MIT). Ver DEPENDENCIES.md.

**D12 — Q en cortes de orden > 2: escala solo la resonancia de la última sección.**
Con Q = 0,707 el filtro es Butterworth exacto (−3,01 dB en fc para todas las pendientes, verificado).

**D13 — En Linux (CI y pruebas) las extensiones X11 opcionales pueden desactivarse.**
Opción `PRISM_LINUX_MINIMAL_X11`. No afecta a la compilación Windows.

**D14 — Convolución en float (JUCE).**
El FIR se diseña en double y se convoluciona en float. Error medido en el procesador: 0,0014 dB.
