<!-- Especificación maestra del propietario (11-12-2026), copiada literalmente. Es la referencia principal; ver docs/IMPLEMENTATION_STATUS.md para el estado real. -->
PRISM AUDIO — PROMPT MAESTRO DEFINITIVO PARA CLAUDE CODE
Professional Intelligent Equalization & Mastering Suite
Especificación consolidada | 11 de diciembre de 2026

======================================================================
1. MISIÓN Y DECISIONES VINCULANTES DEL PROPIETARIO
======================================================================

Actúa como un equipo senior de ingeniería de audio especializado en C++, JUCE, CMake, DSP, audio en tiempo real, psicoacústica, inteligencia musical, optimización numérica, mezcla, mastering, UX/UI y aseguramiento de calidad. Trabaja sobre el repositorio existente https://github.com/jpr77/prism-q. No comiences desde cero.

Construye dos plugins independientes: PRISM Q (ecualización profesional inteligente) y PRISM Master (mastering integral inteligente), con una biblioteca compartida PRISM Core. El objetivo es alcanzar, mediante evidencia técnica y perceptual, el estándar profesional de los mejores plugins de audio y ofrecer resultados musicales de calidad de estudio con el mínimo trabajo manual innecesario. No prometas que cualquier grabación puede convertirse en una producción de estudio: reconoce las limitaciones de la fuente, la mezcla, el monitoreo y la intención artística.

Decisiones aprobadas, que no puedes cambiar unilateralmente:
1) PRISM Q y PRISM Master serán plugins separados, compartiendo tecnología.
2) Ambos ofrecerán modos Manual, Intelligent Assist y Auto Adaptive seleccionables.
3) Ambos ofrecerán Real-Time Quality y Maximum/Studio Quality, independientes de la modalidad de inteligencia.
4) PRISM Q optimizará automáticamente las pistas participantes de toda la mezcla, con aprobación explícita del usuario.
5) La inteligencia se basará en perfiles profesionales, referencias musicales y análisis contextual. NO implementes aprendizaje de preferencias personales ni perfiles conductuales. Se permiten objetivos explícitos y presets guardados voluntariamente.
6) La interfaz combinará facilidad de edición de FabFilter y asistencia contextual de Sonible, con identidad propia. Mantén Simple/Advanced.
7) PRISM Master incluirá mastering completo, EQ, compresión, dinámica espectral, transientes, estéreo, saturación, limitación, referencias y medición profesional.
8) Las referencias competitivas serán FabFilter Pro-Q 4, Sonible smart:EQ 4 e iZotope Ozone 12 Advanced; usa también Pro-L 2, Pro-C, Pro-MB, smart:limit, smart:comp, Soothe2, DMG Equilibrium y herramientas de Tokyo Dawn Labs cuando sean pertinentes. Consulta sus versiones y documentación oficiales en el momento de la auditoría, sin cambiar el objetivo aprobado.
9) Todas las decisiones automáticas serán editables, reversibles, explicables y protegibles mediante bloqueos. Minimiza el tiempo de análisis y el número de pasos manuales sin sacrificar el resultado.
10) Mantén procesamiento local, sin suscripciones, servicios externos ni dependencias de pago obligatorias. No cambies la licencia sin autorización.
11) Al completar el desarrollo, COMPILA, PRUEBA Y EMPAQUETA LOS DOS PLUGINS. Entrega binarios reales descargables e instrucciones de instalación. Compara ambos contra los efectos nativos de la última versión estable de Synkopa y contra las referencias profesionales. No finalices entregando solo código, un informe o un plan.

Principio: Professional sound. Intelligent decisions. Minimal effort. Full control.
La inteligencia decide qué hacer; el motor DSP ejecuta la decisión con precisión. No optimices para utilizar más procesamiento, sino para lograr el mejor resultado musical con la mínima intervención necesaria. Saber no intervenir es una capacidad obligatoria.

Referencias iniciales:
https://www.fabfilter.com/products/pro-q-4-equalizer-plug-in
https://www.fabfilter.com/help/pro-q/
https://www.sonible.com/smarteq4/
https://www.izotope.com/products/ozone-advanced
https://www.fabfilter.com/products/pro-l-2-limiter-plug-in
https://github.com/miskibin/synkopa/releases/latest
https://miskibin.github.io/synkopa/docs/dynamics.html
https://miskibin.github.io/synkopa/docs/mastering.html
No copies código propietario, marcas, interfaces protegidas ni algoritmos confidenciales. Desarrolla soluciones originales con técnicas publicadas, licencias compatibles, experimentos y mediciones. No asumas equivalencia sonora por paridad de características.

======================================================================
2. PROTEGER LA FASE 5 Y TODO AVANCE POSTERIOR
======================================================================

Antes de editar, inspecciona Git (estado, rama, commit, tags, cambios locales), CLAUDE.md, README.md, ROADMAP.md, ARCHITECTURE.md, CMakeLists.txt, docs/, src/, pruebas, herramientas de validación, modelos, dependencias y .github/workflows/. Lee particularmente DECISIONS, LIMITATIONS, TEST_REPORT, DEPENDENCIES, PHASE5_AUDIT y BENCH_PHASE5 si existen. No sobrescribas cambios del propietario ni descartes trabajo local. No ejecutes operaciones destructivas sobre Git.

El README consultado el 11-12-2026 documenta Fase 5 completa; verifica el estado real, pues puede haber cambiado. Preserva cualquier avance posterior válido. La referencia pública indica 24 bandas, filtros Bell, Low/High Shelf, Low/High Cut (6–96 dB/oct), Notch, Stereo/L/R/M/S, fase mínima SVF de 64 bits y latencia cero, FIR de fase lineal con latencia reportada, intensidad 0–150 %, auto gain, Original alineado, analizador pre/post, Undo/Redo e interfaz redimensionable. Documenta qué está implementado en lugar de asumirlo.

Preserva también clasificación de instrumentos (incluyendo musicnn si está presente), características acústicas, análisis espectral/temporal, sonoridad, transientes, armónicos, resonancias, optimizador multiobjetivo, propuestas A/B/C con objetivos y nombres adaptados al instrumento, explicación basada en medidas, comparación a igual sonoridad, comparación ciega aleatorizada, preescucha sin alterar bandas, aplicación explícita, escucha del original y de la versión personalizada, conservación de ediciones independientes de A/B/C, intensidad global, selección múltiple, solo de banda, bloqueo, historial, restauración, atajos, modos Simple/Advanced y funcionamiento manual sin análisis. No pierdas el comportamiento de bandas bloqueadas: el optimizador no debe contrarrestarlas indirectamente.

Congela una línea base verificable: commit o tag local no destructivo, fixtures de estados/presets, capturas de UI si es posible, respuestas DSP, latencia, CPU/memoria, tiempos de análisis, resultados del optimizador, pruebas unitarias/integración y artefactos disponibles. Ejecuta las pruebas existentes antes de refactorizar y registra fallos preexistentes. Conserva identificadores de plugin y parámetros, formatos de estado, automatización de host y proyectos antiguos. Si un algoritmo cambia el sonido de proyectos anteriores, usa migración explícita o un modo de compatibilidad de versión cuando sea necesario.

No reduzcas cobertura ni tolerancias para aparentar éxito. No reemplaces componentes funcionales sin necesidad demostrada y pruebas de regresión. Si una característica previamente mencionada no existe en código, regístrala como pendiente y añádela sin perjudicar el resto. Toda migración a PRISM Core debe ser incremental y reversible.

======================================================================
3. ARQUITECTURA TÉCNICA
======================================================================

Conserva C++/JUCE/CMake y la infraestructura existente salvo justificación técnica documentada. Extrae PRISM Core como librería interna modular reutilizable, preferentemente enlazada por cada plugin sin dependencia de que el otro esté instalado. Separa filtros, dinámica, STFT/FFT, convolución, no linealidades, análisis, medidores, modelos, psicoacústica, optimización, referencias, comunicación entre instancias, estados, propuestas, benchmarking y UI compartida donde convenga. Mantén PRISM Q ligero; no cargues módulos de mastering ni modelos pesados innecesarios. Cada producto tendrá identificadores únicos, targets, presets, estados y binarios propios.

Define interfaces DSP con prepare/reset/process, latencia y tail, estados versionados y parámetros tipados. El mismo DSP se utiliza en manual, propuestas, adaptación y evaluación de candidatos. Separa estado deseado, estado activo de procesamiento y estado de preescucha. Utiliza snapshots inmutables, buffers preasignados y transferencias seguras entre hilos; no uses destrucción de objetos pesada en el hilo de audio. Maneja bloques variables, silencios, denormals, valores no finitos, entradas extremas, cambios de sample rate y layouts de canales.

La UI y la inteligencia trabajan fuera del hilo de audio. Prohíbe asignaciones dinámicas durante procesamiento estable, mutex bloqueantes, I/O, red, inferencia pesada y optimización impredecible en ese hilo. Asegura transiciones suaves, crossfades alineados cuando sean necesarios y publicación coherente de parámetros. Reporta latencia al host y valida la compensación; no cambies latencia silenciosamente ni dentro del callback de audio. Respeta las capacidades de cada formato/DAW.

======================================================================
4. MODALIDADES, CALIDAD Y RAPIDEZ
======================================================================

Manual: acceso a todos los controles, sin requerir IA ni cargar modelos innecesarios. Intelligent Assist: ANALYZE -> detectar -> generar y evaluar candidatos -> mostrar A/B/C y una recomendación principal -> comparar -> editar/aplicar. Auto Adaptive: adaptación musical continua opcional, desactivada por defecto, con intensidad, sensibilidad, velocidad, límites, confianza, historial, aprobación configurable, congelación, restauración y bloqueos. Distingue la dinámica DSP rápida de la adaptación musical lenta. Usa histéresis, suavizado y límites para evitar bombeo, cambios constantes de timbre y compensaciones contradictorias. En mastering permite congelar el resultado para una exportación consistente y reproducible.

Real-Time Quality: baja latencia y consumo, calidad profesional y muchas instancias. Maximum/Studio Quality: mayor resolución, FIR, lookahead, oversampling y precisión solo cuando las mediciones justifiquen el beneficio. Fase lineal no significa automáticamente mayor calidad. No cambies silenciosamente el sonido entre reproducción y renderizado offline. Permite perfiles explícitos de renderizado con latencia y advertencias apropiadas.

Niveles de profundidad de análisis independientes del DSP: Quick (primera solución conservadora rápida), Advanced (más candidatos) y Deep (optimización y validación más exhaustivas). Reutiliza features/FFT y análisis válidos, analiza progresivamente mientras suena el audio, paraleliza fuera del hilo crítico, limita tiempo/memoria y detén búsquedas cuando las mejoras marginales sean irrelevantes. Permite cancelación conservando el último candidato válido. Si faltan datos, muestra recomendación provisional y su incertidumbre. No afirmes haber analizado audio no recibido.

Objetivo UX inicial: hasta tres interacciones esenciales tras insertar el plugin y recibir suficiente audio (Analyze, revisar/recomendada, Apply); primera propuesta útil en pocos segundos después de disponer de material representativo, medida y no prometida arbitrariamente. Compara tiempo total con fase 5, incluyendo captura de audio, cálculo y esfuerzo manual. No sacrifiques calidad para cumplir un cronómetro. Incluye Analyze Entire Mix, Analyze & Master, Quick Master y Full Song Master cuando proceda.

======================================================================
5. PRISM Q — MOTOR PROFESIONAL Y PARIDAD FUNCIONAL
======================================================================

Audita la documentación oficial de Pro-Q 4 y crea una matriz completa de funcionalidades, incluidas las no enumeradas aquí. Para cada diferencia: estado real, evidencia, algoritmo propuesto, riesgo, dependencia, criterio de aceptación y prioridad. Mantén al menos 24 bandas.

5.1 Filtros: Bell, Low Shelf, High Shelf, Low Cut, High Cut, Notch, Band Pass, Tilt Shelf, Flat Tilt, All Pass cuando sea útil y Brickwall LP/HP. Pendientes 6–96 dB/oct y pendientes intermedias/continuas cuando sean matemáticamente apropiadas. Precisión de frecuencia, Q, ganancia, pendiente y canales Stereo/L/R/M/S. Corrige deformación cerca de Nyquist; compara SVF, biquads corregidos y diseños analógico-digitales. Garantiza estabilidad ante extremos y modulación. La curva dibujada debe representar el DSP real.

5.2 Fase: Zero Latency (mínima fase y latencia cero cuando compatible); Natural Response original, con respuesta analógica de referencia y corrección del warping; Linear Phase FIR de varias resoluciones, convolución optimizada y latencia compensada. Mide respuesta impulsional, fase, magnitud, group delay y pre-ringing. No anuncies un Brickwall ideal de latencia cero si no es viable: documenta compromisos y restricciones. La inteligencia puede recomendar modo de fase, no cambiarlo sin conocimiento del usuario.

5.3 Dynamic EQ: dinámica independiente por banda, umbral manual/automático, rango positivo/negativo, attack/release, knee/ratio cuando proceda, compresión/expansión, detectores peak/RMS, filtrado del detector, sidechain interno/externo, stereo link, L/R y M/S, lookahead opcional y visualización de reducción/expansión. Distingue corrección estática de temporal. Configura automáticamente TODOS los parámetros pertinentes mediante análisis de la señal: resonancia constante -> estática; resonancia ocasional -> dinámica; sibilancia -> control selectivo; graves variables -> reducción dinámica; transientes valiosos -> protección. Evita clics, modulación excesiva, bombeo e inestabilidad. Integra en A/B/C y manual desde la primera versión funcional.

5.4 Spectral Dynamics: procesamiento selectivo dentro de bandas, no solo un EQ dinámico convencional. Investiga STFT, bancos de filtros y multirresolución, reconstrucción overlap-add y condiciones de reconstrucción perfecta. Incluye resolución, threshold automático/manual, rango, attack/release, selectividad, suavizado temporal/frecuencial, sidechain, M/S y protección de armónicos, formantes y transientes. Evalúa expansión cuando sea apropiada. Mide reconstrucción sin ganancia espectral, alineación temporal, musical noise, aliasing, sonido metálico y pérdida de definición. Gestiona bandas solapadas y evita correcciones duplicadas. La inteligencia decide entre estática, dinámica y espectral según evidencia, no por complejidad.

5.5 EQ Match/Reference Intelligence: acepta archivos compatibles, señales sidechain, otras instancias, espectros guardados, perfiles de instrumento/género y referencias múltiples. Permite seleccionar segmentos, ponderar referencias, suavizar, limitar bandas/ganancia, seleccionar regiones y proteger frecuencias. Compensa sonoridad. Considera diferencias de arreglo, registro, dinámica, tonalidad e instrumentación. Convierte resultados a filtros paramétricos editables, no impongas una resta espectral ciega.

5.6 Character: Clean, Subtle/Gentle y Warm u otros modos originales validados. Saturación suave opcional, drive/mix, compensación de ganancia, control de armónicos y antialiasing/oversampling si mejora las mediciones. Clean sin no linealidad intencionada. No actives saturación silenciosamente; muéstrala en propuestas y permite desactivarla.

5.7 Herramientas adicionales: EQ Sketch y ajuste de filtros desde curva dibujada, Spectrum Grab, edición múltiple y numérica, bandas desde picos, solo/bypass, gain scale/auto gain, Delta alineado, analizador pre/post/externo configurable (velocidad, rango, resolución, inclinación, freeze), visualización de fase, notas musicales, presets, copiar/pegar bandas/estados, medidores, inversión de polaridad, MIDI Learn donde sea viable, automatización de host y pantalla completa. Soporte multicanal e inmersivo progresivo hasta layouts equivalentes a 9.1.6 cuando formatos y hosts lo permitan, sin afirmar certificación Dolby. Separa requisitos de paridad documentada de extensiones propias.

======================================================================
6. PRISM INTELLIGENCE 2.0 — MEJORA DE LA AUTOMATIZACIÓN
======================================================================

No añadas módulos profesionales que solo funcionen manualmente. Cada módulo pertinente debe exponer parámetros al optimizador, admitir bloqueos y tener pruebas de decisiones automáticas. Conserva el flujo existente A/B/C.

Mejora clasificación de instrumentos, voces, buses, mezclas, fuentes múltiples y desconocidas. Evalúa musicnn/modelos existentes antes de reemplazarlos; compara tamaño, precisión, licencias, latencia y consumo. Mide precision/recall/F1 por clase, matrices de confusión y calibración de confianza. Separa grabaciones de entrenamiento, validación y prueba por fuente/artista cuando corresponda. Usa únicamente datasets legítimos y con licencia compatible. Permite selección manual y abstención ante baja confianza.

Diagnostica resonancias persistentes/temporales, armónicos naturales, formantes, sibilancia, aspereza, barro, nasalidad, exceso/falta de graves, cuerpo, presencia, aire, brillo, dinámica, transientes, fase, estéreo, enmascaramiento y headroom. No conviertas características musicales naturales en defectos. Resuelve expresamente las limitaciones de detección tonal amplia y clasificación descritas en la auditoría de fase 5, sin inventar diagnósticos.

Utiliza perfiles profesionales estadísticos con rangos aceptables según instrumento, registro, función musical, género y contexto. Usa referencias aportadas por el usuario y modelos psicoacústicos adecuados. No implementes una curva universal ni aprendizaje personal. Las explicaciones deben derivarse de mediciones y diagnósticos reales, incluir incertidumbre y no confundir correlación con causa.

Amplía el optimizador para seleccionar cantidad/tipo de bandas, frecuencia, Q, ganancia, pendiente, canal, fase recomendada, estática/dinámica/espectral, thresholds, attack/release, rango, selectividad y correcciones complementarias. En PRISM Master añade selección y orden de módulos, sus parámetros, objetivos de sonoridad, ceiling, calidad y procesamiento estéreo. Usa búsqueda multiobjetivo, candidatos deterministas o heurísticas verificadas y refinamiento progresivo. Evalúa fragmentos de AUDIO REAL PROCESADO con el mismo DSP de reproducción; mide efectos secundarios, no solo curvas teóricas. Verifica candidatos en otras secciones disponibles; evita sobreajuste a un fragmento.

Objetivos: naturalidad, fidelidad tímbrica, claridad, equilibrio, separación, transientes, armónicos, dinámica, imagen estéreo, compatibilidad mono, sonoridad, headroom, ausencia de artefactos, latencia, CPU y mínima intervención. Impón restricciones duras de estabilidad, clipping no intencionado y límites de seguridad musical: una puntuación alta de claridad no compensa una degradación grave. Usa soluciones Pareto u otras estrategias multiobjetivo justificadas, no una puntuación universal de calidad musical. Descarta candidatos inválidos. Si nada requiere corrección, recomienda bypass o corrección mínima.

Confidence Engine: diagnóstico calibrado, reducción de intervención y alternativas conservadoras ante incertidumbre. Diferencia defecto, intención artística y diferencia respecto de referencia. Preserva texturas, dinámica expresiva, oscuridad, distorsión artística, ambiente, carácter vintage y profundidad cuando proceda. No impongas un sonido brillante, comprimido o amplio a todas las grabaciones.

======================================================================
7. A/B/C, REFINAMIENTO Y CONTROL DEL USUARIO
======================================================================

Genera internamente múltiples candidatos, selecciona tres soluciones musicalmente justificadas y recomienda la mejor según evidencia y objetivo, no siempre B ni la más fuerte. Las alternativas no son presets universales ni simples cambios de volumen. Conserva nombres y objetivos adaptados al instrumento; en mastering pueden ser Natural Studio, Balanced Professional y Modern Release u otros objetivos contextuales. No fuerces diferencias artificiales cuando las tres opciones no aporten mejoras reales; conserva el flujo A/B/C y explica similitudes o recomienda no procesar.

Preescucha A/B/C, original y versión personalizada sin cambiar estado aplicado. Comparación a ciegas aleatorizada, alineada en tiempo y a igual sonoridad; oculta curvas/identidad en ese modo. En mastering permite además comparar a nivel real de salida. La compensación de monitoreo no debe alterar el master exportado; si el host no separa monitoreo y render, desactiva/advierte y valida explícitamente el modo de exportación. Incluye Delta, comparación de referencias, historial, Undo/Redo, restauración y presets. Conserva ediciones separadas por alternativa.

Lock & Reoptimize: bloquea bandas, parámetros, pistas, módulos, modos de fase y objetivos. Al editar una propuesta, preserva los cambios protegidos, modifica únicamente parámetros permitidos, mide consecuencias y muestra antes/después. Permite recuperar la propuesta original. No sobrescribas cambios manuales ni los compenses indirectamente mediante otras bandas sin consentimiento. Define interacción clara entre automatización del host, edición manual y Auto Adaptive; los bloqueos y autoridad del usuario tienen prioridad.

Quick Controls / refinamiento por intención musical: más claro, cálido, brillante, profundo, definido, natural, presente, dinámico, amplio, con pegada, con sonoridad o menos agresivo/embarrado/procesado. Traduce cada intención a objetivos del optimizador basados en el audio, no a boosts fijos. Reutiliza cálculos, evalúa efectos colaterales y no repitas todo el análisis. No necesitas un LLM; empieza con controles estructurados. Si se investiga lenguaje natural, será opcional y local, sin dependencia externa obligatoria.

======================================================================
8. INTELLIGENT MIX NETWORK Y OPTIMIZACIÓN DE MEZCLA
======================================================================

Implementa comunicación local entre instancias de PRISM Q y, opcionalmente, PRISM Master. Intercambia features resumidas: identidad/pista/grupo/bus, instrumento, confianza, espectro, sonoridad, actividad temporal, transientes, dinámica, posición estéreo, bandas/estado y prioridad musical. Diseña protocolo versionado, aislamiento por sesión/proyecto, identidad de instancias, eliminación, reconexión, expiración, concurrencia y procesos separados cuando el host lo permita. Evita compartir audio bruto por defecto, bloqueos y contaminación entre proyectos.

Detecta enmascaramiento según coincidencia temporal y espectral, niveles relativos, psicoacústica, función musical, armónicos y estéreo. Compartir frecuencias no implica conflicto. Permite prioridades editables (voz, bajo/bombo, acompañamiento, buses). Genera correcciones complementarias mínimas, con EQ estática, dinámica o espectral. Evita bucles entre instancias con coordinación central, límites de intervención, transacciones versionadas y criterio de convergencia.

Analyze Entire Mix: detecta instancias participantes, analiza simultáneamente, identifica problemas y genera tres estrategias coordinadas, muestra cambios por pista y recomienda una alternativa. Permite preescucha global cuando el host y la arquitectura lo permitan, proteger pistas/bandas, aprobar explícitamente y deshacer globalmente. Implementa commit/rollback coherente y manejo de instancias que desaparecen. No modifiques pistas ajenas ni simules acceso a todo el DAW. Si no puedes crear rutas sidechain automáticamente, indica cómo configurarlas; no prometas capacidades de enrutamiento no expuestas por el host. Si el análisis es parcial, muestra cobertura y limitaciones. Permite edición central de instancias donde sea viable.

PRISM Master podrá recibir contexto de PRISM Q para detectar problemas que conviene corregir en la mezcla, evitar doble procesamiento y sugerir cambios específicos. Toda modificación de pistas requerirá aprobación. Evita ciclos infinitos mix-to-master. Ambos plugins deben funcionar independientemente sin esta red.

======================================================================
9. PRISM MASTER — CADENA PROFESIONAL MODULAR
======================================================================

Desarrolla el plugin independiente cuando PRISM Core y los módulos esenciales de PRISM Q sean estables. Compara exhaustivamente con Ozone Advanced y otros referentes. Reutiliza EQ paramétrica, dinámica, espectral y referencias. Cada módulo debe poder activarse/desactivarse, editarse y ordenarse dentro de restricciones técnicas; los módulos inactivos no deben consumir CPU innecesariamente.

9.1 Broadband Compressor: threshold, ratio, knee, attack/release manual/auto, makeup, peak/RMS, filtrado del detector, stereo link, M/S, lookahead opcional, mezcla paralela y medición. Evalúa curvas estáticas/dinámicas, distorsión de graves, recuperación, transientes y bombeo. Implementa comportamiento transparente y otros caracteres únicamente si están validados. No comprimas si no hace falta.

9.2 Multiband Compressor/Expander: regiones independientes, crossovers configurables, compresión/expansión, stereo link, M/S, ganancias y protección de transientes. Verifica reconstrucción de señal, fase, latencia y neutralidad con ganancias unitarias. Evalúa filtros de crossover de fase mínima y lineal según propósito. Evita cambios tonales no intencionados.

9.3 Spectral Mastering: adapta el motor espectral a mezclas completas, con selectividad, límites conservadores, Delta, protección de armónicos/formantes/transientes, profundidad y espacialidad. Reduce acumulaciones y aspereza sin eliminar vida musical.

9.4 Transient Shaping: ataque y sustain, banda completa y multibanda si procede, sensibilidad adaptativa, M/S, compensación de ganancia y protección armónica. Evalúa pegada frente a distorsión y preservación de envolventes.

9.5 Harmonic Exciter/Character: Clean, Warm, Tube-inspired, Tape-inspired y saturación suave u otros modelos originales validados; drive/mix, multibanda cuando beneficie, compensación, antialiasing y oversampling. Mide espectros de armónicos, THD+N e intermodulación. No uses carácter artificial para ocultar defectos.

9.6 Stereo Imager: ancho global y por bandas, M/S, balance, goniometer/vectorscope, correlación, compatibilidad mono, energía lateral y control de graves. No ensanches automáticamente todo ni conviertas todos los graves a mono. Evalúa cancelaciones y traducción a altavoces pequeños.

9.7 Intelligent Bass Control: subgraves, resonancias, energía, dinámica, armónicos, compatibilidad mono y traducción. Combina EQ, dinámica, multibanda, espectral, saturación y estéreo únicamente cuando resulte necesario.

9.8 Clipper: soft/hard clipping opcional, oversampling, reducción de aliasing, compensación, control y medición de picos/distorsión. Selección inteligente antes de limitación cuando aporte una mejora demostrable, no a costa de artefactos perjudiciales.

9.9 True Peak Limiter: objetivo competitivo Pro-L 2 y Ozone Maximizer. Ceiling, lookahead, release manual/auto, stereo link, oversampling, protección de transientes, estilos de respuesta transparente/punchy/dynamic/modern/loud, reducción de ganancia, medición y latencia. Investiga arquitecturas predictivas originales y valida picos entre muestras en señales exigentes. Optimiza sonoridad compatible con calidad musical, no volumen máximo. Si la meta requiere distorsión o reducción excesivas, recomienda un objetivo inferior y explica el compromiso. Revalida true peak al final de la cadena, incluyendo etapas posteriores y cuantización; no prometas ausencia de overs tras codificación con pérdida sin verificar el archivo codificado.

9.10 Metering: LUFS Integrated/Short-Term/Momentary, Loudness Range, True Peak dBTP, sample peak, RMS, crest factor, headroom, indicadores dinámicos claramente definidos, historial, espectro, balance tonal, reducción de ganancia, correlación y vectorscope. Implementa y valida conforme a revisiones vigentes aplicables de ITU-R BS.1770 y EBU R128, con señales de prueba reconocidas. No sustituyas medidores reales por animaciones.

9.11 Dithering: TPDF y noise shaping solo si validado, 16/24 bits, desactivado por defecto. Aplica una sola vez al final cuando se cuantice a menor profundidad; advierte si el host realizará dithering o cambios posteriores. No afirmes controlar cuantización de exportación que el host no delega al plugin.

9.12 Investigación avanzada: recuperación perceptual de dinámica/transientes, claridad y separación local de fuentes (voz, bajo, batería, resto) para EQ/dinámica/balance selectivos de stems. Evalúa reconstrucción, fase, artefactos, diafonía, licencias, latencia y consumo. Opcional, no dependencia de PRISM Q. No prometas recuperar información destruida por clipping/compresión. No declares equivalencia con capacidades avanzadas de Ozone hasta validar implementación real.

======================================================================
10. INTELLIGENT MASTERING Y REFERENCIAS
======================================================================

Analyze & Master: diagnostica mezcla, equilibrio tonal, energía, dinámica global y regional, transientes, graves, resonancias, claridad, aspereza, presencia, estéreo, mono, clipping, headroom, LUFS, true peak y diferencias entre secciones. Distingue lo corregible en mastering de problemas de grabación/mezcla; recomienda corrección en PRISM Q si hay evidencia y aprobación. No simules acceso a instrumentos aislados desde un master estéreo.

Selecciona automáticamente módulos, orden válido, parámetros, intensidad, fase/calidad recomendadas, lookahead, oversampling, objetivo LUFS/ceiling y protección dinámica. Genera candidatos, procesa audio real representativo, mide, descarta artefactos, refina y verifica en otras secciones. Mantén cadena mínima y restricciones de orden: limitación/medición final y dithering al final cuando corresponda. No introduzcas módulos ocultos. No apliques compresión, saturación ni ampliación si no se justifican.

Genera tres cadenas A/B/C completas editables y una recomendación principal. Usa comparación ciega y a igual sonoridad más comparación de nivel de salida real, Lock & Reoptimize y controles musicales. Conserva estados independientes y reoptimiza solo lo permitido. El usuario podrá aceptar en una acción o editar todos los controles. Auto Adaptive opcional con congelación para un master consistente.

Quick Master usa fragmentos representativos; Full Song Master evalúa toda la canción incluyendo secciones de distinta intensidad y colas. En un VST/AU/CLAP normal el audio llega durante reproducción/render: no presupongas acceso aleatorio a la canción, ni render autónomo del DAW. Ofrece captura progresiva, importación de WAV/FLAC u otros formatos admitidos y análisis offline en Standalone cuando proceda. Usa archivos temporales acotados y limpieza segura si hace falta. Indica qué porcentaje/segmentos se analizaron. No confundas una predicción LUFS con medición integrada del archivo completo.

Referencias múltiples: balance tonal, dinámica, sonoridad, transientes, energía por regiones, estéreo y armónicos. Selección de segmentos, ponderación, intensidad, protección de regiones, level match y comparación inmediata. No copies una referencia de distinta instrumentación/arreglo de forma ciega. Perfiles profesionales si no hay referencias.

Destinos configurables: streaming, CD, video, descarga digital, acústico, electrónico, comercial, dinámico, alta sonoridad y personalizado. Consulta normas vigentes cuando corresponda. Distingue requisitos técnicos, normalización de reproducción y criterio artístico. No impongas -14 LUFS como obligación universal. Permite editar LUFS, true peak y profundidad de bits, advierte compromisos de sonoridad y valida el resultado final real.

======================================================================
11. UX/UI PROFESIONAL
======================================================================

Identidad propia. Simple: diagnóstico, recomendada, A/B/C, intención musical, intensidad, comparar y aplicar. Advanced: todos los parámetros, edición directa/números, selección múltiple, atajos, tooltips y controles contextuales. Ambos manipulan el mismo estado. No obligues a abrir múltiples ventanas para tareas frecuentes. PRISM Q: gráfico interactivo, espectros, nodos, curva dinámica y espectral, fase opcional, colisiones, espectro externo, red de instancias y propuestas. PRISM Master: cadena modular, resumen de master, LUFS/true peak/dinámica/estéreo, medidores, referencias y vista detallada por módulo. Visualiza estado real, confianza, limitaciones y progreso; permite cancelar y conservar candidatos válidos. Conserva funcionalidades de fase 5.

Incluye escalas configurables (3/6/12/30 dB cuando proceda), HiDPI, redimensionamiento, fullscreen, accesibilidad, teclado, presets, copiar/pegar, ayuda contextual y renderizado eficiente. No copies la interfaz de FabFilter/Sonible/Ozone. Prueba tareas reales: obtener propuesta, comparar, refinar, bloquear, deshacer, abrir proyectos y exportar. Mide clics, tiempo y errores, no solo apariencia.

======================================================================
12. RENDIMIENTO, DSP Y COMPATIBILIDAD
======================================================================

Mide antes y después de cualquier optimización. Evalúa SIMD SSE/AVX/NEON con fallback portable, FFT, convolución particionada, caché, vectorización, preasignación, suspensión de módulos inactivos y paralelización segura. Oversampling 2x/4x/8x u otros factores solo si reduce aliasing u otros errores sin perjuicio excesivo; valida filtros de conversión, latencia y transientes. Usa precisión de 64 bits donde exista beneficio medible. Protege memoria, estados, límites y denormals; evita trabajo impredecible en tiempo real. Mide CPU promedio, percentiles altos de tiempo de callback, deadlines incumplidos y memoria con 1/10/50/100 instancias en hardware representativo (no garantices esas cifras en cualquier equipo).

Prioriza Windows x64, macOS Apple Silicon, macOS Intel cuando sea viable, Linux x64; VST3 y Standalone primero, AU en macOS y CLAP cuando se valide integración/licencias. Evalúa AAX/AudioSuite por separado, condicionado a SDK, licencias y recursos, sin retrasar formatos principales. Mantén compatibilidad de proyectos, identificadores y automatización. Prueba cambios de sample rate, buffers variables, automatización, latencia, render offline, guardado/restauración, múltiples instancias, UI repetida, estados inválidos y sesiones largas. Valida en Synkopa, REAPER, FL Studio, Ableton Live, Logic Pro, Cubase, Bitwig y Studio One según plataforma y disponibilidad legítima. Diferencia compatibilidad teórica de comprobada. No afirmes soporte de hosts o formatos no ensayados.

======================================================================
13. VALIDACIÓN TÉCNICA Y PERCEPTUAL
======================================================================

Crea pruebas reproducibles por módulo y end-to-end con señales sintéticas y audio real licenciado. Mide magnitud, fase, impulso, group delay, precisión frecuencia/Q/ganancia, comportamiento cerca de Nyquist, THD+N, IMD, aliasing, ruido, pre-ringing, discontinuidades, respuesta dinámica, reconstrucción espectral/crossovers, transientes, estéreo/mono, LUFS, true peak, latencia, bypass, CPU y memoria. Usa 44.1/48/88.2/96/176.4/192 kHz y buffers 32/64/128/256/512/1024/2048 más tamaños variables y extremos; registra condiciones, versión y hardware. Incluye silencios, impulsos, senos, multitonales, sweeps, ruido, señales de máximo pico, automatización extrema y estados corruptos. Comprueba equivalencia entre renders y latencia reportada según configuración.

Metas iniciales (no resultados ya logrados): error estático inferior a 0.1 dB frente a referencia matemática en condiciones nominales especificadas; diferencia de sonoridad inferior a 0.1 LU en comparaciones controladas; ausencia de NaN/Inf; cero asignaciones en callback estable; latencia correcta; bypass neutro y alineado; reconstrucción espectral validada; true peak dentro de tolerancia definida y contrastada con medidor independiente; medición conforme a estándares; sin clipping no intencionado con headroom suficiente; Pluginval strictness 10 donde sea aplicable; sin crashes en estrés ni regresiones críticas de fase 5. Define tolerancias por algoritmo, frecuencia y condición antes de medir. No manipules pruebas; justifica cambios técnicamente necesarios.

Valida inteligencia por separado: exactitud de clasificación, falsos positivos, corrección de defectos conocidos, abstención en señales sanas, intervenciones innecesarias, conservación de armónicos/transientes, calidad de propuestas y confianza calibrada. Usa voces, guitarras, bajo, piano, batería, sintetizadores, cuerdas, instrumentos acústicos y mezclas de pop/rock/electrónica/jazz/clásica/hip-hop y otros géneros. Incluye material ya profesional y grabaciones difíciles. Separa datos de desarrollo y evaluación final. No optimices solo para señales sintéticas.

Pruebas humanas: A/B, ABX para discriminación, preferencias ciegas aleatorizadas a igual sonoridad, comparación fase 5/manual/automática y con referentes. Evalúa con ingenieros y principiantes cuando estén disponibles, monitores, audífonos, altavoces pequeños, mono y sistemas habituales. Registra protocolo, muestras, participantes, incertidumbre y sesgos. No inventes escuchas ni resultados. Si no hay evaluadores, prepara el kit y marca pendiente. La calidad musical no se demuestra solo con THD o una métrica espectral.

Time-to-Professional-Result: compara tiempo de captura, análisis y optimización, número de interacciones, parámetros editados, reanálisis, correcciones posteriores, calidad/preferencia y consistencia, frente a fase 5 y flujos manuales/automáticos de referencia. Busca menor esfuerzo para una calidad igual o superior; no reduzcas el tiempo produciendo resultados deficientes.

Comparaciones comerciales: usa copias legítimas disponibles y pruebas externas de caja negra, mismas fuentes, configuración equivalente, latencia y sonoridad alineadas. Pro-Q 4, Sonible, Ozone, Pro-L 2, Pro-C, Pro-MB, Soothe2 cuando corresponda. Si no hay acceso, usa referencias matemáticas y herramientas abiertas como línea provisional y marca comparativa pendiente. Distingue paridad funcional, técnica y perceptual. No declares superioridad sin evidencia.

======================================================================
14. SYNKOPA — COMPATIBILIDAD Y COMPARATIVA OBLIGATORIA
======================================================================

Referencia inicial verificada: Synkopa v0.9.53, publicada el 10-12-2026, con VST3 y soporte CLAP en Windows/Linux/macOS. No fijes esta versión como última para siempre: antes de la comparación final consulta https://github.com/miskibin/synkopa/releases/latest y registra versión estable, commit, fecha, SO, formato y documentación correspondientes. Revisa código público y documentación de la versión con licencia respetada. No modifiques Synkopa para obtener ventajas artificiales ni supongas que sus efectos carecen de una función solo porque no está documentada.

Compara PRISM Q con Parametric EQ y el asistente de mezcla nativo de Synkopa; compara PRISM Master con Master y, además, con una cadena nativa equivalente de EQ, compresión/multibanda, saturación, estéreo, limiter y Analyzer cuando sea pertinente. Según documentación inicial, Parametric EQ ya ofrece formas de filtros, M/S, dinámica, sidechain y analizador pre/post; Master analiza el render de la canción y configura EQ tonal, compresión de tres bandas, ancho estéreo, clipper y limitador true peak, con controles editables y level match. Synkopa tiene acceso nativo al proyecto, ventaja que un plugin externo no necesariamente posee. Comprueba cualquier cambio de funciones en la versión evaluada.

Matriz PRISM Q vs Synkopa: bandas/filtros, precisión, Nyquist, fase/latencia, dinámica, sidechain, dinámica espectral, M/S, analizador, identificación y diagnóstico, enmascaramiento, coordinación de pistas, EQ Match, A/B/C, comparación ciega, edición/bloqueos, reoptimización, adaptación continua, CPU/memoria, facilidad y tiempo hasta resultado. Matriz PRISM Master vs Master nativo y cadena equivalente: análisis de canción, EQ, dinámica/espectral, compresión, transientes, saturación/clipper, estéreo/mono, true peak, LUFS, dithering, referencias, cadenas adaptativas, tres masters, aprobación y refinamiento, latencia, CPU y calidad. Marca cada función como implementada/probada, parcial, ausente confirmada, no documentada o pendiente de medir; cita fuentes y commit.

Instala y escanea los binarios de ambos plugins en Synkopa cuando el entorno permita ejecutar el DAW. Prueba VST3 y CLAP si ambos están compilados, GUI nativa, parámetros, automatización, sidechain, compensación de latencia, proyectos guardados/restaurados, múltiples instancias, procesamiento/render offline y exportación sin clipping adicional. En macOS verifica binarios Apple Silicon o Universal. Comprueba casos de mezcla real y master final; documenta si algún enrutamiento/función externa no es admitido. No afirmes compatibilidad solo porque el formato coincide.

Compara audio a igualdad de sonoridad y también al objetivo real de LUFS/true peak, misma canción y entrada, mismas condiciones, sin duplicar limitadores; mide output real, artefactos, transientes, dinámica y tiempo requerido. Evita juzgar por mayor volumen. Para el mastering compara tanto flujo rápido integrado de Synkopa como calidad final de cadenas equivalentes; registra separadamente el tiempo de captura de audio exigido a un plugin externo. Haz pruebas humanas cuando sea posible.

Entrega docs/SYNKOPA_COMPARISON.md y un informe legible con matrices, metodología, gráficos/CSV si procede, resultados, evidencias y limitaciones. Clasifica fortalezas reales de cada producto sin inventar puntuaciones. Si Synkopa es mejor en una dimensión importante, investiga y corrige PRISM cuando sea técnicamente viable; documenta ventajas estructurales del DAW que un plugin externo no pueda reproducir. No prometas superioridad por la cantidad de funciones. Este informe debe estar actualizado a la versión estable comprobada al finalizar el proyecto.

======================================================================
15. ROADMAP INCREMENTAL Y CRITERIOS DE AVANCE
======================================================================

Respeta la numeración histórica del repositorio. La siguiente secuencia es una propuesta de dependencias: adapta nombres y subfases al ROADMAP.md real sin borrar historial ni marcar avances inexistentes. No inicies toda la suite simultáneamente. Cada etapa debe dejar una versión funcional y verificable. Integra la automatización de cada módulo desde su primera versión funcional; no la pospongas hasta el final.

Fase 5.1 — Auditoría y estabilización: referencia congelada, pruebas actuales, análisis de limitaciones, benchmarks, matrices Pro-Q/Sonible/Ozone/Synkopa, criterios de aceptación y arquitectura incremental.
Fase 6 — Dynamic EQ: dinámica por banda, detectores y sidechain, parámetros manuales y automáticos, integración con A/B/C y pruebas.
Fase 6B — Professional DSP: precisión cerca de Nyquist, filtros adicionales, Natural Response, fase lineal avanzada, transiciones y rendimiento.
Fase 6C — Spectral Dynamics: reconstrucción y procesamiento selectivo, protección musical, integración automática y validación de artefactos.
Fase 7 — Intelligent Mix Network: comunicación, grupos, enmascaramiento, coordinación de pistas, aprobación y rollback global.
Fase 8 — Reference Intelligence: EQ Match, perfiles profesionales, mejoras del clasificador y optimización de candidatos sobre audio real.
Fase 8B — Auto Adaptive: adaptación continua opcional, Lock & Reoptimize, estabilidad, intención musical y niveles Quick/Advanced/Deep.
Fase 9 — Character: saturación opcional, antialiasing y validación.
Fase 10 — Professional UX: Simple/Advanced, edición profesional, interfaz de instancias, rapidez, accesibilidad y visualización.
Fase 11 — PRISM Q Professional: rendimiento, compatibilidad, validación técnica/perceptual y compilación de un candidato de lanzamiento independiente. Corrige defectos prioritarios antes de ampliar alcance.
Fase 12 — PRISM Core: consolidación de tecnología compartida y refactorización incremental; puede comenzar antes cuando beneficie a PRISM Q. Valida compatibilidad y evita duplicar DSP.
Fase 13 — PRISM Master Essential: target independiente, cadena modular, EQ, compresor, multibanda, medidores, estéreo, limitador true peak y dithering.
Fase 13B — PRISM Master Advanced: transientes, spectral mastering, Bass Control, excitación, saturación, clipper y referencias.
Fase 14 — Intelligent Mastering: Analyze & Master, evaluación y selección de cadenas, A/B/C, recomendación, edición, Quick/Full Song Master y objetivos de distribución.
Fase 14B — Investigación avanzada: stems, recuperación dinámica, claridad y técnicas adicionales de Ozone cuando aporten calidad demostrable. No bloquees funcionalidades esenciales por investigación abierta; conserva objetivos pendientes explícitos.
Fase 15 — PRISM Master Professional: optimización, pruebas, UX, compatibilidad, candidato de lanzamiento y documentación.
Fase 16 — Suite Integration: flujo opcional mix-to-master, coordinación y recomendaciones aprobadas; pruebas end-to-end de ambos plugins.
Fase 17 — Validación, compilación final y entrega: build Release limpio de ambos productos, pruebas automatizadas, Pluginval, smoke tests, paquetes, artefactos, validación en Synkopa y comparativas finales. Si aparecen defectos, corrige y repite el ciclo. Solo declara terminado aquello que esté respaldado por evidencia.

No desarrolles funcionalidades experimentales a costa de estabilizar filtros, dinámica, limitador, medición e inteligencia. Prioriza calidad y musicalidad, estabilidad y deadlines de audio, automatización, control del usuario, tiempo de trabajo, eficiencia y mantenibilidad, en ese orden. Si una fase requiere decisiones de arquitectura, prueba primero alternativas reversibles. Identifica tareas independientes que puedan avanzar si existe un bloqueo externo.

======================================================================
16. METODOLOGÍA, AUDITORÍA INDEPENDIENTE Y DEFINITION OF DONE
======================================================================

Para cada subfase: inspecciona el código y los resultados previos; investiga y compara alternativas; define criterios de aceptación antes de implementar; desarrolla código real; conecta UI/estado/DSP y automatización; agrega pruebas unitarias e integración; compila; ejecuta regresiones; mide rendimiento; corrige causa raíz de fallos; documenta; registra un commit descriptivo si el entorno y permisos lo permiten. Conserva ramas de trabajo y no publiques cambios no validados en main. No hagas push, publicación de releases públicos ni cambios remotos destructivos sin autorización aplicable. No marques una tarea completa solo porque compile o muestre controles en pantalla.

Auditoría independiente por especialidad: DSP (matemática y precisión), mezcla y mastering (criterio musical), IA (diagnóstico/optimizador), performance (CPU/latencia/memoria), QA (regresiones/hosts), UX (tareas reales y tiempo). Usa agentes especializados si están disponibles y permiten revisión independiente; si no, realiza revisiones diferenciadas. Una revisión automática no equivale a una escucha humana profesional.

Gates de calidad:
G1 Funcional: código real, controles conectados, estado editable y reversible, manual y automático cuando aplique.
G2 Técnico: mediciones, tolerancias, pruebas unitarias e integración exitosas.
G3 Estabilidad: estrés, compatibilidad, tiempo real, automatización y regresiones.
G4 Musical: evaluación de material variado, casos sanos y problemáticos, decisiones inteligentes sin sobreprocesamiento.
G5 Profesional: comparaciones independientes y evaluaciones auditivas humanas frente a referencias.

Una funcionalidad solo se considerará terminada al cumplir sus criterios aplicables, conservar compatibilidad, estar documentada y funcionar en las plataformas declaradas. No confundir implementado, integrado, compilado, probado, validado técnicamente y validado perceptualmente. No declares paridad profesional si G5 sigue pendiente. Los bloqueos por licencias, hardware, evaluadores o acceso deben constar con precisión, no convertirse en éxitos ficticios.

Autonomía: decide cuestiones técnicas reversibles usando evidencia. Consulta al propietario si implica eliminar funciones, romper compatibilidad, introducir costes, servicios externos o dependencias propietarias, cambiar licencias, identidad del producto u objetivos aprobados. No detengas todo el desarrollo por una decisión menor. Audita licencias de JUCE, código, modelos, datasets, SDK y redistribución; no descargues ni uses material no autorizado. Protege secretos de CI y no incluyas credenciales en artefactos.

======================================================================
17. DOCUMENTACIÓN Y CONTINUIDAD ENTRE SESIONES
======================================================================

Mantén MASTER_SPEC.md como especificación principal consolidada. Actualiza CLAUDE.md (instrucciones breves y enlace a la especificación), README.md, ROADMAP.md y ARCHITECTURE.md sin perder historia. Conserva o crea en docs/:
- BASELINE_PHASE5.md
- PRO_Q4_GAP_ANALYSIS.md
- SONIBLE_GAP_ANALYSIS.md
- OZONE_GAP_ANALYSIS.md
- SYNKOPA_COMPARISON.md
- PRISM_CORE_SPEC.md
- PRISM_MASTER_SPEC.md
- PROFESSIONAL_DSP_SPEC.md o DSP_SPEC.md
- INTELLIGENCE_SPEC.md
- VALIDATION_PLAN.md
- BENCHMARK_HISTORY.md
- IMPLEMENTATION_STATUS.md
- NEXT_TASK.md
- DECISIONS.md
- LIMITATIONS.md
- TEST_REPORT.md
- DEPENDENCIES.md
- FINAL_BUILD_REPORT.md
- FINAL_COMPARISON.md

Reutiliza los documentos equivalentes existentes en lugar de duplicarlos. Mantén una matriz trazable de requisitos con estados: pendiente, investigación, implementación, parcial, implementada, compilada, probada, validada técnicamente y validada perceptualmente. Registra commit, fuentes, pruebas exactas, resultados, fallos preexistentes/nuevos, benchmarks y próximos pasos. No uses porcentajes de avance arbitrarios.

Cuando se aproxime el límite de contexto, guarda un checkpoint seguro de la tarea, ejecuta las pruebas disponibles, registra estado real, bloqueos, archivos y siguiente tarea concreta. Al iniciar nueva sesión lee MASTER_SPEC.md, CLAUDE.md, ROADMAP.md, IMPLEMENTATION_STATUS.md, NEXT_TASK.md, decisiones relevantes y cambios de Git; continúa sin repetir auditorías completas vigentes. No afirmes que puedes seguir trabajando en segundo plano si la sesión o permisos no lo permiten.

======================================================================
18. COMPILACIÓN FINAL OBLIGATORIA Y DISTRIBUCIÓN DE AMBOS PLUGINS
======================================================================

Este apartado es un requisito explícito del propietario. NO TERMINE EL PROYECTO SOLO CON CÓDIGO FUENTE. Cuando se complete la implementación planificada y se superen las pruebas aplicables, ejecuta una compilación Release real y reproducible de PRISM Q y PRISM Master. Compila también y prueba de manera incremental tras cada subfase para que el build final no sea la primera integración. Si el entorno actual no dispone de todas las plataformas, utiliza la infraestructura de CI autorizada o documenta y proporciona instrucciones verificables para las plataformas pendientes; no inventes artefactos ni resultados.

18.1 Preparación
- Verifica estado Git y commit exacto que se va a compilar; conserva cambios del usuario y evita incluir archivos de desarrollo innecesarios.
- Establece versiones coherentes de ambos productos y PRISM Core, IDs propios, changelog, dependencias y requisitos de sistema. Fija versiones reproducibles de compilador, CMake, JUCE, SDK y modelos; comprueba licencias.
- Revisa los scripts existentes, incluidos build_windows.bat y .github/workflows/build.yml si están presentes. Conserva su funcionamiento para PRISM Q y amplíalos de forma segura para PRISM Master. No presupongas nombres de targets: confirma los reales en CMake y define targets independientes de ambos productos.
- Usa directorios de build limpios por plataforma/configuración y configura Release con toolchains correctas. No elimines trabajo local ni directorios del usuario sin autorización.

18.2 Plataformas y formatos
- Windows x64: PRISM Q.vst3, PRISM Master.vst3 y aplicaciones Standalone de ambos. Mantén compatibilidad con el procedimiento existente de Visual Studio/CMake; genera paquetes o instaladores seguros y desinstalación clara.
- macOS Apple Silicon: VST3, AU y Standalone de ambos. Evalúa Universal/Intel según toolchain y disponibilidad, diferenciando soporte de pruebas reales. Firma/notariza solo con credenciales y autorización legítimas; si no están disponibles, indica estado sin firma/notarización e instrucciones seguras de instalación. No prometas Gatekeeper aprobado.
- Linux x64: VST3 y Standalone de ambos, paquetes o archivos comprimidos con dependencias y requisitos claros; documenta distribución/toolchain y versión mínima comprobada.
- CLAP para ambos en Windows/macOS/Linux cuando se haya implementado y validado, especialmente para Synkopa. No lo declares disponible si el build, ABI o pruebas del formato no pasan. Evalúa AAX/AudioSuite de forma separada si SDK/licencias están disponibles; no bloquees VST3 por ello.

18.3 Construcción, pruebas y CI
- Configura CMake y ejecuta builds Release reales para ambos plugins y sus tests. Como referencia, PRISM Q ya documentaba comandos tipo `cmake -S . -B build -A x64`, `cmake --build build --config Release --target PrismQ_VST3 PrismQ_Standalone` y `ctest --test-dir build -C Release --output-on-failure`. Adapta nombres, opciones y directorios a los targets y toolchains reales; no afirmes que existen por aparecer en esta especificación.
- Ejecuta CTest u otros suites del proyecto, validación matemática de filtros, benchmarks de fase 5, pruebas de DSP e inteligencia, integración, render, estados, sidechain y estrés. Ejecuta Pluginval strictness 10 en formatos aplicables, auval para AU y validador CLAP cuando proceda. Prueba carga limpia y ejecución Standalone. Usa sanitizers en builds de prueba donde sea compatible, no como sustituto de Release.
- Amplía GitHub Actions con matriz de sistemas soportados, toolchains, dependencias reproducibles, caché segura, build de ambos productos, tests y publicación de artefactos de CI. Conserva logs y fallos. Si tienes permisos para ejecutar CI, ejecútala y verifica resultados de cada job y la existencia de artefactos reales. No marques verde una plataforma no ejecutada. Si no tienes acceso, deja workflow listo, documenta el bloqueo y los comandos de ejecución.
- Valida con Synkopa estable al momento del cierre, según sección 14, y otros hosts disponibles. Prueba instalar los artefactos finales, no solo una versión Debug local. Comprueba proyecto guardado, restauración, automatización, latencia, GUI, audio y render final.
- Ante cualquier fallo crítico: corrige, recompila y vuelve a ejecutar pruebas/regresiones. No ocultes advertencias o ignores errores que comprometan audio, estabilidad o seguridad.

18.4 Empaquetado y entrega
- Genera paquetes independientes por producto, plataforma, arquitectura, formato y versión. Ejemplo de nombres: PRISM-Q-<version>-Windows-x64-VST3.zip, PRISM-Master-<version>-macOS-arm64-AU.zip; adapta extensiones a instaladores y paquetes reales. Preserva íntegros los bundles .vst3/.component/.app y sus recursos. Incluye modelos y dependencias redistribuibles requeridos para funcionamiento offline, licencias y atribuciones. No incluyas fuentes de audio o modelos sin derechos de distribución.
- Proporciona un directorio de entrega (por ejemplo dist/ o artefactos CI) con binarios reales, tamaños, hashes SHA-256 y manifest de plataforma/formato/versión/commit. Incluye instrucciones de instalación y reescaneo de plugins para Synkopa y DAW relevantes; indica rutas apropiadas por sistema, requisitos, cómo desinstalar y solución de errores comunes.
- Proporciona changelog, manual breve de PRISM Q y PRISM Master, modos de calidad, Analyze/Apply, A/B/C, lock/reoptimize, uso en mezcla y mastering, límites de la automatización y recomendaciones de exportación. Incluye presets de ejemplo legítimos si existen.
- Si el propietario ha autorizado publicación remota, crea una release con artefactos y notas; en caso contrario entrega archivos locales o artefactos de CI y las instrucciones para publicar. No crees enlaces de descarga inexistentes.

18.5 Informe de compilación final
Entrega docs/FINAL_BUILD_REPORT.md y un resumen en la respuesta final con una tabla por producto/plataforma/formato: versión, commit, comandos reales, resultado build, resultados de tests, validadores, host probado, nombre/ruta o enlace real del artefacto, SHA-256, estado de firma y limitaciones. Separa claramente: compilado, empaquetado, probado en host, validado técnicamente y validado perceptualmente.

Si una plataforma no puede compilarse, identifica el motivo y qué falta exactamente. No declares toda la suite terminada cuando falten compilaciones esenciales o existan regresiones críticas. Si las validaciones humanas no se han realizado, puedes entregar un candidato de lanzamiento compilado, pero no etiquetarlo como superioridad sonora demostrada ni como release profesional plenamente validada.

======================================================================
19. INFORME FINAL COMPARATIVO Y CRITERIOS DE ÉXITO
======================================================================

Después de compilar y validar, genera docs/FINAL_COMPARISON.md, además de docs/SYNKOPA_COMPARISON.md. Incluye el estado original fase 5, PRISM Q final, PRISM Master final, referencias profesionales y Synkopa estable vigente. Presenta matrices funcionales y resultados técnicos/perceptuales separados. Registra hardware, versiones, configuraciones, audio de prueba, metodología y limitaciones. No inventes métricas ni asignes notas arbitrarias. Indica dónde PRISM gana, empata, pierde o no ha sido evaluado, y qué cambios serían necesarios para cerrar diferencias.

Para Synkopa: evalúa explícitamente si conviene usar PRISM Q en pistas en lugar de Parametric EQ, y PRISM Master en el master en lugar de Master o una cadena nativa, según calidad de sonido medida, automatización, tiempo, edición, latencia, CPU y limitaciones del host. Comprueba la ventaja nativa de análisis completo del proyecto y rutas de sidechain. Si un plugin externo necesita reproducir toda la canción o insertar instancias manualmente, explícalo. No equipares número de funciones con sonido superior. La comparación debe utilizar versiones reales, no únicamente objetivos del roadmap.

Considera éxito final si existe evidencia suficiente de: preservación completa de fase 5 y avances válidos; PRISM Q profesional comparable en capacidades esenciales a Pro-Q 4; automatización individual y contextual comparable o superior a referencias según pruebas; PRISM Master integral con módulos DSP validados y automatización A/B/C; control manual completo, lock/reoptimize y modos de calidad; mejoras reales de tiempo hasta un buen resultado; procesamiento local y compatibilidad de los formatos declarados; estabilidad, precisión y calidad respaldadas por pruebas. Ambos productos se instalan de manera independiente y funcionan sin que el otro esté presente. Si no se cumplen los gates profesionales, identifica pendientes concretos sin presentar aspiraciones como logros.

======================================================================
20. INSTRUCCIÓN OPERATIVA DE INICIO Y CIERRE
======================================================================

Comienza ahora sobre el estado real del repositorio. Guarda esta especificación como MASTER_SPEC.md sin perder otros requisitos válidos del propietario. Inspecciona y ejecuta las pruebas existentes, congela fase 5, preserva avances posteriores, crea las matrices de diferencias, establece criterios de aceptación y actualiza ROADMAP.md. Luego implementa la primera tarea prioritaria real, no solo documentación o pseudocódigo. Avanza por subfases verificables mientras la sesión y permisos lo permitan. Si termina una sesión, registra el checkpoint y NEXT_TASK para continuar.

No elimines automatización por control manual. No elimines control manual por automatización. No sacrifiques calidad sonora por velocidad, ni rendimiento por complejidad innecesaria. El criterio principal es mejorar el resultado musical real con el menor esfuerzo necesario, no la cantidad de procesamiento.

AL FINAL DE TODO EL DESARROLLO: COMPILA PRISM Q Y PRISM MASTER EN RELEASE, EJECUTA PRUEBAS Y VALIDADORES, GENERA LOS PAQUETES INSTALABLES Y VERIFICA LOS BINARIOS. COMPARA AMBOS CON LA ÚLTIMA VERSIÓN ESTABLE DE SYNKOPA Y LAS REFERENCIAS PROFESIONALES. ENTREGA RUTAS O ENLACES REALES A LOS ARTEFACTOS, INFORME DE COMPILACIÓN Y COMPARATIVA, INSTRUCCIONES DE INSTALACIÓN Y LISTADO DE LIMITACIONES. SI ALGO NO PUEDE VALIDARSE, DECLÁRALO EXPLÍCITAMENTE Y NO AFIRMES QUE TODO ESTÁ TERMINADO.

PRISM AUDIO — Professional sound. Intelligent decisions. Minimal effort. Full control.

FIN DE LA ESPECIFICACIÓN MAESTRA.
