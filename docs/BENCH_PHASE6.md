# Banco de pruebas de las propuestas (Fase 6)

Generado con `prism_bench resources/models/mtt_vgg.pqnn <carpeta_wav> docs/BENCH_PHASE6.md` el 11-12-2026 (Linux), rama `fase6-dynamic-eq`. Las filas de las secciones 1–5 coinciden exactamente con BENCH_PHASE5.md salvo los tiempos (ms): la Fase 6 no cambia las propuestas estáticas. La sección 6 es nueva. Son medidas objetivas; ninguna fila es una evaluación auditiva.

Voz sintética (diente de sierra con melodía y vibrato, tres formantes, pausas), analizada como "Voz femenina" (confianza 1). Se inyecta un problema con un filtro conocido y se mide la corrección de cada propuesta en la zona (dB; negativo = recorta) y la corrección colateral fuera de ella (RMS ponderado por energía, dB).

| Caso | Zona | Algoritmo | A zona / colateral | B zona / colateral | C zona / colateral |
|---|---|---|---|---|---|
| Resonancia +10 dB, Q 12, 1,3 kHz | 1200–1400 Hz | Fase 3 | -0.2 / 0.45 | -0.1 / 0.39 | -0.1 / 1.66 |
| Resonancia +10 dB, Q 12, 1,3 kHz | 1200–1400 Hz | Fase 5 | -0.2 / 0.45 | -0.5 / 0.65 | -0.1 / 1.64 |
| Resonancia +10 dB, Q 12, 1,3 kHz | 1200–1400 Hz | F5 + ponderación perceptiva (ERB) | -0.2 / 0.47 | -0.5 / 0.69 | -0.1 / 1.62 |
| Resonancia +10 dB, Q 12, 1,3 kHz | 1200–1400 Hz | F5 sin intenciones adaptativas | -0.2 / 0.45 | -0.1 / 0.39 | -0.1 / 1.66 |
| Medios graves +6 dB, 400 Hz | 250–650 Hz | Fase 3 | -2.1 / 0.32 | -3.2 / 0.57 | -4.3 / 1.44 |
| Medios graves +6 dB, 400 Hz | 250–650 Hz | Fase 5 | -2.1 / 0.32 | -3.7 / 0.52 | -4.3 / 1.41 |
| Medios graves +6 dB, 400 Hz | 250–650 Hz | F5 + ponderación perceptiva (ERB) | -2.2 / 0.33 | -3.8 / 0.52 | -4.3 / 1.41 |
| Medios graves +6 dB, 400 Hz | 250–650 Hz | F5 sin intenciones adaptativas | -2.1 / 0.32 | -3.2 / 0.57 | -4.3 / 1.44 |
| Dureza +6 dB, 3,2 kHz | 2000–5000 Hz | Fase 3 | -0.0 / 0.50 | -0.0 / 0.45 | +1.6 / 1.59 |
| Dureza +6 dB, 3,2 kHz | 2000–5000 Hz | Fase 5 | -0.0 / 0.50 | -0.1 / 0.74 | +1.2 / 1.57 |
| Dureza +6 dB, 3,2 kHz | 2000–5000 Hz | F5 + ponderación perceptiva (ERB) | -0.0 / 0.52 | -0.1 / 0.78 | +1.3 / 1.60 |
| Dureza +6 dB, 3,2 kHz | 2000–5000 Hz | F5 sin intenciones adaptativas | -0.0 / 0.50 | -0.0 / 0.45 | +1.6 / 1.59 |
| Nasal +6 dB, 1,1 kHz | 800–1500 Hz | Fase 3 | +0.1 / 0.43 | +0.3 / 0.85 | +0.5 / 1.97 |
| Nasal +6 dB, 1,1 kHz | 800–1500 Hz | Fase 5 | +0.1 / 0.43 | +0.2 / 0.84 | +0.5 / 1.94 |
| Nasal +6 dB, 1,1 kHz | 800–1500 Hz | F5 + ponderación perceptiva (ERB) | +0.1 / 0.43 | +0.3 / 0.84 | +0.5 / 1.94 |
| Nasal +6 dB, 1,1 kHz | 800–1500 Hz | F5 sin intenciones adaptativas | +0.1 / 0.43 | +0.3 / 0.85 | +0.5 / 1.97 |
| Brillo +6 dB sobre 6 kHz | 6000–10000 Hz | Fase 3 | -0.0 / 0.68 | -0.4 / 0.82 | +1.2 / 1.80 |
| Brillo +6 dB sobre 6 kHz | 6000–10000 Hz | Fase 5 | -0.0 / 0.68 | -0.0 / 1.08 | +1.2 / 1.78 |
| Brillo +6 dB sobre 6 kHz | 6000–10000 Hz | F5 + ponderación perceptiva (ERB) | -0.0 / 0.71 | -0.0 / 1.11 | +0.9 / 1.76 |
| Brillo +6 dB sobre 6 kHz | 6000–10000 Hz | F5 sin intenciones adaptativas | -0.0 / 0.68 | -0.4 / 0.82 | +1.2 / 1.80 |
| Apagada −10 dB sobre 3 kHz | 2500–6000 Hz | Fase 3 | +0.8 / 0.81 | +1.2 / 0.97 | +2.7 / 1.88 |
| Apagada −10 dB sobre 3 kHz | 2500–6000 Hz | Fase 5 | +0.8 / 0.81 | +1.2 / 1.30 | +2.7 / 1.86 |
| Apagada −10 dB sobre 3 kHz | 2500–6000 Hz | F5 + ponderación perceptiva (ERB) | +0.8 / 0.85 | +1.2 / 1.34 | +2.7 / 1.89 |
| Apagada −10 dB sobre 3 kHz | 2500–6000 Hz | F5 sin intenciones adaptativas | +0.8 / 0.81 | +1.2 / 0.97 | +2.7 / 1.88 |

Hallazgos detectados por el análisis en cada caso:

- Resonancia +10 dB, Q 12, 1,3 kHz: Exceso de medios graves (sonido "de caja"): 250–800 Hz +3.9 dB respecto a las bandas vecinas [0.26] (zonas: medios graves +3.9, medios +3.4, presencia -2.8, 5–10 kHz -5.5 dB)
- Medios graves +6 dB, 400 Hz: Exceso de medios graves (sonido "de caja"): 250–800 Hz +8.1 dB respecto a las bandas vecinas [1.00] (zonas: medios graves +8.1, medios +1.6, presencia -3.4, 5–10 kHz -5.5 dB)
- Dureza +6 dB, 3,2 kHz: Exceso de medios graves (sonido "de caja"): 250–800 Hz +3.9 dB respecto a las bandas vecinas [0.25] (zonas: medios graves +3.9, medios -1.3, presencia +1.6, 5–10 kHz -9.8 dB)
- Nasal +6 dB, 1,1 kHz: Falta de claridad/presencia: 2–5 kHz -7.0 dB respecto a las bandas vecinas [0.49]; Sonido nasal: 0,8–2 kHz +5.2 dB respecto a las bandas vecinas [0.37] (zonas: medios graves +1.4, medios +5.2, presencia -7.0, 5–10 kHz -5.8 dB)
- Brillo +6 dB sobre 6 kHz: Exceso de medios graves (sonido "de caja"): 250–800 Hz +5.2 dB respecto a las bandas vecinas [0.49] (zonas: medios graves +5.2, medios +1.4, presencia -1.8, 5–10 kHz -2.0 dB)
- Apagada −10 dB sobre 3 kHz: Falta de claridad/presencia: 2–5 kHz -7.6 dB respecto a las bandas vecinas [0.59]; Exceso de medios graves (sonido "de caja"): 250–800 Hz +5.6 dB respecto a las bandas vecinas [0.56]; Sonido nasal: 0,8–2 kHz +4.2 dB respecto a las bandas vecinas [0.21] (zonas: medios graves +5.6, medios +4.2, presencia -7.6, 5–10 kHz -9.0 dB)

Resumen (media de los 6 casos × 3 propuestas): corrección en la dirección correcta (mayor es mejor) y corrección colateral (menor conserva mejor el resto del timbre).

| Algoritmo | Corrección útil (dB) | Colateral (dB) |
|---|---|---|
| F5 + ponderación perceptiva (ERB) | 0.71 | 1.04 |
| F5 sin intenciones adaptativas | 0.64 | 0.98 |
| Fase 3 | 0.64 | 0.98 |
| Fase 5 | 0.68 | 1.03 |

## 2. Señales sin problemas: corrección innecesaria

Corrección RMS ponderada por energía de cada propuesta (dB). En A (natural) lo deseable es ≈ 0; B y C aplican su intención.

| Señal | Algoritmo | A | B | C | Distancia mínima entre propuestas |
|---|---|---|---|---|---|
| Voz sintética sin problemas (voz) | Fase 3 | 0.61 | 0.78 | 1.72 | 1.39 |
| Voz sintética sin problemas (voz) | Fase 5 | 0.61 | 0.98 | 1.70 | 1.38 |
| Voz sintética sin problemas (voz) | F5 + ponderación perceptiva (ERB) | 0.64 | 1.01 | 1.68 | 1.38 |
| Voz sintética sin problemas (voz) | F5 sin intenciones adaptativas | 0.61 | 0.78 | 1.72 | 1.39 |
| Ruido rosa (mezcla) | Fase 3 | 0.00 | 0.00 | 0.63 | 0.00 |
| Ruido rosa (mezcla) | Fase 5 | 0.00 | 0.84 | 0.92 | 0.84 |
| Ruido rosa (mezcla) | F5 + ponderación perceptiva (ERB) | 0.00 | 0.84 | 0.91 | 0.84 |
| Ruido rosa (mezcla) | F5 sin intenciones adaptativas | 0.00 | 0.84 | 0.92 | 0.84 |

## 3. Silencio y señales de bajo nivel

- Silencio (10 s): análisis rechazado — "No hay suficiente señal: se necesitan al menos 2 segundos de audio reproduciéndose."
- Ruido rosa 30 dB más bajo (≈ −55 dBFS RMS) respecto al mismo ruido: análisis válido; diferencia máxima entre sus propuestas 0.00 dB (las propuestas no dependen del nivel absoluto)

## 4. Grabaciones reales (ejemplos de librosa)

Instrumento detectado y su confianza; por algoritmo: bandas usadas (A/B/C), distancia mínima entre propuestas (dB), pico tras igualar sonoridad (máximo de A/B/C, dB) y tiempo de generación (ms). Estas grabaciones se usaron para ajustar la Fase 2, así que no son una evaluación independiente.

| Grabación | Instrumento | Algoritmo | Bandas | Distancia | Pico | ms |
|---|---|---|---|---|---|---|
| 147793__setuniman__sweet-wal | Vientos 0.69 | Fase 3 | 3/3/3 | 2.26 | +2.4 | 28 |
| 147793__setuniman__sweet-wal | Vientos 0.69 | Fase 5 | 3/3/3 | 2.26 | +2.4 | 31 |
| 147793__setuniman__sweet-wal | Vientos 0.69 | F5 + ponderación perceptiva (ERB) | 3/3/3 | 2.26 | +2.5 | 30 |
| 147793__setuniman__sweet-wal | Vientos 0.69 | F5 sin intenciones adaptativas | 3/3/3 | 2.26 | +2.4 | 30 |
| 198-209-0000 | Voz femenina 0.91 | Fase 3 | 1/2/3 | 1.21 | +1.1 | 45 |
| 198-209-0000 | Voz femenina 0.91 | Fase 5 | 1/2/3 | 1.18 | +1.1 | 47 |
| 198-209-0000 | Voz femenina 0.91 | F5 + ponderación perceptiva (ERB) | 1/3/3 | 0.90 | +1.2 | 84 |
| 198-209-0000 | Voz femenina 0.91 | F5 sin intenciones adaptativas | 1/2/3 | 1.21 | +1.1 | 46 |
| 3436-172162-0000 | Voz masculina 0.87 | Fase 3 | 1/2/2 | 0.85 | +1.6 | 39 |
| 3436-172162-0000 | Voz masculina 0.87 | Fase 5 | 1/2/2 | 0.85 | +1.5 | 41 |
| 3436-172162-0000 | Voz masculina 0.87 | F5 + ponderación perceptiva (ERB) | 1/2/2 | 0.86 | +1.5 | 44 |
| 3436-172162-0000 | Voz masculina 0.87 | F5 sin intenciones adaptativas | 1/2/2 | 0.85 | +1.6 | 41 |
| 442789__lena-orsa__happy-mus | Piano 1.00 | Fase 3 | 0/1/3 | 0.86 | +0.8 | 27 |
| 442789__lena-orsa__happy-mus | Piano 1.00 | Fase 5 | 0/1/3 | 0.86 | +0.8 | 29 |
| 442789__lena-orsa__happy-mus | Piano 1.00 | F5 + ponderación perceptiva (ERB) | 0/1/2 | 0.86 | +0.7 | 16 |
| 442789__lena-orsa__happy-mus | Piano 1.00 | F5 sin intenciones adaptativas | 0/1/3 | 0.86 | +0.8 | 29 |
| 456440__inspectorj__bird-whi | Hi-hat 0.37 | Fase 3 | 2/4/5 | 4.10 | +0.7 | 32 |
| 456440__inspectorj__bird-whi | Hi-hat 0.37 | Fase 5 | 2/4/5 | 4.00 | +0.6 | 31 |
| 456440__inspectorj__bird-whi | Hi-hat 0.37 | F5 + ponderación perceptiva (ERB) | 2/4/5 | 4.00 | +0.6 | 33 |
| 456440__inspectorj__bird-whi | Hi-hat 0.37 | F5 sin intenciones adaptativas | 2/4/5 | 4.00 | +0.6 | 48 |
| 5703-47212-0000 | Voz masculina 0.99 | Fase 3 | 1/1/2 | 0.90 | +0.4 | 18 |
| 5703-47212-0000 | Voz masculina 0.99 | Fase 5 | 1/1/2 | 0.90 | +0.4 | 19 |
| 5703-47212-0000 | Voz masculina 0.99 | F5 + ponderación perceptiva (ERB) | 1/1/2 | 0.89 | +0.4 | 19 |
| 5703-47212-0000 | Voz masculina 0.99 | F5 sin intenciones adaptativas | 1/1/2 | 0.90 | +0.4 | 20 |
| Hungarian_Dance_number_5_-_A | Cuerdas 0.99 | Fase 3 | 1/4/5 | 0.90 | +0.6 | 108 |
| Hungarian_Dance_number_5_-_A | Cuerdas 0.99 | Fase 5 | 1/4/5 | 0.85 | +0.6 | 132 |
| Hungarian_Dance_number_5_-_A | Cuerdas 0.99 | F5 + ponderación perceptiva (ERB) | 1/4/4 | 0.88 | +0.6 | 105 |
| Hungarian_Dance_number_5_-_A | Cuerdas 0.99 | F5 sin intenciones adaptativas | 1/4/5 | 0.90 | +0.6 | 110 |
| Karissa_Hobbs_-_Lets_Go_Fish | Mezcla completa 0.88 | Fase 3 | 0/4/4 | 0.76 | +0.0 | 86 |
| Karissa_Hobbs_-_Lets_Go_Fish | Mezcla completa 0.88 | Fase 5 | 0/3/4 | 0.90 | +0.0 | 74 |
| Karissa_Hobbs_-_Lets_Go_Fish | Mezcla completa 0.88 | F5 + ponderación perceptiva (ERB) | 0/3/4 | 0.90 | +0.0 | 77 |
| Karissa_Hobbs_-_Lets_Go_Fish | Mezcla completa 0.88 | F5 sin intenciones adaptativas | 0/4/4 | 0.88 | +0.0 | 65 |
| Kevin_MacLeod_-_P_I_Tchaikov | Cuerdas 0.64 | Fase 3 | 1/4/3 | 1.00 | -0.2 | 118 |
| Kevin_MacLeod_-_P_I_Tchaikov | Cuerdas 0.64 | Fase 5 | 1/4/3 | 0.98 | -0.2 | 123 |
| Kevin_MacLeod_-_P_I_Tchaikov | Cuerdas 0.64 | F5 + ponderación perceptiva (ERB) | 1/4/3 | 0.97 | -0.2 | 125 |
| Kevin_MacLeod_-_P_I_Tchaikov | Cuerdas 0.64 | F5 sin intenciones adaptativas | 1/4/3 | 1.00 | -0.2 | 126 |
| Kevin_MacLeod_-_Vibe_Ace | Mezcla completa 0.31 | Fase 3 | 0/5/2 | 1.11 | +0.7 | 83 |
| Kevin_MacLeod_-_Vibe_Ace | Mezcla completa 0.31 | Fase 5 | 1/3/2 | 0.72 | +0.5 | 119 |
| Kevin_MacLeod_-_Vibe_Ace | Mezcla completa 0.31 | F5 + ponderación perceptiva (ERB) | 1/3/3 | 0.63 | +0.5 | 154 |
| Kevin_MacLeod_-_Vibe_Ace | Mezcla completa 0.31 | F5 sin intenciones adaptativas | 1/3/2 | 0.72 | +0.5 | 112 |
| admiralbob77_-_Choice_-_Drum | Batería completa 0.55 | Fase 3 | 1/4/3 | 1.18 | +3.6 | 49 |
| admiralbob77_-_Choice_-_Drum | Batería completa 0.55 | Fase 5 | 1/4/7 | 0.95 | +4.3 | 120 |
| admiralbob77_-_Choice_-_Drum | Batería completa 0.55 | F5 + ponderación perceptiva (ERB) | 1/3/5 | 0.96 | +4.2 | 98 |
| admiralbob77_-_Choice_-_Drum | Batería completa 0.55 | F5 sin intenciones adaptativas | 1/4/6 | 1.09 | +4.4 | 112 |
| drese-midi | Vientos 0.45 | Fase 3 | 3/4/4 | 3.01 | +0.7 | 25 |
| drese-midi | Vientos 0.45 | Fase 5 | 3/4/4 | 2.98 | +0.8 | 26 |
| drese-midi | Vientos 0.45 | F5 + ponderación perceptiva (ERB) | 3/4/4 | 2.97 | +0.8 | 26 |
| drese-midi | Vientos 0.45 | F5 sin intenciones adaptativas | 3/4/4 | 2.98 | +0.8 | 26 |
| drese-tempo | Cuerdas 0.68 | Fase 3 | 4/5/6 | 2.95 | -0.2 | 69 |
| drese-tempo | Cuerdas 0.68 | Fase 5 | 4/5/2 | 2.95 | -0.2 | 43 |
| drese-tempo | Cuerdas 0.68 | F5 + ponderación perceptiva (ERB) | 3/5/2 | 2.96 | -0.2 | 41 |
| drese-tempo | Cuerdas 0.68 | F5 sin intenciones adaptativas | 4/5/6 | 2.95 | -0.2 | 71 |
| glacier-bay-humpback | Pad 0.77 | Fase 3 | 1/2/2 | 0.94 | +6.3 | 24 |
| glacier-bay-humpback | Pad 0.77 | Fase 5 | 1/2/4 | 1.05 | +6.3 | 54 |
| glacier-bay-humpback | Pad 0.77 | F5 + ponderación perceptiva (ERB) | 1/3/3 | 0.86 | +7.4 | 35 |
| glacier-bay-humpback | Pad 0.77 | F5 sin intenciones adaptativas | 1/2/2 | 0.94 | +6.3 | 24 |
| pibble | Toms 0.40 | Fase 3 | 1/2/4 | 0.93 | -0.3 | 101 |
| pibble | Toms 0.40 | Fase 5 | 1/1/3 | 0.88 | -0.3 | 67 |
| pibble | Toms 0.40 | F5 + ponderación perceptiva (ERB) | 1/1/3 | 0.83 | -0.4 | 66 |
| pibble | Toms 0.40 | F5 sin intenciones adaptativas | 1/1/3 | 0.88 | -0.3 | 67 |
| snare-accelerate | Caja 0.65 | Fase 3 | 2/5/5 | 1.22 | +0.8 | 42 |
| snare-accelerate | Caja 0.65 | Fase 5 | 2/4/5 | 1.36 | +0.7 | 39 |
| snare-accelerate | Caja 0.65 | F5 + ponderación perceptiva (ERB) | 2/4/4 | 1.39 | +0.7 | 33 |
| snare-accelerate | Caja 0.65 | F5 sin intenciones adaptativas | 2/4/5 | 1.37 | +0.7 | 36 |
| sorohanro_-_solo-trumpet-06 | Vientos 0.26 | Fase 3 | 1/3/3 | 2.61 | +1.1 | 17 |
| sorohanro_-_solo-trumpet-06 | Vientos 0.26 | Fase 5 | 1/3/3 | 2.56 | +0.9 | 18 |
| sorohanro_-_solo-trumpet-06 | Vientos 0.26 | F5 + ponderación perceptiva (ERB) | 3/3/3 | 2.56 | +0.9 | 25 |
| sorohanro_-_solo-trumpet-06 | Vientos 0.26 | F5 sin intenciones adaptativas | 1/3/3 | 2.56 | +0.9 | 18 |

### Resumen

| Algoritmo | Corrección útil (sint.) | Colateral (sint.) | A en señales limpias | Distancia mín. media (real) | Distancia mín. peor (real) | Pico medio (real) | ms medio |
|---|---|---|---|---|---|---|---|
| F5 + ponderación perceptiva (ERB) | 0.71 | 1.04 | 0.32 | 1.51 | 0.63 | +1.24 | 59 |
| F5 sin intenciones adaptativas | 0.64 | 0.98 | 0.31 | 1.55 | 0.72 | +1.20 | 58 |
| Fase 3 | 0.64 | 0.98 | 0.31 | 1.58 | 0.76 | +1.18 | 54 |
| Fase 5 | 0.68 | 1.03 | 0.31 | 1.54 | 0.72 | +1.18 | 60 |

## 5. Explicaciones generadas (Fase 5, grabaciones reales)

- **147793__setuniman__sweet-wal · A Natural**: Reduce la acumulación de medios graves (barro): estaba 10,9 dB por encima de sus vecinas; Mejora la definición en 2–5 kHz (estaba 14,6 dB por debajo de sus vecinas)
- **147793__setuniman__sweet-wal · B Equilibrado**: Reduce la acumulación de medios graves (barro): estaba 10,9 dB por encima de sus vecinas; Mejora la definición en 2–5 kHz (estaba 14,6 dB por debajo de sus vecinas)
- **147793__setuniman__sweet-wal · C Carácter**: Reduce la acumulación de medios graves (barro): estaba 10,9 dB por encima de sus vecinas; Mejora la definición en 2–5 kHz (estaba 14,6 dB por debajo de sus vecinas); Intención «Carácter»: −1,0 dB alrededor de 300 Hz; Intención «Carácter»: +1,5 dB alrededor de 3,0 kHz
- **198-209-0000 · A Natural**: Suaviza una resonancia persistente en 65 Hz (sobresalía 10,2 dB): −0,8 dB
- **198-209-0000 · B Cálida**: Reduce la acumulación de medios graves (barro): estaba 7,3 dB por encima de sus vecinas; Suaviza una resonancia persistente en 65 Hz (sobresalía 10,2 dB): −4,5 dB
- **198-209-0000 · C Aire y presencia**: Reduce la acumulación de medios graves (barro): estaba 7,3 dB por encima de sus vecinas; Mejora la definición en 2–5 kHz (estaba 7,8 dB por debajo de sus vecinas); Suaviza una resonancia persistente en 65 Hz (sobresalía 10,2 dB): −4,5 dB; Intención «Aire y presencia»: +1,8 dB alrededor de 3,2 kHz; Intención «Aire y presencia»: −1,0 dB alrededor de 300 Hz
- **3436-172162-0000 · A Natural**: Reduce la acumulación de medios graves (barro): estaba 6,6 dB por encima de sus vecinas
- **3436-172162-0000 · B Cálida**: Reduce la acumulación de medios graves (barro): estaba 6,6 dB por encima de sus vecinas; Intención «Cálida»: +3,4 dB alrededor de 220 Hz
- **3436-172162-0000 · C Aire y presencia**: Reduce la acumulación de medios graves (barro): estaba 6,6 dB por encima de sus vecinas; Mejora la definición en 2–5 kHz (estaba 5,3 dB por debajo de sus vecinas); Intención «Aire y presencia»: +2,0 dB alrededor de 3,2 kHz; Intención «Aire y presencia»: −0,8 dB alrededor de 300 Hz
- **442789__lena-orsa__happy-mus · A Suave**: No interviene: con esta intención no hay nada que justifique una corrección
- **442789__lena-orsa__happy-mus · B Equilibrado**: Mejora la definición en 2–5 kHz (estaba 12,7 dB por debajo de sus vecinas); Conserva el cuerpo natural (80–300 Hz sin cambios)
- **442789__lena-orsa__happy-mus · C Brillante**: Mejora la definición en 2–5 kHz (estaba 12,7 dB por debajo de sus vecinas); Reduce la acumulación de medios graves (barro): estaba 4,3 dB por encima de sus vecinas; Intención «Brillante»: −1,5 dB alrededor de 300 Hz; Intención «Brillante»: +2,2 dB alrededor de 3,0 kHz
- **456440__inspectorj__bird-whi · A Orgánica**: Suaviza la dureza en 2–5 kHz sin quitar definición del resto; Suaviza una resonancia persistente en 7,3 kHz (sobresalía 7,5 dB): −0,7 dB
- **456440__inspectorj__bird-whi · B Impacto**: Suaviza la dureza en 2–5 kHz sin quitar definición del resto; Suaviza una resonancia persistente en 7,3 kHz (sobresalía 7,5 dB): −4,2 dB
- **456440__inspectorj__bird-whi · C Definición**: Suaviza la dureza en 2–5 kHz sin quitar definición del resto; Suaviza una resonancia persistente en 7,3 kHz (sobresalía 7,5 dB): −3,3 dB; Intención «Definición»: +0,6 dB por encima de 10 kHz
- **5703-47212-0000 · A Natural**: Controla el exceso de graves en 60–250 Hz (+9,5 dB sobre sus vecinas)
- **5703-47212-0000 · B Cálida**: Controla el exceso de graves en 60–250 Hz (+9,5 dB sobre sus vecinas)
- **5703-47212-0000 · C Aire y presencia**: Controla el exceso de graves en 60–250 Hz (+9,5 dB sobre sus vecinas); Mejora la definición en 2–5 kHz (estaba 7,3 dB por debajo de sus vecinas); Intención «Aire y presencia»: +2,0 dB alrededor de 3,2 kHz
- **Hungarian_Dance_number_5_-_A · A Natural**: Suaviza una resonancia persistente en 387 Hz (sobresalía 10,9 dB): −2,9 dB; Reduce la acumulación de medios graves (barro): estaba 5,9 dB por encima de sus vecinas
- **Hungarian_Dance_number_5_-_A · B Equilibrado**: Añade aire por encima de 10 kHz, donde faltaba energía; Suaviza una resonancia persistente en 387 Hz (sobresalía 10,9 dB): −7,5 dB; Reduce la acumulación de medios graves (barro): estaba 5,9 dB por encima de sus vecinas
- **Hungarian_Dance_number_5_-_A · C Carácter**: Añade aire por encima de 10 kHz, donde faltaba energía; Suaviza una resonancia persistente en 387 Hz (sobresalía 10,9 dB): −8,2 dB; Reduce la acumulación de medios graves (barro): estaba 5,9 dB por encima de sus vecinas; Intención «Carácter»: −1,5 dB alrededor de 300 Hz; Intención «Carácter»: +2,1 dB alrededor de 3,0 kHz
- **Karissa_Hobbs_-_Lets_Go_Fish · A Transparente**: No interviene: con esta intención no hay nada que justifique una corrección
- **Karissa_Hobbs_-_Lets_Go_Fish · B Cálida**: Suaviza una resonancia persistente en 2,6 kHz (sobresalía 8,9 dB): −4,0 dB; Suaviza una resonancia persistente en 6,6 kHz (sobresalía 7,9 dB): −3,3 dB; Intención «Cálida»: +2,7 dB alrededor de 180 Hz
- **Karissa_Hobbs_-_Lets_Go_Fish · C Moderna**: Suaviza una resonancia persistente en 2,6 kHz (sobresalía 8,9 dB): −3,6 dB; Suaviza una resonancia persistente en 6,6 kHz (sobresalía 7,9 dB): −2,5 dB; Intención «Moderna»: +1,5 dB por debajo de 70 Hz; Intención «Moderna»: +2,0 dB por encima de 10 kHz; Conserva el cuerpo natural (80–300 Hz sin cambios)
- **Kevin_MacLeod_-_P_I_Tchaikov · A Natural**: Reduce la acumulación de medios graves (barro): estaba 7,4 dB por encima de sus vecinas
- **Kevin_MacLeod_-_P_I_Tchaikov · B Equilibrado**: Mejora la definición en 2–5 kHz (estaba 12,1 dB por debajo de sus vecinas); Reduce la acumulación de medios graves (barro): estaba 7,4 dB por encima de sus vecinas; Suaviza una resonancia persistente en 11 kHz (sobresalía 39,9 dB): −3,6 dB
- **Kevin_MacLeod_-_P_I_Tchaikov · C Carácter**: Mejora la definición en 2–5 kHz (estaba 12,1 dB por debajo de sus vecinas); Reduce la acumulación de medios graves (barro): estaba 7,4 dB por encima de sus vecinas; Suaviza una resonancia persistente en 11 kHz (sobresalía 39,9 dB): −3,3 dB; Intención «Carácter»: −2,2 dB alrededor de 300 Hz; Intención «Carácter»: +3,1 dB alrededor de 3,0 kHz
- **Kevin_MacLeod_-_Vibe_Ace · A Transparente**: Ajuste leve del equilibrio general: no hay problemas marcados que corregir
- **Kevin_MacLeod_-_Vibe_Ace · B Cálida**: Atenúa algo la sibilancia (corrección estática; la dinámica llegará con la EQ dinámica); Reduce la acumulación de medios graves (barro): estaba 4,3 dB por encima de sus vecinas
- **Kevin_MacLeod_-_Vibe_Ace · C Moderna**: Reduce la acumulación de medios graves (barro): estaba 4,3 dB por encima de sus vecinas; Intención «Moderna»: +1,8 dB por debajo de 70 Hz; Intención «Moderna»: −1,2 dB alrededor de 350 Hz
- **admiralbob77_-_Choice_-_Drum · A Orgánica**: Controla el exceso de graves en 60–250 Hz (+11,9 dB sobre sus vecinas)
- **admiralbob77_-_Choice_-_Drum · B Impacto**: Controla el exceso de graves en 60–250 Hz (+11,9 dB sobre sus vecinas); Intención «Impacto»: −1,8 dB alrededor de 400 Hz
- **admiralbob77_-_Choice_-_Drum · C Definición**: Controla el exceso de graves en 60–250 Hz (+11,9 dB sobre sus vecinas); Intención «Definición»: −2,0 dB alrededor de 450 Hz; Intención «Definición»: +2,2 dB alrededor de 4,0 kHz; Intención «Definición»: +2,0 dB por encima de 10 kHz
- **drese-midi · A Natural**: Mejora la definición en 2–5 kHz (estaba 19,1 dB por debajo de sus vecinas)
- **drese-midi · B Equilibrado**: Mejora la definición en 2–5 kHz (estaba 19,1 dB por debajo de sus vecinas)
- **drese-midi · C Carácter**: Mejora la definición en 2–5 kHz (estaba 19,1 dB por debajo de sus vecinas); Intención «Carácter»: −0,6 dB alrededor de 300 Hz; Intención «Carácter»: +0,9 dB alrededor de 3,0 kHz
- **drese-tempo · A Natural**: Suaviza una resonancia persistente en 3,1 kHz (sobresalía 13,3 dB): −1,3 dB; Suaviza una resonancia persistente en 2,7 kHz (sobresalía 13,8 dB): −1,5 dB; Suaviza una resonancia persistente en 1,3 kHz (sobresalía 11,2 dB): −3,1 dB; Suaviza una resonancia persistente en 1,2 kHz (sobresalía 8,9 dB): −3,1 dB
- **drese-tempo · B Equilibrado**: Suaviza una resonancia persistente en 3,1 kHz (sobresalía 13,3 dB): −2,9 dB; Suaviza una resonancia persistente en 2,7 kHz (sobresalía 13,8 dB): −3,4 dB; Suaviza una resonancia persistente en 1,3 kHz (sobresalía 11,2 dB): −5,7 dB; Suaviza una resonancia persistente en 1,2 kHz (sobresalía 8,9 dB): −5,7 dB
- **drese-tempo · C Carácter**: Suaviza una resonancia persistente en 1,3 kHz (sobresalía 11,2 dB): −5,4 dB; Suaviza una resonancia persistente en 1,2 kHz (sobresalía 8,9 dB): −5,4 dB
- **glacier-bay-humpback · A Cálido**: Reduce la acumulación de medios graves (barro): estaba 12,3 dB por encima de sus vecinas; No realza en 250 Hz: esa zona ya sobresale en esta grabación; No recorta por encima de 8,0 kHz: esa zona ya está por debajo de sus vecinas
- **glacier-bay-humpback · B Limpio**: Reduce la acumulación de medios graves (barro): estaba 12,3 dB por encima de sus vecinas; Intención «Limpio»: −1,5 dB alrededor de 400 Hz
- **glacier-bay-humpback · C Definición**: Reduce la acumulación de medios graves (barro): estaba 12,3 dB por encima de sus vecinas; Intención «Definición»: −2,2 dB alrededor de 300 Hz; Intención «Definición»: +2,6 dB alrededor de 2,5 kHz
- **pibble · A Orgánica**: Reduce la acumulación de medios graves (barro): estaba 13,7 dB por encima de sus vecinas
- **pibble · B Impacto**: Reduce la acumulación de medios graves (barro): estaba 13,7 dB por encima de sus vecinas; Intención «Impacto»: −1,0 dB alrededor de 400 Hz
- **pibble · C Definición**: Reduce la acumulación de medios graves (barro): estaba 13,7 dB por encima de sus vecinas; Intención «Definición»: −2,5 dB alrededor de 450 Hz; Intención «Definición»: +2,8 dB alrededor de 4,0 kHz
- **snare-accelerate · A Orgánica**: Suaviza una resonancia persistente en 496 Hz (sobresalía 8,6 dB): −2,2 dB; Reduce la acumulación de medios graves (barro): estaba 3,5 dB por encima de sus vecinas
- **snare-accelerate · B Impacto**: Suaviza una resonancia persistente en 496 Hz (sobresalía 8,6 dB): −6,7 dB; Reduce la acumulación de medios graves (barro): estaba 3,5 dB por encima de sus vecinas; Intención «Impacto»: −2,0 dB alrededor de 400 Hz
- **snare-accelerate · C Definición**: Suaviza una resonancia persistente en 496 Hz (sobresalía 8,6 dB): −5,8 dB; Reduce la acumulación de medios graves (barro): estaba 3,5 dB por encima de sus vecinas; Intención «Definición»: −1,5 dB alrededor de 450 Hz; Intención «Definición»: +1,9 dB alrededor de 4,0 kHz
- **sorohanro_-_solo-trumpet-06 · A Natural**: Ajuste leve del equilibrio general: no hay problemas marcados que corregir
- **sorohanro_-_solo-trumpet-06 · B Equilibrado**: Mejora la definición en 2–5 kHz (estaba 8,1 dB por debajo de sus vecinas); Suaviza una resonancia persistente en 1,8 kHz (sobresalía 10,6 dB): −3,4 dB
- **sorohanro_-_solo-trumpet-06 · C Carácter**: Mejora la definición en 2–5 kHz (estaba 8,1 dB por debajo de sus vecinas); Suaviza una resonancia persistente en 1,8 kHz (sobresalía 10,6 dB): −3,0 dB

## 6. Fase 6: bandas que pasan a dinámicas en grabaciones reales

Bandas dinámicas por propuesta (A/B/C) cuando el generador recibe el perfil de nivel de la grabación. Una banda solo se vuelve dinámica si corrige un problema intermitente medido (DSP_SPEC). Las filas de las secciones anteriores usan las propuestas estáticas para poder compararlas con la Fase 3.

| Grabación | Instrumento | Dinámicas A/B/C |
|---|---|---|
| 147793__setuniman__sweet-wal | Vientos | 0/0/0 |
| 198-209-0000 | Voz femenina | 0/0/0 |
| 3436-172162-0000 | Voz masculina | 0/0/0 |
| 442789__lena-orsa__happy-mus | Piano | 0/0/0 |
| 456440__inspectorj__bird-whi | Hi-hat | 0/0/0 |
| 5703-47212-0000 | Voz masculina | 0/0/0 |
| Hungarian_Dance_number_5_-_A | Cuerdas | 0/0/0 |
| Karissa_Hobbs_-_Lets_Go_Fish | Mezcla completa | 0/0/0 |
| Kevin_MacLeod_-_P_I_Tchaikov | Cuerdas | 0/0/0 |
| Kevin_MacLeod_-_Vibe_Ace | Mezcla completa | 0/1/1 |
| admiralbob77_-_Choice_-_Drum | Batería completa | 0/0/0 |
| drese-midi | Vientos | 0/0/0 |
| drese-tempo | Cuerdas | 0/0/0 |
| glacier-bay-humpback | Pad | 0/0/0 |
| pibble | Toms | 0/0/0 |
| snare-accelerate | Caja | 0/0/0 |
| sorohanro_-_solo-trumpet-06 | Vientos | 0/0/0 |

- **Kevin_MacLeod_-_Vibe_Ace**
  - B: Banda dinámica en 7255 Hz: el nivel de esa región varía 11.2 dB entre los momentos normales y los fuertes (p50 -49.3 dBFS, p90 -38.1 dBFS), 5.0 dB más que la señal completa, así que la sibilancia es intermitente. Recorta hasta -2.5 dB solo por encima de -45.0 dBFS y deja intactos los momentos en que no aparece.
  - C: Banda dinámica en 326 Hz: el nivel de esa región varía 9.6 dB entre los momentos normales y los fuertes (p50 -29.3 dBFS, p90 -19.7 dBFS), 3.4 dB más que la señal completa, así que la resonancia es intermitente. Recorta hasta -2.5 dB solo por encima de -26.9 dBFS y deja intactos los momentos en que no aparece.
