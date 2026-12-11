# Auditoría de seguridad, privacidad y distribución — 2026-12-10

Todo lo que aparece aquí salió de ejecuciones reales, en local (Linux x86_64) o en GitHub Actions. Lo que no se
pudo comprobar se dice expresamente. Ningún valor sensible se reproduce en este documento ni en los logs.

## 1. Privacidad del repositorio

| Elemento | Cómo se revisó | Resultado |
|---|---|---|
| Ramas y etiquetas | API de GitHub | Solo `main`. Ninguna etiqueta ni Release. Repositorio privado |
| Identidades en el historial | `git log` (autor y committer) | Una identidad genérica del proyecto (dominio `.local`) y una cuenta de GitHub con correo `noreply`. Ningún nombre real ni correo personal |
| Secretos en el historial (todos los commits) | gitleaks 8.30.1 y TruffleHog 3.100.1 en CI (sin verificación externa), detect-secrets 1.5.0 y un escáner propio de expresiones regulares en local, sobre cada instantánea del historial | **0 hallazgos**. TruffleHog: 1521 fragmentos, 15 MB, 0 secretos. Los únicos aciertos de detect-secrets son SHA de commits fijados en los workflows (falsos positivos) |
| Tokens (GitHub, Anthropic, OpenAI, AWS, Slack, Google), claves privadas, contraseñas, `.env` | Escáner propio + gitleaks/TruffleHog | Ninguno |
| Rutas locales | Escáner propio | Solo dos tipos: `/home/claude` (el entorno de desarrollo en la nube, no un equipo personal) en `docs/pluginval_linux_strictness10.log`, y la ruta del autor original de musicnn en dos archivos de `third_party/musicnn` |
| IP privadas, datos del equipo | Escáner propio | Ninguno |
| Mensajes de commit | Revisión | Solo el coautor `noreply@anthropic.com` y enlaces de sesión. No contienen credenciales |
| Imágenes PNG | Inspección de fragmentos | Sin metadatos (no hay tEXt, iTXt ni eXIf) |
| Logs de Actions (todas las ejecuciones previas) | `gh run view --log` | Solo rutas del runner. Los tokens de GitHub aparecen enmascarados (`***`) |

**No se encontraron credenciales comprometidas.** No hay nada que revocar ni rotar.

## 2. Seguridad del plugin

- **Red.** El código de PRISM Q no usa clases de red de JUCE (`URL`, `WebInputStream`, sockets), ni procesos
  externos (`ChildProcess`, `system`, `popen`), ni URLs. JUCE se compila con `JUCE_WEB_BROWSER=0` y
  `JUCE_USE_CURL=0`.
  - **Matiz:** el binario de Windows importa `WININET.dll` y `WS2_32.dll`, y una función `ShellExecuteW`.
    `juce_core` enlaza esas bibliotecas de forma incondicional (`#pragma comment(lib, ...)`) para sus clases
    `URL` y de sockets. PRISM Q nunca las invoca.
  - En macOS se enlazan WebKit y Security por las dependencias de módulo de JUCE (`juce_gui_extra`).
  - La lista exacta de funciones importadas está en el informe de auditoría de cada build.
- **Funcionamiento sin conexión.** Todo `ctest` se ejecuta dentro de un espacio de nombres sin red
  (`unshare -n`), en local y en el CI de Linux: 4/4. pluginval con strictness 10 también pasa sin red en local.
- **Archivos.** El plugin solo lee lo que le pasa el host: estado y audio. La lectura de WAV/bytes existe solo
  en las herramientas de prueba. La versión Standalone guarda la configuración de audio de JUCE (ver `PRIVACY.md`).
- **Telemetría, cuentas, APIs de pago:** ninguna.
- **Memoria y concurrencia.**
  - **ASan + UBSan** (RelWithDebInfo) sobre las pruebas del núcleo, del análisis y del plugin completo:
    - Sin errores de memoria ni comportamiento indefinido en el plugin.
    - Detectaron un fallo **en el arnés de pruebas**: los `operator new/delete` sustituidos no cubrían
      `new(nothrow)`. Corregido (D55).
    - Única aserción que falla bajo ASan: el límite de tiempo del análisis (23,2 s frente a 20 s), por la
      sobrecarga del instrumentado. En Release pasa.
  - **clang-tidy** (clang-analyzer, bugprone, cert, concurrency): 27 avisos revisados uno a uno, todos de estilo
    o falsos positivos. Destacan un "use-after-move" que no lo es (la cesión solo ocurre si `publish` tiene
    éxito) y accesos a `optional` ya protegidos.
  - **Prueba nueva `Dist_ConcurrentAutomation`:** un hilo "host" cambia parámetros al azar (tipo, activa,
    modo de fase…) mientras se procesan 10 s de audio. Resultado: salida finita, **0 asignaciones** en
    `processBlock` y pico acotado.
- **Hallazgo de portabilidad corregido.** En Apple Silicon fallaba `Identity_BitExact`: la contracción a FMA
  dejaba la ganancia de salida por defecto en −5,4·10⁻⁷ dB. Se reprodujo en Linux con `-mfma` y se corrigió con
  `-ffp-contract=off` (D56). No hubo que tocar ningún algoritmo DSP.

## 3. Licencias
Ver `docs/LICENSING.md`. En resumen:
- Todo lo que va dentro del binario permite distribución gratuita y en binario.
- JUCE exige AGPLv3 o su licencia comercial (Starter gratuita con límite de ingresos).
- **El proyecto no tiene licencia todavía** (decisión pendiente del propietario). La recomendada es
  AGPL-3.0-or-later.
- Riesgo a vigilar en uso comercial: los pesos de musicnn se entrenaron con datos CC BY-NC-SA.
- `THIRD-PARTY-LICENSES.txt` se genera en cada build e incluye 17 componentes de JUCE y 3 propios.

## 4. Protección del repositorio (cambios aplicados)

- **`.gitignore`** excluye:
  - credenciales: `.env*`, `*.pem`, `*.key`, `*.p12`, `*.pfx`, perfiles de aprovisionamiento, llaveros, `.netrc`;
  - archivos de depuración: `*.pdb`, `*.dSYM`, `*.ilk`, `*.log` (salvo `docs/`), `compile_commands.json`;
  - temporales y paquetes.
- **Todos los workflows:**
  - `permissions: contents: read`;
  - `persist-credentials: false`;
  - acciones fijadas por SHA de commit;
  - `timeout-minutes`;
  - ningún secreto.
- **Dependencias fijadas:**
  - JUCE por SHA, verificado en CI;
  - pluginval v1.0.4 con SHA-256 fijado para las tres plataformas (la release no publica digest);
  - NumPy y SciPy;
  - verificador de Synkopa por commit.
- **`secret-scan.yml`** pasa gitleaks y TruffleHog sobre todo el historial en cada push, en cada PR y cada semana.
- **Metadatos de los artefactos:**
  - rutas de compilación reescritas (`-ffile-prefix-map`, `/PDBALTPATH`);
  - `.so` de Linux sin símbolos;
  - zips deterministas, sin usuario ni grupo ni atributos extendidos (`ditto --norsrc --noextattr --noqtn --noacl`
    en macOS);
  - commit incrustado en el binario.
- **Documentación nueva:** `SECURITY.md`, `PRIVACY.md`, `docs/LICENSING.md`, `docs/DISTRIBUTION.md` y el
  inventario actualizado en `docs/DEPENDENCIES.md`.

## 5. Lo que no se pudo inspeccionar
- **Facturación de la cuenta de GitHub:** la API devuelve 403 desde esta sesión. Los minutos se estimaron a
  partir de la duración de los jobs de este repositorio.
- **Ajustes del repositorio** (protección de ramas, permisos por defecto de Actions, escaneo de secretos de
  GitHub): API no accesible (403). No se modificaron.
- **Descarga de los artefactos de Actions** desde el entorno de desarrollo: bloqueada. Se auditaron dentro del
  propio CI.
- **Cadenas `/Users/Sh…` en el binario de macOS:** son trozos del literal `/Users/Shared` de JUCE (carpeta común del sistema), partido por el compilador. Se comprobó en un build de diagnóstico y se añadió a la lista blanca de la auditoría.
- **Imágenes Docker de gitleaks y TruffleHog:** fijadas por etiqueta, no por digest, porque el registro no es
  accesible desde el entorno.
- **Prueba sin red en Windows y macOS:** solo análisis estático de importaciones.
- **DAW reales** (Reaper, Live, Logic, Cubase): no disponibles. Solo pluginval, auval y el verificador de Synkopa.

## 6. Resultados de compilación y pruebas

La compilación de distribución final es el **commit `369175df83457c4365d55f73674cc60ce9c36267`**, en la ejecución
https://github.com/jpr77/prism-q/actions/runs/48665752363.

| Plataforma | ctest | pluginval (strictness 10) | Otras | Auditoría del binario |
|---|---|---|---|---|
| Windows x64 (windows-2022, MSVC) | 4/4 | VST3: SUCCESS | — | sin problemas; commit incrustado |
| macOS Universal (macos-15, arm64) | 4/4 en arm64 | VST3: SUCCESS. AU: SUCCESS | Pruebas del núcleo (18), análisis (24) y plugin en **x86_64 con Rosetta 2**: 0 fallos. `auval -strict`: SUCCEEDED en arm64 y en x86_64. `lipo`: x86_64 + arm64. Mínimo: macOS 10.15 (Intel) y 11.0 (Apple Silicon). Firma ad hoc válida | sin problemas (VST3 y AU) |
| Linux x64 (ubuntu-22.04, GCC 12) | 4/4 **sin red** | VST3: SUCCESS | glibc ≥ 2.35 | sin problemas (antes y después de `strip`) |

En local (Linux x86_64) se ejecutó además:
- `ctest` completo sin red: 4/4.
- pluginval strictness 10 sin red: SUCCESS.
- ASan + UBSan.
- Una build con FMA forzada para reproducir el fallo de Apple Silicon.

Las pruebas cubren lo siguiente:
- frecuencias de muestreo de 44,1 a 192 kHz;
- bloques de 1 a 4096 muestras;
- mono y estéreo (prueba nueva `Dist_MonoAndStereo`);
- persistencia, incluido un estado real de la Fase 3;
- undo/redo;
- automatización concurrente (prueba nueva);
- identidad bit a bit;
- cero asignaciones en el hilo de audio;
- regresiones de las fases 1–5.

**Verificador de Synkopa** (`synkopa-plugin-check` @ 5353f418, mismo procedimiento que el CI del catálogo):

| | scan | instantiate | audio | rates | state | editor | screenshot | teardown |
|---|---|---|---|---|---|---|---|---|
| Windows x64 (2 ejecuciones) | OK | OK | OK | OK | OK | OK | OK | OK |
| Linux x64, ejecución final | OK | OK | OK | OK | OK | OK | OK | OK |
| Linux x64, 18 ejecuciones en total | OK | OK | OK | OK | OK | **2 fallos intermitentes** | | |

El fallo intermitente del editor en Linux venía de JUCE y se corrigió con un parche (D63). Tras el parche, en
https://github.com/jpr77/prism-q/actions/runs/48819675563, el resultado es "works" en Windows y en Linux. En Linux también pasa la regresión determinista, que antes
fallaba siempre. Los cuatro paquetes de esa ejecución pasaron la auditoría de binarios sin problemas: sin
secretos, sin correos y sin rutas personales.

**Hashes (SHA256SUMS.txt del artefacto final):**
```
9a44fdb606bd26996d7b1728da2fb0f41a913383cbc9d07e77c1ea047758d96c  PRISM-Q-VST3-Windows-x64.zip
b7b39fd1e3dbe3856117ca65511fa1e67766b895e4edc16153da64c0fbc9b768  PRISM-Q-VST3-macOS-Universal.zip
2f1e0f15f08a11d00eacdda0d4dd1a5c1703e33193d49a89073aca3539c2bcbc  PRISM-Q-AU-macOS-Universal.zip
30c38cc9ea0422a1294c049995e046a003f6ab31735279b7665aba5d0a65f626  PRISM-Q-VST3-Linux-x64.zip
8f0b542c1ca87e8476fc40c17bf3865c626eee9a7e46c4ffedc86ca824b357b0  THIRD-PARTY-LICENSES.txt
```
