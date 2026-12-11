# PRISM Intelligence — especificación (11-12-2026)

## Qué hay hoy

| Componente | Naturaleza | Validación |
|---|---|---|
| Clasificador | Red preentrenada musicnn MTT_vgg (ISC) ejecutada localmente, más reglas acústicas | Paridad con TensorFlow ≤ 5e-7. Falta la evaluación con un conjunto amplio |
| Hallazgos (resonancias, sibilancia, dureza, nasal, brillo…) | Mediciones con reglas | Pruebas con problemas inyectados |
| Optimizador y propuestas A/B/C | Optimización multiobjetivo con objetivos por familia **escritos a mano** | Banco frente a la Fase 3 |
| Decisión estática/dinámica (Fase 6) | **Heurística** sobre el perfil de nivel (D59) | Verificada procesando audio con el motor real; banco con grabaciones reales |

En la interfaz y en la documentación, las reglas y heurísticas se llaman así; no se presentan como "IA".

## Principios
- No hay aprendizaje de preferencias personales.
- Las explicaciones se derivan de medidas e incluyen la incertidumbre.
- Si nada necesita corrección, se recomienda no procesar.
- Los bloqueos del usuario tienen prioridad.

## Siguientes pasos (fases 8 y 8B)
- Perfiles estadísticos por instrumento y género.
- Evaluación de las propuestas sobre audio real procesado.
- Lock & Reoptimize por parámetro.
- Quick Controls por intención.
- Auto Adaptive opcional, desactivado por defecto.
