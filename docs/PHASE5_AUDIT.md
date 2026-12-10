# Fase 5 — Auditoría, mejoras y resultados medidos

Este documento recoge la revisión del sistema de las fases 2 y 3, lo que se cambió, lo que se evaluó y se
descartó, y los resultados del banco de pruebas (`docs/BENCH_PHASE5.md`). Ninguna conclusión de este
documento procede de escuchar audio: el entorno de desarrollo no tiene esa capacidad. Las preguntas de
calidad auditiva quedan para la prueba a ciegas con personas (ver más abajo).

## 1. Auditoría del sistema anterior

| Componente | Limitación encontrada | Tipo |
|---|---|---|
| Ruido de fondo (análisis) | Se medía como el percentil 10 de todos los frames no silenciosos. Con pausas en silencio digital (pistas editadas o con puerta), ese percentil caía dentro de la propia señal: aparecía "ruido a −18 dBFS, relación S/R 1 dB" falso. | Error |
| Indicadores tonales | Solo había zonas de graves, medios graves, presencia, sibilancia y aire. No se detectaban el sonido nasal (0,8–2 kHz) ni el exceso de brillo sostenido (5–10 kHz). | Carencia |
| Indicadores tonales | Comparan cada zona con sus vecinas. Un realce ancho (p. ej. +6 dB en 2–5 kHz con Q 1) también sube las vecinas y solo aparece como +1,6 dB: no se detecta. Hace falta una referencia de cómo suena normalmente cada instrumento, que no tenemos con datos fiables. | Limitación (sin resolver) |
| Detector de resonancias | Una resonancia fija que coincide con un armónico de la nota en ≥ 50 % de las notas se descarta como "armónico" (p. ej. +10 dB, Q 12 en 1,3 kHz bajo una melodía en La–Re). | Limitación (evaluada, ver §3) |
| Intenciones por familia | Eran movimientos fijos (p. ej. voz "Cálida" = +1,5 dB en 220 Hz), solo escalados por la presencia de señal: se aplicaban igual aunque la grabación ya tuviera ese carácter. | Musical |
| Confianza | Con confianza baja se usaban igualmente las intenciones de la familia detectada. | Musical |
| Explicaciones | Las tarjetas solo listaban bandas ("−2,6 dB en 450 Hz"), sin decir por qué. | Usabilidad |
| Diferenciación | En material equilibrado A y B salían idénticas (distancia 0,00 dB en ruido rosa como mezcla). | Musical |
| Ponderación del error | La malla es logarítmica y el peso depende del nivel relativo, sin modelo auditivo (ERB, enmascaramiento). | Psicoacústica |
| Nombres | Batería, guitarra y mezcla no usaban los nombres pedidos (Orgánica/Impacto/Definición, Natural/Cuerpo/Claridad, Transparente/Cálida/Moderna). | Especificación |

## 2. Cambios adoptados

1. **Ruido de fondo** medido solo en pausas reales (≥ 0,5 s por debajo de la compuerta y no en silencio
   digital), con la mediana. Prueba: pausas en silencio digital → sin ruido (−144 dBFS) y sin indicador;
   ruido rosa en las pausas → −80 dBFS medido.
2. **Indicadores nuevos**: *Sonido nasal* (0,8–2 kHz; solo voces, guitarra acústica y piano: en trompeta,
   cuerdas, guitarra eléctrica o sintetizadores ese realce es timbre propio; en la primera versión saltaba
   en 4 de 13 grabaciones reales, todas de vientos o cuerdas) y *Exceso de brillo* (5–10 kHz sostenido).
   Se corrigen con una campana en 1,15 kHz y un shelf en 6 kHz.
3. **Intenciones que se adaptan a la grabación**: cada movimiento se atenúa (nunca se exagera) según cuánto
   sobresale ya su zona respecto a la forma amplia del propio espectro. Si la zona ya tiene lo que la
   intención añadiría, la explicación lo dice ("No realza en 220 Hz: esa zona ya sobresale" o
   "(reducida: esa zona ya sobresale)"). La separación de papeles no vuelve a amplificar una intención que
   el audio atenuó. Una primera versión que también amplificaba (hasta ×1,5) aumentaba la intervención en
   señales sin problemas sin mejorar la corrección, y se descartó.
4. **Estrategia conservadora con confianza baja**: confianza < 0,3 → intenciones genéricas
   (Natural/Equilibrado/Carácter); por debajo de 0,6 las intenciones se atenúan proporcionalmente
   (mínimo 35 %). Las correcciones de problemas medidos (resonancias, barro…) no dependen del instrumento
   y se mantienen. La interfaz avisa.
5. **Explicaciones derivadas**: cada propuesta lista los hallazgos que de verdad corrige (comprobado sobre
   su curva final, con el valor medido), la intención aplicada con su magnitud real, lo que no hace porque la
   grabación ya lo tiene y lo que conserva ("Conserva el cuerpo natural (80–300 Hz sin cambios)").
6. **Intensidad por encima del 100 %** con crecimiento atenuado de las ganancias grandes (D33).
7. **Nombres** según lo pedido para cada familia.

## 3. Evaluado y no adoptado (sin beneficio demostrable)

- **Ponderación perceptiva del error** (escala ERB-rate de Glasberg y Moore, patrón de excitación con
  dispersión de 25/10 dB por ERB, sonoridad específica E^0,23 y atenuación de lo enmascarado). Resultado
  frente a la ponderación por nivel: corrección útil 0,71 frente a 0,68 dB, colateral 1,04 frente a 1,03 dB,
  pero peor diferenciación en grabaciones reales (distancia mínima en el peor caso 0,63 frente a 0,72 dB).
  Sin mejora clara, queda implementada pero **desactivada** (`perceptualWeighting = false`); el banco la sigue
  midiendo para futuras evaluaciones, idealmente con escucha.
- **Detección de resonancias que coinciden con armónicos**: (a) tolerancia de coincidencia más estrecha,
  (b) confirmar un pico que sobresale también en frames sin armónicos cercanos. Ambas detectaban la
  resonancia de 1,3 kHz bajo la melodía, pero añadían de 2 a 4 falsos positivos en una melodía de diente de
  sierra (cúmulos de armónicos en 2,0–2,2 kHz). Se mantiene el criterio de la Fase 2; el indicador (b) queda
  calculado como diagnóstico (`freeFramePresence`).

## 4. Resultados del banco (resumen; detalle en BENCH_PHASE5.md)

Comparación del generador con las mismas entradas de análisis:

| Medida | Fase 3 | Fase 5 |
|---|---|---|
| Corrección en la dirección correcta, 6 problemas inyectados × 3 propuestas (dB, mayor es mejor) | 0,64 | **0,68** |
| Corrección colateral fuera de la zona del problema (dB, menor conserva más el timbre) | **0,98** | 1,03 |
| Propuesta A en señales sin problemas (dB, ≈ 0 es lo deseable) | 0,31 | 0,31 |
| Mezcla equilibrada (ruido rosa): distancia mínima entre propuestas | 0,00 (A = B) | **0,84** |
| Grabaciones reales: distancia mínima media / peor caso (dB) | 1,58 / 0,76 | 1,54 / 0,72 |
| Pico tras igualar sonoridad, media de las grabaciones reales | +1,18 dB | +1,18 dB |
| Tiempo de generación de las tres propuestas | 56 ms | 58 ms |

Lectura honesta: las diferencias del generador son pequeñas. La mejora más clara es que corrige el sonido
nasal (antes no existía ese hallazgo), que en material equilibrado ya no entrega dos propuestas idénticas y
que explica cada propuesta con datos medidos. Corrige algo más a cambio de algo más de corrección colateral,
que viene sobre todo del sonido nasal. Las mejoras del análisis (ruido falso, nasal sin falsos positivos en
vientos y cuerdas) no se ven en esta tabla porque ambos generadores reciben el análisis nuevo.

Problemas que **siguen sin detectarse** en el banco: dureza y brillo como realces anchos, y la resonancia
que coincide con armónicos (ver §3). En esos casos las propuestas no corrigen la zona; C ("Aire y presencia")
incluso puede realzar algo sobre una dureza ancha no detectada.

## 5. Referencias consultadas

- Glasberg, B. R. y Moore, B. C. J. (1990). Escala ERB-rate: ERBS(f) = 21,4·log10(0,00437·f + 1), con ERB(f) =
  24,7·(4,37·f/1000 + 1). Resumen en J. O. Smith, *Spectral Audio Signal Processing*, CCRMA, Stanford
  ("Equivalent Rectangular Bandwidth").
- Ma, Z. *Intelligent Tools for Multitrack Frequency and Dynamics Processing* (tesis doctoral, Queen Mary
  University of London): modelos de sonoridad y enmascaramiento para la ecualización automática.
- *Automatic Equalization for Individual Instrument Tracks Using Convolutional Neural Networks*
  (arXiv:2407.16691): en su prueba de escucha normalizan todas las versiones a −23 LUFS para que el volumen no sesgue la
  preferencia; el kit de PRISM Q hace lo mismo.
- Documentación pública de sonible smart:EQ (analiza un fragmento representativo y genera una curva
  ajustable por perfil, con control de cuánto se aplica) y de Waves Curves AQ (curvas objetivo espectrales):
  solo como referencia funcional; no se ha usado código, algoritmos privados ni interfaces de esos productos.

## 6. Prueba de escucha a ciegas preparada

`prism_bench kit <modelo> <carpeta_wav> <salida>` genera 6 fragmentos de 8 s (voz femenina, voz masculina,
mezcla, batería con bajo, piano, cuerdas). Cada uno tiene 4 versiones barajadas (original, A, B y C), todas a
−23 LUFS, en FLAC de 24 bits sin dither, una hoja de respuestas y la clave aparte. El kit generado se entregó
al usuario; los resultados de esa prueba serán la primera evidencia auditiva real.
