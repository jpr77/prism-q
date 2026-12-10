# Privacidad — PRISM Q

PRISM Q funciona **solo en tu ordenador**.

- **Sin conexión a Internet.** El plugin no incluye código de red. No usa sockets, HTTP, ni el navegador web de
  JUCE (compilado con `JUCE_WEB_BROWSER=0` y `JUCE_USE_CURL=0`), y no lanza procesos externos. Las pruebas de
  CI se ejecutan dentro de un espacio de nombres sin red (`unshare -n`) para demostrarlo.
- **El audio no sale del equipo.** El análisis (espectro, sonoridad, tonalidad, clasificación de instrumentos)
  se hace en local, con un modelo pequeño incrustado en el propio binario.
- **Sin telemetría ni recogida de datos.** No hay estadísticas de uso, informes de errores automáticos,
  identificadores de equipo, cuentas ni activación en línea.
- **Sin servicios de pago ni suscripciones.**

## Qué se guarda y dónde
- **En el proyecto del DAW** (como cualquier plugin): los parámetros, el último análisis resumido (números, no
  audio) y las propuestas y versiones personalizadas.
- **Solo en la versión Standalone:** JUCE guarda la configuración del dispositivo de audio (interfaz, frecuencia
  de muestreo, tamaño de búfer) en un archivo de ajustes del usuario (`~/Library/Application Support`,
  `%APPDATA%` o `~/.config`). Los formatos VST3/AU no escriben ningún archivo.

PRISM Q no lee archivos del disco, salvo los que le pase el host.
