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

## Fase 2

**D15 — Modelo preentrenado: musicnn MTT_vgg.**
Es el único modelo abierto de etiquetado musical alcanzable desde el entorno (PyPI); Hugging Face, Zenodo,
TF Hub y Kaggle están bloqueados. Tiene licencia ISC y ROC-AUC de 0,903 en MagnaTagATune. Reconoce voz
(masculina/femenina), coro, guitarra, piano, sintetizador, cuerdas, flauta y batería. No reconoce piezas
individuales de batería, bajo, 808, pads ni metales: esas clases se deciden con reglas acústicas (ver D18).

**D16 — Inferencia nativa en C++ en lugar de ONNX Runtime.**
La red es pequeña (5 convoluciones 3×3 con 128 filtros, ≈ 0,9 GFLOP por fragmento de 3 s). Ejecutarla con
código propio evita distribuir una DLL de terceros dentro del VST3 (conflictos de versión con otros plugins).
Paridad con TensorFlow: 4,5e-7 en probabilidades. Tiempo: 90–140 ms por fragmento.

**D17 — Front-end idéntico al de entrenamiento, con una corrección.**
Se usa la matriz mel exacta de librosa (exportada), STFT 512/256 centrada con reflexión y redondeo a
float16. musicnn original multiplica en float16 y desborda a infinito con señales fuertes; aquí el
producto se hace en float32 (se documenta en el exportador).

**D18 — Clasificación híbrida transparente.**
Las 21 categorías se puntúan combinando las etiquetas del modelo (absolutas y relativas a la dominante) con
descriptores medidos: percusividad (HPSS con núcleo de ±0,2 s y energía transitoria), golpes que se
extinguen, variedad tímbrica entre golpes, reparto de energía, planitud en la banda activa, f0 y su
estabilidad, y ancho estéreo. Los pesos son heurísticos y están documentados en el código. La confianza se
calibra con la fuerza absoluta de la evidencia. Por debajo de 0,22 se muestra "Desconocido"; por debajo de
0,5, "confianza baja".

**D19 — Resonancias medidas en el espectro "de fondo" (percentil 20).**
Una melodía en una tonalidad repite parciales en frecuencias fijas, así que el promedio no basta. Una
resonancia colorea también el ruido y la reverberación, por eso sobrevive en el percentil 20. Se exige
además persistencia frame a frame (≥ 40 %), que no coincida con k·f0 de la nota que suena (YIN) y que no
forme parte de una serie armónica de picos persistentes.

**D20 — Indicadores tonales locales, no contra un espectro plano.**
Cada zona (graves, medios graves, presencia, sibilancia, aire) se compara con las bandas vecinas
(±1,5 oct, excluyendo la zona) y solo dentro del ancho de banda activo de la señal. Así no se penaliza la
forma natural del instrumento (una trompeta sin graves) y se detectan bultos y huecos que corrige una
campana. La comparación con objetivos por instrumento llega en la Fase 3.

**D21 — Captura: hasta 15 s de señal activa (o 20 s grabados con ≥ 5 s activos), máximo 30 s.**
Buffer reservado en prepare(). Si el host no llama a processBlock (transporte parado), la UI lo detecta y
lo informa en lugar de quedarse esperando.

**D22 — El resumen del análisis se guarda en el proyecto; el resultado completo no.**
Se guardan el instrumento, la corrección manual, las medidas, los indicadores, las resonancias y la curva
analizada. Para recalcular los indicadores con otro instrumento tras reabrir el proyecto hace falta volver
a analizar.

**D23 — Sin compilación cruzada a Windows desde Linux.**
Se probó Zig (clang + MinGW-w64, obtenido de PyPI). JUCE 9 rechaza MinGW de forma explícita
(`juce_TargetPlatform.h`: "MinGW is not supported") y faltan cabeceras recientes de Direct2D y UIA.
Parchear JUCE daría un binario poco fiable que no se puede probar aquí, así que el VST3 de Windows se
compila con MSVC: con GitHub Actions (`.github/workflows/build.yml`) o en el PC con `build_windows.bat`.

## Fase 3 — Propuestas A/B/C

**D24 — Tres problemas de optimización distintos, no una curva escalada tres veces.**
Cada propuesta tiene su propia curva objetivo, sus límites (realce/recorte máximo, número de filtros) y sus
pesos. A (natural): corrige el 55 % de lo detectado, ±2,5/6 dB, ≤ 4 filtros y peso alto al daño tímbrico.
B (equilibrio): 85 % de corrección y equilibra zonas que sobresalen, ±4/9 dB, ≤ 6 filtros. C (carácter):
corrige y añade la intención tonal de la familia del instrumento, ±5/9 dB, ≤ 7 filtros. Si dos propuestas
quedan a menos de 0,8 dB RMS (ponderado por la energía de la señal), se separan sus papeles hasta 3 veces;
si la señal casi no necesita corrección, la interfaz lo dice en lugar de inventar diferencias.

**D25 — Curva objetivo = hallazgos + equilibrio relativo + intención; nunca "aplanar".**
Los hallazgos de la Fase 2 (resonancias, medios graves, graves, dureza, falta de presencia o aire,
sibilancia) se convierten en formas de filtro. El equilibrio solo actúa sobre zonas que se separan más de
2 dB de la forma amplia del propio espectro (mediana en ±1 oct), entre 60 Hz y 12 kHz, y rellena valles con
prudencia (máx. +2 dB, solo 150 Hz–8 kHz) porque suelen ser timbre. Las intenciones por familia (p. ej. voz
"Cálida": +1,5 dB en 220 Hz y −1 dB sobre 9 kHz) son **reglas escritas a mano**, documentadas en
`CandidateGenerator.cpp`; se escalan según haya energía en esa zona, así no se realza lo que no suena.
Ruido, saturación, compresión excesiva y fase no se "corrigen" con ecualización estática.

**D26 — EQOptimizer: suma ponderada de costes con la respuesta exacta del filtro.**
Coste = error ponderado por la energía (las resonancias detectadas pesan más) + ganancia por encima de una
ganancia blanda + coste fijo por filtro + complejidad (segunda diferencia) + daño tímbrico (corrección
donde la señal concentra energía) + campanas vecinas de signo opuesto + realce por debajo del suelo
permitido (35 Hz; 90 Hz en instrumentos sin función de graves). Búsqueda: inserción voraz en el mayor
residuo ponderado (campana o shelf), Nelder–Mead sobre (log f, ganancia, log Q) usando `designBand`,
refinamiento por coordenadas, fusión de campanas vecinas y poda. Determinista, 20–200 ms por conjunto.

**D27 — Comparación por ranuras sin bloqueo y a igual sonoridad estimada sobre la señal analizada.**
Las tres curvas se copian a `CompareSlots` (doble banco, un atómico con banco + selección). Durante la
comparación, el hilo de audio usa la curva de la ranura y sustituye la salida y el auto gain por la
compensación −ΔL, donde ΔL es el cambio de sonoridad (ponderación K, BS.1770) de la curva sobre el espectro
de largo plazo analizado, a la intensidad actual. "Original" es la señal sin procesar alineada en tiempo.
Las transiciones usan el suavizado y los fundidos de la Fase 1 (sin saltos).

**D28 — Aplicar copia la propuesta a las bandas como una sola acción deshacible y no toca la ganancia.**
Las bandas se escriben a través del árbol de estado del APVTS, así quedan en una única transacción del
UndoManager. Las bandas anteriores se reemplazan. No se modifica la salida ni se activa el auto gain
(regla: no añadir procesos que el usuario no pidió): tras aplicar, el cambio de sonoridad de la curva se
oye; la tarjeta lo muestra y AUTO GAIN puede compensarlo.

**D29 — Comparación a ciegas: barajado, curvas ocultas y voto guardado.**
Las propuestas se muestran como 1, 2 y 3 en orden aleatorio, sin nombres, descripciones ni curvas; al elegir
una se aplica y se revela. Las elecciones se acumulan por propuesta en el proyecto. Es una ayuda para que el
usuario decida sin sesgo, no una prueba auditiva formal (eso es la Fase 7).

**D30 — Modo simple como preferencia de interfaz.**
Oculta la edición de bandas, el análisis detallado, la fase y la salida; deja Analizar, las tres tarjetas,
Original, A ciegas, Aplicar, intensidad y deshacer. Se guarda en el estado del plugin (no es un parámetro
automatizable).

## Fase 4 — Control manual profesional y experiencia híbrida
(El usuario redefinió las fases 4 y 5 el 10-12-2026; la EQ dinámica y la comunicación entre instancias pasan
a fases posteriores. Ver ROADMAP.md.)

**D31 — "Existe" y "activa" son parámetros distintos.** `bNN_on` sigue indicando que la banda existe (estado
compatible con la Fase 3) y el nuevo `bNN_active` (por defecto On) la desactiva sin perder sus ajustes. Los
proyectos antiguos cargan con todas las bandas activas (prueba con una sesión real de la Fase 3).

**D32 — Band Pass al final de la lista de tipos.** SVF con m1 = k: 0 dB exactos en fc y nunca por encima,
12 dB/oct a cada lado. Se añadió al final para no cambiar los índices guardados de los tipos existentes. Los
proyectos guardan el valor real del parámetro, así que se restauran bien; una curva de automatización ya
grabada sobre "Type" en el host sí cambia de escala normalizada (6 → 7 opciones). Se documenta como limitación.

**D33 — Intensidad por encima del 100 % con crecimiento atenuado.** Hasta el 100 % la ganancia es
proporcional. Por encima, ganancia·(1 + (s−1)/(1+|g|/6)): una campana de 2 dB al 150 % llega a 2,75 dB y una
de 18 dB solo a 20,25 dB. Subir la intensidad acentúa la intención sin llevar los extremos a lo inutilizable.
Afecta igual al motor, al gráfico, al FIR y a las estimaciones (todos usan `designBand`).

**D34 — Escucha aislada (Band Solo) como paso banda en la salida.** SVF paso banda (≤ 0 dB) sobre la señal ya
procesada, con fundido de 15 ms y seguimiento suavizado (τ 30 ms) de la frecuencia y la Q. Campanas, notch y
paso banda usan su Q (mínimo 0,7); shelves y cortes, Q 0,9 alrededor de la esquina. Nunca sube el nivel por
encima de lo que ya suena. Se activa con Alt + clic mantenido en el nodo o con el botón SOLO.

**D35 — Deshacer: una acción por gesto.** Arrastre del nodo (una o varias bandas), ráfaga de rueda
(< 600 ms entre eventos), arrastre o texto escrito en un control, cambio de desplegable, aplicar o restaurar
una propuesta. Los cambios que llegan del gráfico o del host no abren transacciones en el panel de banda
(se detectan la edición de texto con `getValueFromText` y la apertura del desplegable). Antes de escribir
bandas por el árbol de estado se vuelcan los cambios pendientes del APVTS (`copyState`), porque el árbol se
actualiza con un temporizador y un valor "igual" al desfasado no tendría efecto.

**D36 — Personalización por propuesta.** Al aplicar una propuesta se guarda su versión original (referencia).
Si el usuario la modifica y aplica otra, la versión personalizada se conserva y se recupera al volver.
RESTAURAR (banda o propuesta completa) es deshacible. "TU VERSIÓN" escucha las bandas actuales a igual
sonoridad que el original y las propuestas. Todo se guarda en el proyecto; un análisis nuevo descarta las
versiones personalizadas de las propuestas anteriores (restaurar un proyecto no).

**D37 — Bloqueo de bandas.** Una banda bloqueada no la cambian las propuestas, Aplicar, Restaurar, arrastres
en grupo ni Eliminar. El generador recibe su respuesta: la suma a la curva fija, no corrige en la zona donde
actúa (|respuesta| > 0,5 dB) y no penaliza su ganancia como daño tímbrico, así no la contrarresta
(prueba: realce bloqueado de +4 dB en 3 kHz con dureza detectada → las propuestas ya no recortan allí).
Cambiar un bloqueo recalcula las propuestas sin volver a analizar.

**D38 — Auto gain con el espectro analizado y suavizado lento.** Si hay un análisis, el auto gain estima el
cambio de sonoridad de la curva sobre el espectro real de la pista (como la comparación A/B/C); si no, sobre
ruido rosa (Fase 1). En el motor se suaviza con τ = 150 ms para que editar no produzca saltos de volumen.
Sigue siendo opcional (botón AUTO GAIN).

## Fase 5 — Inteligencia musical y psicoacústica de las propuestas
(Auditoría completa, evaluación y referencias en `docs/PHASE5_AUDIT.md`; cifras en `docs/BENCH_PHASE5.md`.)

**D39 — Banco de pruebas reproducible con el algoritmo anterior congelado.** `tools/bench/phase3` es una copia
literal del generador de la Fase 3 (commit 9314a17) en su propio espacio de nombres; `prism_bench` lo compara
con el actual y con variantes del actual sin cada mejora (ablación), con las mismas entradas de análisis.
Así cada cambio se adopta o se descarta según medidas, no por intuición.

**D40 — Ruido de fondo solo en pausas reales.** Mediana de los frames por debajo de la compuerta y no en
silencio digital, con al menos 0,5 s de pausa; si no hay, no se informa de ruido.

**D41 — Ponderación perceptiva implementada pero desactivada.** ERB-rate (Glasberg y Moore 1990), excitación
con dispersión 25/10 dB por ERB y sonoridad específica. Con las métricas del banco no mejora la ponderación por
nivel y empeora la diferenciación en grabaciones reales; según el criterio "no añadir complejidad sin
beneficio demostrable", queda desactivada y medida en el banco.

**D42 — Intenciones adaptativas que solo atenúan.** Cada intención se multiplica por
clamp(1 − signo·d/4, 0, 1), con d = exceso medio de su zona sobre la forma amplia del propio espectro. No se
amplifica (la variante que amplificaba ×1,5 aumentaba la intervención en señales limpias) y la separación de
papeles no reamplifica lo que el audio atenuó.

**D43 — Confianza baja → estrategia conservadora.** < 0,3: intenciones genéricas; < 0,6: intenciones
atenuadas en proporción (mínimo 35 %). Las correcciones de problemas medidos se mantienen. Aviso en la interfaz.

**D44 — Hallazgos nuevos: nasal y exceso de brillo**, restringidos a las familias donde son un problema y no el
timbre del instrumento (verificado con las grabaciones reales: la primera versión los marcaba en trompeta y
cuerdas).

**D45 — Explicaciones derivadas de la curva final.** Una frase solo aparece si la curva de esa propuesta
realmente actúa en la zona (≥ 0,7 dB para hallazgos y ≥ 0,4 dB para intenciones), con los valores medidos.
Nada de texto fijo por instrumento.

**D46 — Detector de resonancias sin cambios de criterio.** Las dos variantes evaluadas para detectar
resonancias que coinciden con armónicos de la melodía añadían falsos positivos; se mantiene el criterio de la
Fase 2 (limitación documentada).

**D47 — Kit de escucha a ciegas a −23 LUFS.** Original y A/B/C barajados, FLAC de 24 bits sin dither, clave
aparte. Mismo criterio de igualación que la literatura consultada para evitar el sesgo del volumen.

## Auditoría de seguridad y distribución (2026-12-10)

**D48 — Sin licencia hasta que decida el propietario.** El repositorio sigue sin archivo de licencia. Se recomienda
AGPL-3.0-or-later (o freeware cerrado con JUCE Starter) en `docs/LICENSING.md`, pero no se aplica sin autorización.

**D49 — Dependencias de CI fijadas por hash.** Las acciones se fijan por SHA de commit. JUCE se clona por tag y se
verifica el SHA. pluginval se fija en v1.0.4 y se comprueba su SHA-256 contra el digest publicado por GitHub. Los
contenedores de gitleaks y TruffleHog van por versión exacta. NumPy y SciPy se fijan con `==`. El verificador de
Synkopa se compila desde un commit fijo.

**D50 — Permisos mínimos.** Todos los workflows usan `permissions: contents: read` y `persist-credentials: false`.
No se usa ningún secreto del repositorio. La distribución no publica Releases: solo deja artefactos con
retención limitada.

**D51 — Distribución bajo demanda.** `distribution.yml` solo se lanza a mano, porque en un repositorio privado una
ejecución cuesta ~500 minutos facturables (macOS ×10). El CI de cada push sigue cubriendo solo Windows y Linux.

**D52 — Binarios atribuibles y sin rutas personales.** El commit se incrusta en el binario (`PRISM_BUILD_COMMIT`,
visible en el tooltip de estado). Las rutas de origen se reescriben con `-ffile-prefix-map`. En MSVC, la ruta del
PDB queda reducida al nombre de archivo (`/PDBALTPATH:%_PDB%`). El `.so` de Linux se distribuye con `strip`.
`tools/audit/audit_binaries.py` bloquea el empaquetado si encuentra secretos, correos o rutas de usuario, o si
falta el commit.

**D53 — macOS Universal con firma ad hoc.** arm64 y x86_64 van en un solo binario, con macOS 10.15 como mínimo.
No se ha contratado el Apple Developer Program, así que no hay Developer ID ni notarización. Las instrucciones
explican cómo quitar la cuarentena.

**D54 — Linux en Ubuntu 22.04 con GCC 12.** Así el binario funciona con glibc ≥ 2.35. Las pruebas de Linux se
ejecutan sin red (`unshare -n`) como prueba del funcionamiento offline.

**D55 — El contador de asignaciones de las pruebas cubre `new(nothrow)`.** ASan detectó que `std::stable_sort`
reservaba con `operator new(nothrow)` (no sustituido) y liberaba con nuestro `operator delete` (`free`). Esa mezcla
de asignadores era un fallo del arnés de pruebas, no del plugin, pero dejaba esas asignaciones fuera del contador
de las pruebas de "cero asignaciones". Ahora las variantes nothrow también se cuentan.

**D56 — `-ffp-contract=off` en GCC y Clang.** La primera compilación en macOS arm64 falló en `Identity_BitExact`.
La causa se reprodujo en Linux compilando con `-mfma -ffp-contract=fast`. Con FMA, `NormalisableRange::snapToLegalValue`
calcula `-24 + 0.01f·2400` sin redondear el producto intermedio, así que el valor por defecto de "Salida" quedaba
en −5,4·10⁻⁷ dB en lugar de 0 dB. Eso rompía la identidad bit a bit (inaudible, pero viola una regla del
proyecto). Al desactivar la contracción, arm64 y x86_64 calculan igual. Los algoritmos DSP no cambian.

## Fase 5.1 y Fase 6 — EQ dinámico (2026-12-11)

**D57 — Criterio de estabilidad de la dinámica.** El criterio inicial de DSP_SPEC era un pico menor de +40 dBFS.
No tenía sentido con ganancias de hasta ±45 dB por banda apiladas: la misma sesión **sin** dinámica ya llega a
+104,8 dBFS, y es ganancia legítima. Se sustituye por una prueba de estabilidad real: con los parámetros congelados
y la entrada en silencio, la cola debe decaer ≥ 20 dB en 10 s. Resultado: llega a cero exacto.

**D58 — Detector de dos etapas.**
- Funcionamiento: retención de pico con caída (liberación) y, sobre ella, un polo de subida (ataque).
- Motivo: un polo sobre la señal rectificada solo "carga" cerca de las crestas, y con señales tonales su
  constante efectiva es varias veces la nominal.
- Medido: ataque 5/20/50 ms → 5/20/50 ms; liberación 100/400/1000 ms → 95/379/918 ms.

**D59 — Decisión estática/dinámica por perfil de nivel (heurística, no IA).**
- **Cálculo del perfil:** se hace durante el análisis, con el mismo detector, en 29 bandas de 1/3 de octava, y
  se guarda en el proyecto.
- **Alternativa descartada:** reprocesar el audio al generar las propuestas. No es posible al reabrir un
  proyecto, porque el audio no se guarda.
- **Criterio:**
  - la región debe variar ≥ 6 dB (p90 − p50);
  - **y** ≥ 3 dB más que la señal completa;
  - **y** debe haber un hallazgo que pueda ser intermitente.
- **Por qué el segundo criterio:** en el banco, sin él, 6 de 17 grabaciones recibían bandas dinámicas por la
  propia variación musical (golpes de batería, sílabas). Con él, solo una mezcla, con 2 bandas.

**D60 — Migración de parámetros ausentes.** JUCE deja con su valor **actual** los parámetros que no figuran en un
estado. Al abrir un proyecto antiguo sobre una instancia con dinámica, esta seguiría activa. `setStateInformation`
añade los parámetros ausentes con su valor por defecto. Esto cubre también el `active` de la Fase 4 y cualquier
parámetro futuro. La prueba `Phase6_LegacyStateClearsDynamics` lo comprueba.

**D61 — Dinámica solo en fase mínima (v1).** El FIR de fase lineal usa la curva estática. Para llevar la
dinámica a fase lineal hace falta un diseño propio (curva variable en el tiempo o un IIR complementario
alineado), que corresponde a la fase 6B. Se documenta y se prueba (la misma banda en fase lineal da +0,00 dB).

**D62 — Trabajo en una rama.** La especificación maestra pide no publicar cambios sin validar en `main`. La Fase 6
avanza en `fase6-dynamic-eq`. La línea base queda en el tag local `baseline-fase5` (`32a4f81`).

**D63 — Parche mínimo de JUCE para el cierre del editor en Linux (Synkopa).** En
`XWindowSystem::removeWindowDecorations`, JUCE 9.0.7 comprueba que exista el atom `_KDE_NET_WM_WINDOW_TYPE_OVERRIDE`
pero escribe en `atoms.windowType` sin comprobar que no sea `None`. `atoms.windowType` se lee una sola vez al
iniciar el sistema de ventanas, con `only_if_exists`. Si en ese momento el servidor X no tenía
`_NET_WM_WINDOW_TYPE` y después aparece el atom de KDE (lo que ocurre si openbox arranca mientras se carga el
plugin), JUCE envía `ChangeProperty` con el atom 0. El manejador por defecto de Xlib termina el proceso del
anfitrión.
- **Reproducción determinista:** Xvfb con `-noreset` y solo el atom de KDE creado. Con
  `synkopa-plugin-check` @ 5353f418 sin el parche, el resultado es `BadAtom` y "the plugin crashed during
  `editor`", igual que en el CI. Con el parche, "works".
- **Cambio:** una condición (`&& atoms.windowType != None`) en `patches/juce/0001-…patch`.
  `cmake/ApplyJucePatches.cmake` lo aplica una sola vez, tanto al clon de `third_party/JUCE` como a la descarga
  de FetchContent. Si no aplica limpio, la configuración falla.
- **Regresión en CI:** el trabajo de Synkopa en Linux repite el verificador en ese mismo servidor X.
- Es una modificación de JUCE. Con AGPLv3 basta con publicarla (ya está en el repositorio). Con la licencia
  comercial también está permitida. Conviene proponerla a JUCE, pero no se ha enviado nada.
