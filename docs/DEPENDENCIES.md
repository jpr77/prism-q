# Dependencias y licencias (revisado 2026-12-10)

Las licencias de lo que va dentro del binario y la recomendación de licencia están en `docs/LICENSING.md`. Los textos
completos se generan en `THIRD-PARTY-LICENSES.txt` con cada compilación de distribución.

| Dependencia | Versión | Licencia | Uso | Estado |
|---|---|---|---|---|
| JUCE | 9.0.7 (commit ae9ad0d7…, verificado en CI) | AGPLv3 **o** licencia JUCE (Starter gratis hasta 20 000 USD/año de ingresos; Indie/Pro de pago por encima) | Framework de plugin y UI | Integrado (`third_party/JUCE`), con un parche de una línea (`patches/juce`, D63) |
| VST3 SDK | 3.8.0 (incluido en JUCE) | MIT (desde VST 3.8, oct-2025) | Formato VST3 | Integrado |
| ONNX Runtime | — | MIT | Inferencia | **No necesario en Fase 2**: la red se ejecuta con código C++ propio (ver D16) |
| **musicnn MTT_vgg** (MTG-UPF) | 0.1.0 (PyPI) | ISC (código y pesos) | Etiquetado musical (50 etiquetas) | **Integrado** (`resources/models/mtt_vgg.pqnn`, 2,5 MB). Nota: entrenado con MagnaTagATune, cuyos audios son CC BY-NC-SA; la licencia de los pesos declarada por los autores es ISC. Revisión legal recomendada antes de vender |
| YAMNet (Google) | — | Apache-2.0 | Candidato futuro (clases AudioSet: incluye bombo, caja, hi-hat, bajo, metales) | No accesible desde el entorno de desarrollo (TF Hub/Kaggle bloqueados) |
| PANNs (CNN14) | — | MIT | Candidato futuro, más preciso y más pesado | No accesible (pesos en Zenodo, bloqueado) |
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

## Herramientas de desarrollo (no se distribuyen)
TensorFlow 2.22 + tf-keras, librosa 1.0.1, pyloudnorm y soundfile, instalados en `third_party/.venv` (dentro
del proyecto) solo para exportar el modelo y generar referencias de paridad (`tools/model/export_mtt_vgg.py`).

## Herramientas de CI (no se distribuyen)
| Herramienta | Versión fijada | Licencia | Uso |
|---|---|---|---|
| actions/checkout, upload-artifact, download-artifact, setup-python | SHA de v7.0.1 / v7.0.2 / v8.0.2 / v7.1.0 | MIT | CI |
| pluginval (Tracktion) | v1.0.4 + SHA-256 | GPL-3.0 (herramienta, no se enlaza) | Validación |
| gitleaks | 8.30.1 (contenedor) | MIT | Búsqueda de secretos |
| TruffleHog | 3.100.1 (contenedor) | AGPL-3.0 (herramienta, no se enlaza) | Búsqueda de secretos |
| synkopa-plugin-check | miskibin/synkopa @ 5353f418 | AGPL-3.0 (herramienta, no se enlaza) | Verificación del catálogo |
| detect-secrets (local) | 1.5.0 | Apache-2.0 | Auditoría local del historial |
| NumPy / SciPy | 2.5.3 / 1.18.1 | BSD | Validación de filtros |
