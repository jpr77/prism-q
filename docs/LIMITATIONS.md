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
- Los indicadores son descriptivos ("+5 dB respecto a las bandas vecinas"). El enmascaramiento entre pistas
  requiere la Fase 5.
- El análisis de 20 s tarda 3–5 s en un núcleo; no bloquea el audio ni la interfaz.

## Propuestas A/B/C (Fase 3)
- **Nadie ha comparado todavía las propuestas a ciegas con oídos humanos.** Las intenciones por familia de
  instrumento son reglas escritas a mano y los pesos del optimizador se fijaron con 13 grabaciones de
  ejemplo y señales sintéticas. No hay evidencia de que suenen mejor que otras herramientas.
- Las puntuaciones (claridad, naturalidad, equilibrio, transientes) son medidas sobre el espectro de largo
  plazo y la curva, no una predicción perceptiva validada. "Transientes" es un indicador espectral (cuánto
  se resta la zona de ataque frente al cuerpo en material percusivo); la protección real es la Fase 4.
- La igualación de sonoridad se estima sobre el espectro analizado. Con la misma señal la diferencia medida
  es 0,08 LU; si la pista cambia mucho respecto al fragmento analizado (otra sección), puede desviarse.
- La sibilancia se trata con una campana estática; la versión dinámica llega en la Fase 4.
- Aplicar una propuesta reemplaza las bandas existentes (se recupera con Deshacer).
- Cuando la señal casi no necesita corrección, dos propuestas pueden quedar muy parecidas (A puede no
  tener bandas); la interfaz lo indica.
- En fase lineal, cambiar de propuesta requiere rediseñar el FIR en segundo plano, así que el cambio tarda
  algo más que en fase mínima.
- El resumen guardado del análisis tiene resolución de 1/6 oct: al reabrir un proyecto, las propuestas se
  regeneran desde él y pueden diferir ligeramente de las calculadas justo después de analizar.

## Control manual (Fase 4)
- Una curva de automatización grabada en el host sobre el parámetro "Type" de una banda cambia de escala al
  añadir Band Pass (6 → 7 opciones). Los proyectos guardados se restauran bien (guardan el valor real).
- La escucha aislada de shelves y cortes usa una región fija de ~1,5 oct alrededor de la esquina.
- El editor de valores exactos acepta Hz o "k" (p. ej. 2.5k); no acepta notas musicales.
- La selección múltiple se hace con Shift + clic o Ctrl+A; no hay selección por rectángulo.
- La interacción con ratón se probó con eventos sintéticos sobre el componente real y renderizando la
  interfaz sin pantalla; no se ha probado a mano en Windows ni en un DAW.

## Inteligencia de las propuestas (Fase 5)
- **Sigue sin haber evidencia auditiva.** Las mejoras se midieron con métricas objetivas (`docs/BENCH_PHASE5.md`);
  la prueba a ciegas está preparada pero no realizada. Las diferencias medidas frente a la Fase 3 son pequeñas.
- No se detectan los realces anchos de dureza (2–5 kHz) ni de brillo (5–10 kHz): los indicadores comparan con las
  zonas vecinas y no con un perfil típico de cada instrumento, que no tenemos con datos fiables.
- Una resonancia que coincide con un armónico de la nota en la mitad o más de las notas se toma por armónico.
- La ponderación perceptiva (ERB, enmascaramiento) está implementada pero desactivada por falta de beneficio medido.
- Las grabaciones reales del banco son las mismas 13 usadas para ajustar la Fase 2; con más material etiquetado y
  con problemas conocidos (no disponible aquí) la evaluación sería más representativa.
- La sibilancia sigue tratándose con una campana estática.

## Funciones de fases posteriores (no simuladas)
- EQ dinámica, compensación de sonoridad medida en tiempo real, comunicación entre instancias, referencias y separación de fuentes.

## Plataforma
- Los binarios de Windows y macOS se compilan y prueban solo en GitHub Actions (este entorno es Linux).
- No se ha probado todavía en REAPER, FL Studio, Ableton Live ni Cubase. Hacerlo requiere Windows.
- La interfaz se verificó renderizándola sin pantalla (docs/img). La interacción con ratón no se ha
  probado en un host real.

## Distribución (auditoría 2026-12-10)
- **macOS sin notarizar**, solo con firma ad hoc. Gatekeeper bloquea el plugin descargado hasta que se quite la
  cuarentena a mano. **Windows sin firma Authenticode.** Las dos firmas requieren certificados de pago que no se
  han contratado.
- **Sin licencia definida.** Mientras no la haya, nadie puede redistribuir legalmente PRISM Q, y no puede entrar
  en el catálogo de Synkopa.
- **El catálogo de Synkopa exige una Release pública.** El repositorio es privado y no tiene Releases.
- **Pesos de musicnn:** el modelo se entrenó con datos CC BY-NC-SA. Para venta conviene una revisión legal
  (ver docs/LICENSING.md).
- **Comprobaciones offline:** solo se verifican sin red en Linux. En Windows y macOS la ausencia de red se
  sustenta en el análisis estático (no hay APIs de red enlazadas) y en las tablas de importación auditadas.
- **Imágenes Docker de gitleaks y TruffleHog:** se fijan por etiqueta de versión, no por digest. No se pudo
  consultar el registro desde el entorno de desarrollo.
- **pluginval con `--skip-gui-tests`** en CI: los runners no tienen pantalla real. El editor sí se abre y se
  captura con el verificador de Synkopa (Xvfb) y en las pruebas de renderizado propias.
- **Synkopa en Linux: el editor se cerró de forma intermitente.**
  - El verificador (`synkopa-plugin-check`, commit 5353f418) dio "works" en Windows.
  - En Linux, todas las comprobaciones de audio, frecuencias y estado pasaron, pero en 2 de 18 ejecuciones el
    proceso terminó al abrir el editor. El error fue de X11: `BadAtom` en `X_ChangeProperty` con átomo 0. Lo
    lanza el manejador por defecto de Xlib, y JUCE no instala uno propio dentro de un plugin.
  - No se reprodujo con gdb ni con xtrace, ni en 12 repeticiones seguidas, ni en la ejecución final de distribución. Apunta a una carrera dependiente del
    momento: hay un camino en `XWindowSystem::removeWindowDecorations` de JUCE que usa `atoms.windowType` sin
    comprobar que exista, aunque no se ha confirmado que sea la causa.
  - Hasta resolverlo, **no se puede afirmar que PRISM Q sea compatible con Synkopa en Linux**.
- **Importaciones de red heredadas de JUCE.** El binario de Windows importa WinINet y Winsock, y el de macOS
  enlaza WebKit, porque `juce_core` y `juce_gui_extra` lo hacen de forma incondicional. PRISM Q no llama a
  esas funciones. Quitarlas exigiría modificar JUCE.

## EQ dinámico (Fase 6, v1)
- **Fase lineal:** la dinámica solo actúa en fase mínima. En fase lineal se aplica únicamente la parte estática
  (D61). La interfaz lo indica en la ayuda del botón DINÁMICA.
- **Sin sidechain externo ni filtro de detector editable.**
  - El detector es siempre la propia región de la banda: pasa-banda en las Bell, pasa-bajos o pasa-altos en los
    shelves.
  - El bus de sidechain del plugin queda para la versión siguiente.
- **Sin expansión descendente** (actuar por debajo del umbral). El rango positivo realiza una expansión
  ascendente por encima del umbral.
- **Curva del gráfico:**
  - muestra la respuesta estática;
  - la franja vertical del nodo indica el rango posible;
  - una marca indica la ganancia que se aplica en ese momento.
  - La curva completa no se anima.
- **Decisión automática estática/dinámica:**
  - Es una heurística (D59), basada en un perfil de 1/3 de octava. Para bandas mucho más estrechas, el umbral
    se ajusta solo en el ruido (sibilancia, dureza).
  - Los proyectos analizados antes de la Fase 6 no tienen perfil, así que sus propuestas siguen siendo
    estáticas hasta volver a analizar.
  - El umbral, el ataque y la liberación los decide por ahora la heurística. No hay un "auto threshold" que se
    adapte continuamente (fase 8B).
- **Sin validación perceptual.** No se ha hecho escucha humana de la dinámica (G4/G5 pendientes).
