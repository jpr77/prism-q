# Especificación DSP — PRISM Q

Este documento recoge el diseño y los criterios de aceptación, definidos **antes** de implementar cada parte. Los
resultados medidos se registran en `TEST_REPORT.md`.

## Base (fases 1–5)
- **Fase mínima:** SVF de Simper (TPT) en double.
  - Cascada de hasta 8 secciones por banda.
  - Suavizado en dominios perceptuales (log f, dB, log Q) con τ = 20 ms.
  - Coeficientes recalculados cada 16 muestras e interpolados muestra a muestra.
  - Crossfade de 10 ms en los cambios de estructura (tipo, pendiente, canal).
- **Fase lineal:** FIR diseñado a partir de la curva del modelo, con latencia reportada de 4095 muestras.

## Fase 6 — EQ dinámico (v1)

### Modelo
Cada banda Bell, Low Shelf o High Shelf puede activar la **dinámica**. La ganancia de la banda pasa a ser:

`g(t) = intensidad · (g_estática + Δ(t))`

Δ(t) se calcula así:

1. **Detector.**
   - La señal de entrada de la banda, en su dominio de canal (Stereo usa el máximo de |L| y |R|; L, R, M y S usan
     su propio canal), se filtra con:
     - un pasa-banda SVF en la frecuencia y la Q de la banda, en las Bell;
     - un pasa-bajos de 2.º orden en la frecuencia de la banda, en el Low Shelf;
     - un pasa-altos de 2.º orden, en el High Shelf.
   - El filtro del detector sigue a la frecuencia y la Q **suavizadas** de la banda.
2. **Envolvente.** Rectificación de pico y balística de un polo: ataque `a` ms (1–200) y liberación `r` ms
   (10–2000). Se calcula muestra a muestra en double.
3. **Computador de ganancia.**
   - Calcula el exceso `e = L_det − umbral`, en dB, con rodilla suave de 6 dB.
   - Lo convierte en `|Δ| = min(|rango|, e · (1 − 1/ratio))`.
   - El signo de Δ es el del rango: negativo atenúa (compresión de la banda) y positivo realza (expansión
     ascendente). Por debajo del umbral, Δ = 0.
   - La expansión descendente (actuar por debajo del umbral) queda para la versión siguiente.
4. **Aplicación.**
   - Δ se evalúa en cada tick de control (16 muestras).
   - Si cambia más de 0,005 dB, la banda se rediseña y los coeficientes se interpolan durante el intervalo, igual
     que la automatización. Así no hay saltos.
   - Cada banda expone Δ, para que la interfaz muestre la ganancia real.

**Parámetros por banda (nuevos):**

| Parámetro | Rango | Por defecto |
|---|---|---|
| `dyn` | on/off | off |
| `thr` | −60…0 dBFS | −24 |
| `range` | −24…+24 dB | −6 |
| `ratio` | 1,5…20 | 4 |
| `att` | 1…200 ms | 10 |
| `rel` | 10…2000 ms | 150 |

Con `dyn` en off, el proceso es idéntico al de la Fase 5 (el mismo camino de código). Los proyectos antiguos
cargan con `dyn` en off.

**Fase lineal (v1):** el FIR usa solo la parte estática de la curva. La dinámica actúa únicamente en el modo de
fase mínima. La interfaz lo indica y queda registrado en `LIMITATIONS.md`. Llevar la dinámica a fase lineal
corresponde a la fase 6B.

### Criterios de aceptación (definidos antes de medir)
1. **Neutralidad.**
   - Con `dyn` en off, la salida es igual bit a bit a la del mismo estado sin el campo.
   - Con `dyn` en on y una señal siempre por debajo del umbral (−20 dB), la salida difiere de la estática en
     menos de −120 dBFS.
2. **Exactitud estática del computador.**
   - Seno estacionario en la frecuencia de la banda, a un nivel de detector conocido.
   - La ganancia de la banda en régimen permanente coincide con el modelo con un error < 0,1 dB.
   - Se comprueban ratio 2, 4 y 20 y rangos −6, −12 y +6, a 44,1, 48 y 96 kHz.
3. **Balística.** Ante un escalón de +20 dB, el tiempo hasta el 63 % del cambio final de Δ cae dentro de
   ±25 % del ataque nominal. Lo mismo para la liberación.
4. **Sin clics.** Ante un escalón de nivel con ataque de 1 ms, la energía de la salida por encima de 8 kHz con un
   seno de 1 kHz no supera en más de 3 dB la del mismo escalón sin dinámica.
5. **Estabilidad.**
   - Barrido de frecuencia, Q, rango, ratio, ataque y liberación en los extremos, con ruido a 0 dBFS y
     automatización aleatoria cada bloque.
   - Salida finita, pico < +40 dBFS y sin divergencia.
6. **Invariancia al tamaño de bloque.** Resultados idénticos (< 1e-12) con bloques de 1, 64, 512 y 4096.
7. **Tiempo real.**
   - 0 asignaciones durante el proceso.
   - CPU con 24 bandas dinámicas Bell estéreo a 48 kHz medida y registrada; objetivo < 3 % de un núcleo en la
     máquina de pruebas.
8. **Plugin.**
   - Estado nuevo ↔ antiguo: `state_phase3.bin` abre con `dyn` en off.
   - Ida y vuelta conserva los parámetros.
   - pluginval strictness 10.

### Automatización (v1): decisión estática/dinámica
Es una heurística verificada (no "IA"). Se aplica a cada banda de **atenuación** de una propuesta:

1. Se pasa el audio analizado por el **mismo detector** de la banda (mismo código DSP). Se obtienen los
   percentiles p50, p90 y p99 de su envolvente en dBFS, ignorando el silencio.
2. **Problema intermitente:** p90 − p50 ≥ 6 dB, y el hallazgo es de un tipo que puede ser intermitente
   (sibilancia, dureza, resonancia con persistencia < 0,6 o acumulación de graves variable). En ese caso, la banda
   se vuelve dinámica:
   - estática 0;
   - rango = ganancia propuesta;
   - umbral = p50 + 0,25·(p90 − p50);
   - ratio 4;
   - ataque y liberación según el tipo: sibilancia 2/80 ms, dureza 5/120 ms, resonancia 10/150 ms,
     graves 20/250 ms.
3. **Problema constante** (p90 − p50 < 6 dB, o persistencia ≥ 0,6): la banda sigue siendo estática.
4. Se verifica procesando el mismo audio con el motor real. La atenuación media en los fragmentos por encima del
   p90 debe ser ≥ 50 % del rango, y en los fragmentos por debajo del p50 < 1 dB. Si no se cumple, se vuelve a la
   versión estática.
5. La explicación de la propuesta dice qué se volvió dinámico y por qué, con las medidas.

Los bloqueos del usuario se respetan: una banda bloqueada no cambia de modo.
