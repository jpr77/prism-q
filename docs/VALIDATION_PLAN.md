# Plan de validación

Reglas generales:
- Los criterios de aceptación se fijan antes de medir: en `DSP_SPEC.md` para el DSP y en la especificación de
  cada fase para lo demás.
- Los resultados van a `TEST_REPORT.md` y `BENCHMARK_HISTORY.md`.
- Ninguna métrica automática sustituye a la escucha humana.

## Técnica (automática, en cada cambio)
- **Núcleo DSP:**
  - respuesta analítica frente a SciPy;
  - identidad bit a bit;
  - invariancia al bloque;
  - estabilidad bajo automatización extrema (cola que decae);
  - sin clics;
  - 0 asignaciones;
  - CPU.
- **Frecuencias y bloques:** frecuencias de 44,1 a 192 kHz y bloques de 1 a 4096, más tamaños variables.
  Mono y estéreo.
- **Plugin:**
  - estado y migración desde `state_phase3.bin`;
  - deshacer por gesto;
  - automatización concurrente;
  - latencia reportada = medida;
  - pluginval strictness 10;
  - auval (macOS);
  - verificador de Synkopa (Windows y Linux).
- **Inteligencia:**
  - banco `prism_bench` frente a la copia congelada de la Fase 3;
  - casos sintéticos con un problema conocido (corrección útil y colateral);
  - abstención en señales sanas;
  - decisión estática/dinámica verificada procesando el audio con el motor real.

## Pendiente de datos o personas
- **Clasificación.** Hace falta un conjunto etiquetado amplio, con licencia compatible, separado por
  fuente/artista. Se medirán precision/recall/F1, la matriz de confusión y la calibración. Las grabaciones
  actuales del banco (`tools-dl/wav`, fuera del repositorio) se usaron para ajustar, así que no son una
  evaluación independiente.
- **Escucha humana.**
  - Material: el kit ciego de la Fase 5 (6 ítems × 4 versiones a −23 LUFS) más un kit de la Fase 6 (estático
    frente a dinámico en material con problemas intermitentes).
  - Protocolo: ABX y preferencia ciega aleatorizada; con ingenieros y principiantes; con monitores, auriculares
    y altavoces pequeños.
  - Se registrarán participantes e incertidumbre.
  - Estado: sin evaluadores (pendiente; no se inventan resultados).
- **Comparación con referentes comerciales** (Pro-Q 4, smart:EQ 4, Ozone 12, Pro-L 2…). No hay licencias en el
  entorno. Comparación provisional con referencias matemáticas; la comparativa comercial queda pendiente.
- **Hosts reales.** Synkopa, REAPER, Live, Logic, Cubase, Bitwig, Studio One y FL Studio: sin acceso en el
  entorno. Por ahora: pluginval, auval y el verificador de Synkopa en CI.
- **Rendimiento representativo.** 1/10/50/100 instancias en hardware de referencia. Hoy solo se mide en la
  máquina de desarrollo y en los runners de CI.
