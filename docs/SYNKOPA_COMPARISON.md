# PRISM frente a Synkopa — comparación

**Versión de Synkopa evaluada:** v0.9.53 (tag del 10-12-2026, commit `3b3e6e7f6ddd9d73f27f434f572e762df7514672`),
comprobada el 11-12-2026 con `git ls-remote` y su `CHANGELOG.md`. Fuentes:
- documentación de la versión en `site/docs/dynamics.html` y `site/docs/mastering.html`;
- registro de cambios.

**Estado de este documento: matriz funcional inicial.** Aún no hay comparación de audio. Synkopa no se ha podido
ejecutar en este entorno (Linux sin pantalla y sin sus dependencias de sistema). Lo que sí hay es el resultado de
su verificador oficial de plugins sobre PRISM Q (ver más abajo).

## Compatibilidad comprobada
Verificador del catálogo `synkopa-plugin-check` en el commit `5353f418`, ejecutado en GitHub Actions sobre los
binarios de la base:

| Plataforma | Resultado |
|---|---|
| Windows x64 | "works" en las 8 comprobaciones (scan, instantiate, audio, rates, state, editor, screenshot, teardown), en dos ejecuciones |
| Linux x64 | "works" en las 8 comprobaciones y en la regresión X11, con el parche D63. Antes, el editor se cerraba en 2 de 18 ejecuciones |

Novedad de la v0.9.53: Synkopa acepta plugins **CLAP**. PRISM Q aún no se compila en CLAP.

Pendiente:
- probar dentro del DAW real: automatización, compensación de latencia, proyectos guardados, render;
- volver a verificar la rama de la Fase 6.

## Matriz funcional: PRISM Q (rama de la Fase 6) frente a Parametric EQ de Synkopa

| Aspecto | PRISM Q | Synkopa Parametric EQ (según su documentación) | Estado |
|---|---|---|---|
| Formas de banda | Bell, shelves, cortes 6–96 dB/oct, Notch, Band Pass | Bell, Low/High shelf, Low/High cut, Notch | documentado |
| Canal por banda | Stereo/L/R/M/S | ambos/L/R/M/S | documentado |
| Banda dinámica | umbral, rango ±, ratio, ataque y liberación; detector de la región | "Dynamic: on", RANGE y THRESH; sidechain desde otro insert | PRISM: probado. Synkopa: documentado |
| Sidechain | no (pendiente) | sí, desde otro insert | **Synkopa por delante**; ventaja del DAW para crear rutas |
| Fase lineal | sí, con latencia reportada | no documentado | no documentado en Synkopa |
| Analizador pre/post | sí | sí | documentado |
| Diagnóstico y propuestas A/B/C explicadas | sí | "mix assistant" que configura el sidechain y otras cosas | pendiente de medir |
| Comparación ciega a igual sonoridad | sí | comparación activado/desactivado | documentado |
| Coordinación entre pistas | no (fase 7) | el asistente tiene acceso nativo al proyecto | **Synkopa por delante (ventaja estructural)** |
| CPU / latencia / calidad de audio | medidas propias en TEST_REPORT | no medido | pendiente de medir |

## PRISM Master frente a Master de Synkopa
PRISM Master **no existe todavía**.

El Master de Synkopa (según su documentación):
- escucha la canción renderizándola hasta su posición;
- ajusta un EQ tonal suave, glue de tres bandas, Punch, ancho por bandas, clipper y limitador true peak;
- tiene objetivos de −16 a −8 LUFS, techo de −1 dBTP por defecto y Level match.

**Ventaja estructural de Synkopa:** puede renderizar la canción por sí mismo. Un plugin externo necesita que el
usuario reproduzca o renderice el audio. Se compara en las fases 13–14.

## Metodología prevista
Misma entrada, sonoridad igualada y además al objetivo real de LUFS/true peak, sin limitadores duplicados.
Detalle en `VALIDATION_PLAN.md`.
