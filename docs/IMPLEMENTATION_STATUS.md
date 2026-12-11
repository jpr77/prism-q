# Estado de implementación — matriz trazable de requisitos

**Referencia:** `MASTER_SPEC.md`. Actualizado el 11-12-2026, en `main` (commit d1bbf67 y posteriores).

**Estados posibles**, en orden de avance:
- pendiente
- investigación
- implementación
- parcial
- implementada
- compilada
- probada (pruebas automáticas)
- validada técnicamente (mediciones frente a criterios definidos antes)
- validada perceptualmente (escucha humana; G5)

No se usan porcentajes de avance.

| Req. (MASTER_SPEC) | Descripción | Estado | Evidencia |
|---|---|---|---|
| §2 | Fase 5 congelada y preservada | **validada técnicamente** | `BASELINE_PHASE5.md`, tag `baseline-fase5`; banco idéntico (118 filas) |
| §5 | 24 bandas; Bell, shelves, cortes 6–96 dB/oct, Notch, Band Pass; Stereo/L/R/M/S | validada técnicamente | Fases 1 y 4; SciPy |
| §5.1 | Tilt, Flat Tilt, All Pass, Brickwall, pendientes continuas | pendiente | PRO_Q4_GAP_ANALYSIS (fase 6B) |
| §5.1 | Corrección de la deformación cerca de Nyquist | pendiente | 6B |
| §5.2 | Zero Latency | validada técnicamente | Fase 1 |
| §5.2 | Linear Phase (una resolución) | validada técnicamente | Fase 1 |
| §5.2 | Natural Phase; varias resoluciones | pendiente | 6B |
| §5.3 | **EQ dinámico**: umbral, rango ±, ratio, ataque, liberación, detector filtrado, M/S/L/R, enlace estéreo | **validada técnicamente (v1)** | `DSP_SPEC.md`, `TEST_REPORT.md` §Fase 6 |
| §5.3 | Dinámica: sidechain externo, expansión descendente, lookahead, peak/RMS, filtro del detector editable | pendiente | LIMITATIONS |
| §5.3 | Dinámica en fase lineal | pendiente | D61 (6B) |
| §5.3 | Configuración automática estática/dinámica | **probada (heurística v1)** | `TestDynamicsAdvisor`; BENCH_PHASE6 §6 |
| §5.3 | Integración con A/B/C (propuestas con bandas dinámicas, explicación, persistencia) | probada | Phase6_DynamicStateRoundTrip; razones en las propuestas |
| §5.3 | Visualización de la reducción | parcial | Franja del rango y marca de la ganancia actual; la curva no se anima |
| §5.4 | Dinámica espectral | pendiente | 6C |
| §5.5 | EQ Match / referencias | pendiente | 8 |
| §5.6 | Carácter | pendiente | 9 |
| §5.7 | Escalas 3/6/12/18/30 dB | implementada | Menú del gráfico |
| §5.7 | Sketch, Spectrum Grab, presets, copiar/pegar, polaridad, MIDI Learn, pantalla completa, analizador configurable | pendiente | 10 |
| §6 | Clasificador, hallazgos, optimizador, explicaciones, estrategia conservadora | validada técnicamente (Fase 5) | BENCH_PHASE5 |
| §6 | Evaluación de la clasificación con un conjunto amplio (P/R/F1, calibración) | pendiente | VALIDATION_PLAN |
| §7 | A/B/C, ciego, igual sonoridad, tu versión, bloqueo, restauración | validada técnicamente (Fases 3–5) | — |
| §7 | Lock & Reoptimize de parámetros sueltos; Quick Controls por intención | parcial (bloqueo por banda) | 8B |
| §8 | Intelligent Mix Network | pendiente | 7 |
| §9–10 | PRISM Master | pendiente | 13+ |
| §12 | VST3 (Win/mac/Linux), AU (mac), Standalone | probada (CI de distribución, base) | SECURITY_AUDIT §6 |
| §12 | CLAP | pendiente | JUCE 9.0.7 no lo trae; clap-juce-extensions (MIT) |
| §13 | Pruebas humanas A/B y ABX | pendiente | Kit de la Fase 5 preparado; sin participantes |
| §14 | Comparación con Synkopa | parcial (matriz funcional) | `SYNKOPA_COMPARISON.md` |
| §18 | Compilación final de PRISM Q y PRISM Master | pendiente | Hay distribución de PRISM Q de la base; PRISM Master no existe |
