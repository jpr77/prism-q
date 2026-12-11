# Siguiente tarea (checkpoint del 11-12-2026)

**Rama:** `fase6-dynamic-eq`. **Base:** tag `baseline-fase5` (`32a4f81`). `main` no se ha tocado.

## Hecho en esta sesión
- **Fase 5.1:** especificación guardada; línea base congelada y verificada; matrices Pro-Q 4, smart:EQ 4, Ozone 12
  y Synkopa v0.9.53; plan de validación y estado trazable.
- **Fase 6 v1 (EQ dinámico):**
  - núcleo con 8 pruebas;
  - parámetros con migración de estado;
  - interfaz (panel y gráfico);
  - decisión automática estática/dinámica verificada;
  - banco con grabaciones reales.
- Resultados en `TEST_REPORT.md` §Fase 6.

## Siguiente tarea concreta
1. El CI de la rama (Windows y Linux) está en verde (ejecución 48738362580). Con la aprobación del propietario:
   fusionar en `main` y lanzar `distribution` (macOS, unos 300 minutos facturables; en diciembre quedan unos 350
   de los 2000 gratuitos, según la estimación).
2. **Fase 6, v1.1:**
   - sidechain externo (bus de entrada auxiliar del plugin; probar en pluginval y en Synkopa);
   - expansión descendente (modo "por debajo");
   - modo de detector pico/RMS;
   - criterios en DSP_SPEC antes de implementar.
3. **Fase 6B:**
   - corrección del warping cerca de Nyquist (criterio: < 0,1 dB hasta 0,45·fs en Bell);
   - Tilt Shelf y Flat Tilt;
   - dinámica en fase lineal (D61).
4. **Investigación de Synkopa en Linux:** reproducir el cierre intermitente del editor con un build de depuración
   (símbolos sin `strip`) bajo el verificador, y considerar un parche de JUCE (`removeWindowDecorations`).
5. **CLAP:** evaluar clap-juce-extensions (MIT) frente a JUCE 9.0.7; Synkopa v0.9.53 ya acepta CLAP.
