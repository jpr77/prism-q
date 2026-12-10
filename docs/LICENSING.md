# Licencias de PRISM Q (auditoría del 2026-12-10)

**Estado actual:** el repositorio **no tiene archivo de licencia**. Legalmente eso equivale a "todos los derechos
reservados": nadie más puede redistribuir el código ni los binarios. Elegir la licencia corresponde al
propietario. Este documento no la cambia; solo informa y recomienda.

Esto no es asesoramiento legal.

## Componentes de terceros que van dentro del binario

| Componente | Versión | Licencia | Binario libre | Publicar código | Catálogo Synkopa | Redistribución por terceros | Uso comercial futuro |
|---|---|---|---|---|---|---|---|
| JUCE | 9.0.7 | AGPLv3 **o** licencia JUCE 9 (Starter gratuita hasta un límite de ingresos; Indie/Pro de pago) | Sí (AGPL o Starter) | Sí (AGPL); con Starter no es obligatorio | Sí | Con AGPL sí, con las mismas condiciones; con licencia JUCE, solo el propietario | Sí: AGPL permite vender, o licencia JUCE según ingresos |
| VST3 SDK | 3.8.0 | MIT | Sí | Sí | Sí | Sí | Sí |
| AudioUnitSDK (solo macOS AU) | 1.1.0 | Apache-2.0 | Sí | Sí | n/a (Synkopa no usa AU) | Sí | Sí |
| HarfBuzz | 15.0.0 | MIT-Modern-Variant | Sí | Sí | Sí | Sí | Sí |
| SheenBidi | 2.9.0 | Apache-2.0 | Sí | Sí | Sí | Sí | Sí |
| zlib, libpng, IJG jpeg, libwebp, LunaSVG, PlutoVG | (JUCE) | Zlib, libpng-2.0, IJG, BSD-3, MIT, MIT | Sí | Sí | Sí | Sí | Sí |
| FLAC, Ogg, Vorbis, Opus, opusfile, libopusenc | (JUCE) | BSD-3 | Sí | Sí | Sí | Sí | Sí |
| pslextensions (PreSonus) | — | dominio público | Sí | Sí | Sí | Sí | Sí |
| Pesos y código de **musicnn MTT_vgg** | 0.1.0 | ISC | Sí | Sí | Sí | Sí | **Riesgo**: ver abajo |
| Matriz mel exportada con librosa | 1.0.1 | ISC | Sí | Sí | Sí | Sí | Sí |
| Fuentes tipográficas | — | — | No se incluye ninguna; la UI usa las fuentes del sistema | | | | |
| Gráficos e iconos | — | propios | | | | | |

La lista completa y los textos de licencia se generan automáticamente en cada compilación de distribución, en
`THIRD-PARTY-LICENSES.txt` (`tools/audit/make_third_party_licenses.py`).

JUCE también incluye componentes que PRISM Q **no** compila y que por tanto no aparecen en el binario:
- SDK de AAX y SDK de ASIO.
- Oboe.
- LV2 y lilv.
- QuickJS y CHOC.
- Box2D.
- webview.
- Chromium cubic_bezier.

### Riesgo: pesos de musicnn
El código y los pesos de musicnn se publican con licencia ISC, que es permisiva. Sin embargo, el modelo se
entrenó con **MagnaTagATune**, y el audio de ese conjunto tiene licencia **CC BY-NC-SA 3.0** (no comercial).

Si los pesos de un modelo son "obra derivada" de sus datos de entrenamiento es una cuestión legal no resuelta.
- Para distribución **gratuita**, el riesgo es bajo.
- Para **venta**, conviene una revisión legal o sustituir el clasificador por uno entrenado con datos que
  permitan uso comercial.
- El análisis espectral, de sonoridad y de resonancias **no** depende de musicnn. El clasificador solo afina el
  tipo de instrumento.

## Recomendación
Hay dos caminos coherentes. La decisión es del propietario.

1. **AGPL-3.0-or-later (recomendada si se quiere entrar en el catálogo de Synkopa).**
   - Encaja con la licencia AGPL de JUCE sin pagar nada ni tener límite de ingresos.
   - El catálogo de Synkopa prefiere software libre con identificador SPDX, y Synkopa también es AGPL.
   - Permite vender binarios o servicios en el futuro.
   - Pero cualquiera podrá redistribuir y modificar el código con las mismas condiciones.
   - Para pasar después a una licencia cerrada hace falta ser titular de todo el código. Hoy lo es el
     propietario: no hay contribuciones externas.
2. **Freeware de código cerrado con la licencia JUCE 9 Starter.**
   - No obliga a publicar el código.
   - Tiene un límite de ingresos: por encima hay que pasar a Indie o Pro, de pago.
   - Synkopa admite freeware, pero prefiere código abierto.
   - Antes de elegirla, verificar las condiciones vigentes de la licencia JUCE 9.

En ambos casos hay que incluir `THIRD-PARTY-LICENSES.txt` en cada paquete, cosa que el workflow ya hace.
