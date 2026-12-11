# Distribución de PRISM Q

## Cómo se compila
El workflow **`distribution`** se lanza a mano (Actions → distribution → Run workflow). No publica ninguna
Release. Produce un artefacto `PRISM-Q-distribucion-<commit>` (retención: 30 días) con este contenido:

| Archivo | Contenido |
|---|---|
| `PRISM-Q-VST3-Windows-x64.zip` | `PRISM Q.vst3` + instrucciones + licencias de terceros |
| `PRISM-Q-VST3-macOS-Universal.zip` | VST3 Universal (arm64 + x86_64), firma ad hoc |
| `PRISM-Q-AU-macOS-Universal.zip` | Audio Unit Universal, firma ad hoc |
| `PRISM-Q-VST3-Linux-x64.zip` | VST3 para glibc ≥ 2.35, sin símbolos de depuración |
| `SHA256SUMS.txt` | Hashes de todo lo anterior |
| `THIRD-PARTY-LICENSES.txt` | Avisos y licencias de terceros |
| `BUILD_INFO.txt` | Commit, enlace a la ejecución, versiones de JUCE y pluginval |
| `auditoria/` | Informe de auditoría de cada binario |

Cada plataforma pasa estos pasos antes de empaquetarse:
- compilación Release;
- `ctest` completo (en Linux, sin red);
- pluginval con strictness 10;
- en macOS, además, `auval -strict` en arm64 y en x86_64 (Rosetta);
- auditoría de binarios.

El job de empaquetado vuelve a comprobar que el commit auditado está incrustado en cada binario de cada zip.

Para comprobar un paquete descargado: `sha256sum -c SHA256SUMS.txt` (Linux),
`shasum -a 256 -c SHA256SUMS.txt` (macOS) o `certutil -hashfile <zip> SHA256` (Windows).

Coste estimado de una ejecución en un repositorio privado:
- ~35 min de macOS × 10;
- ~30 min de Windows × 2 (más ~15 × 2 del verificador de Synkopa);
- ~25 min de Linux.

En total, unos 500 minutos facturables de los 2000 gratuitos al mes del plan Free. En repositorios públicos los
runners estándar son gratuitos.

## Instalación
Instrucciones por sistema en `docs/install/`. Cada zip incluye la suya como `LEEME-INSTALACION.txt`.

## macOS: firma, notarización y Gatekeeper
- **Estado actual: firma ad hoc** (`codesign --sign -`), sin identidad de desarrollador y **sin notarizar**.
  - En Apple Silicon el sistema exige al menos firma ad hoc para cargar código arm64, y esta la cumple.
  - Pero Gatekeeper bloquea por defecto los archivos descargados de Internet (atributo de cuarentena).
  - El usuario tiene que quitar la cuarentena a mano con `xattr -dr com.apple.quarantine <plugin>`, como
    explica el LEEME.
- **Para distribuirlo sin fricción hace falta:**
  1. El **Apple Developer Program** (de pago, anual). No se ha contratado: requiere autorización del propietario.
  2. Un certificado **Developer ID Application** (VST3 y AU firmados con `--options runtime --timestamp`).
  3. **Notarización** con `xcrun notarytool submit … --wait` y después `xcrun stapler staple` sobre cada bundle,
     o sobre un `.pkg` / `.dmg` firmado con *Developer ID Installer*.
  4. En CI, el certificado (.p12) y la contraseña de la app irían como **secretos cifrados** del repositorio,
     importados en un llavero temporal que se destruye al acabar el job. Nunca se subirían al repositorio
     (el `.gitignore` ya excluye `*.p12`, `*.pem`, `*.keychain*` y los perfiles).
- **Windows:** sin firma Authenticode. SmartScreen puede avisar. Un certificado de firma de código es de pago
  y no se ha contratado.

## Synkopa
Synkopa (https://github.com/miskibin/synkopa) es un DAW libre (AGPL-3.0) que aloja plugins VST3 en Windows x64 y
Linux x64. En macOS solo admite VST3 de Apple Silicon y sin editor nativo. Su catálogo de plugins gratuitos
(https://github.com/miskibin/awesome-free-vst) exige lo siguiente:

1. Plugin **gratuito sin condiciones**, VST3 para Windows x64 o Linux x64.
2. Una **versión estable** descargable desde las **Releases de GitHub del desarrollador** o desde su web (no
   espejos), en `zip`, `tar.gz` o `tar.xz`.
3. Una ficha `plugins/<id>.json` según su esquema. Se prefiere código abierto con licencia SPDX, aunque se admite
   freeware.
4. El CI del catálogo pasa su verificador (`synkopa-plugin-check`). Comprueba:
   - que se expone un efecto estéreo;
   - que se instancia a 48 kHz / 512;
   - que el audio es finito;
   - que funciona también a 44,1 kHz / 64 y a 96 kHz / 1024;
   - que el estado se guarda y se recupera;
   - que el editor se abre y dibuja;
   - que se cierra limpiamente.

**Qué está preparado en este repositorio:**
- `distribution.yml` compila el verificador desde un commit fijo de Synkopa y lo ejecuta sobre nuestros
  VST3 de Windows y de Linux, con el mismo procedimiento que el CI del catálogo (Xvfb + openbox en Linux,
  OpenGL por software en Windows).
- El informe JSON y la captura quedan como artefactos `synkopa-windows-x64` y `synkopa-linux-x64`.
- `docs/synkopa/prism-q.json` es un **borrador** de ficha. Sus campos pendientes no se pueden rellenar sin
  Release pública ni licencia elegida.

**Qué falta, y es decisión del propietario:**
- elegir la licencia;
- hacer público el repositorio, o al menos publicar una Release con los zips;
- rellenar URL y versión, y ejecutar `python scripts/catalog.py pin prism-q`;
- abrir el PR en `awesome-free-vst`.

Nada de esto se ha hecho ni se ha enviado a Synkopa.

**Resultado del verificador** (detalle en `docs/SECURITY_AUDIT.md`):
- **Windows x64:** "works" en las 8 comprobaciones, en dos ejecuciones.
- **Linux x64:** "works" en las 8 comprobaciones y en la regresión X11, con el parche de JUCE D63
  (https://github.com/jpr77/prism-q/actions/runs/48819675563). Antes del parche el editor se cerraba en 2 de 18 ejecuciones.
