# Historial de mediciones

Medidas reales. La máquina es la de desarrollo, Linux x86_64 (no es hardware de referencia), salvo que se indique
otra cosa.

| Fecha | Commit / rama | Medida | Valor | Fuente |
|---|---|---|---|---|
| 2026-12-11 | `32a4f81` (base F5) | CPU, 24 Bell estéreo @48 kHz | 0,67 % de un núcleo | ctest |
| 2026-12-11 | `32a4f81` | CPU, 32 instancias × 8 bandas | 7,6 % | ctest |
| 2026-12-11 | `32a4f81` | Análisis completo de 20 s estéreo | 4,3 s | ctest |
| 2026-12-11 | `32a4f81` | Generación de las tres propuestas | 103 ms | ctest |
| 2026-12-11 | `32a4f81` | Banco F5: corrección útil / colateral / distancia mínima | 0,68 / 1,03 / 1,54 dB | BENCH_PHASE5 (repetido; idéntico) |
| 2026-12-11 | `fase6-dynamic-eq` | CPU, 24 Bell **dinámicas** estéreo @48 kHz | 1,47 % | TestDynamics |
| 2026-12-11 | `fase6-dynamic-eq` | Perfil de nivel, 20 s estéreo | 0,14 s | TestDynamicsAdvisor |
| 2026-12-11 | `fase6-dynamic-eq` | Banco: grabaciones reales con bandas dinámicas | 1 de 17 (2 bandas) | BENCH_PHASE6 §6 |
| 2026-12-10 | `369175d` | Builds de distribución en CI (Win/mac Universal/Linux): ctest, pluginval y auval OK | — | SECURITY_AUDIT §6 |
