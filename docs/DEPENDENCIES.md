# Dependencias y licencias (revisado 2026-12-09)

| Dependencia | Versión | Licencia | Uso | Estado |
|---|---|---|---|---|
| JUCE | 8.0.15 (tag, 2026-07-21) | AGPLv3 **o** licencia JUCE (Starter gratis hasta 20 000 USD/año de ingresos; Indie/Pro de pago por encima) | Framework de plugin y UI | Integrado (`third_party/JUCE`) |
| VST3 SDK | 3.8.0 (incluido en JUCE) | MIT (desde VST 3.8, oct-2025) | Formato VST3 | Integrado |
| ONNX Runtime | por fijar | MIT | Inferencia local del clasificador (Fase 2) | Pendiente |
| YAMNet (Google) | — | Apache-2.0 | Candidato a clasificador (clases AudioSet: voz masculina/femenina, coro, guitarra, bajo, piano, sintetizador, bombo, caja, hi-hat, cuerdas, vientos…) | Pendiente de evaluar |
| PANNs (CNN14) | — | MIT | Candidato alternativo, más preciso y más pesado | Pendiente de evaluar |
| Essentia (biblioteca) | — | AGPLv3 (o licencia comercial de la UPF) | Descriptores | **No recomendada** salvo que el proyecto se publique como AGPL |
| Modelos Essentia (Discogs-EffNet, etc.) | — | CC BY-NC-SA 4.0 (no comercial) | — | **Descartados** para un producto comercial |
| Eigen | 3.4 | MPL-2.0 | Álgebra para el optimizador (Fase 3) | Pendiente |
| Demucs (htdemucs) | — | MIT (código); verificar términos de los pesos antes de integrar | Separación de fuentes (Fase 6) | Pendiente; ver tamaño/CPU |
| NumPy / SciPy | 2.5.3 / 1.18.1 | BSD | Validación fuera del plugin | En uso (`tools/validation`) |

## Implicación importante de licencias
- Si PRISM Q se distribuye **cerrado y comercial**: usar la licencia JUCE (Starter gratis mientras los
  ingresos sean < 20 000 USD/año) y evitar Essentia y sus modelos.
- Si se distribuye **como software libre**: AGPLv3 permite JUCE y Essentia.
- Esta decisión corresponde al propietario del proyecto; no afecta al código de la Fase 1.
