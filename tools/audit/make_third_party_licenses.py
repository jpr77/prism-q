#!/usr/bin/env python3
"""Genera THIRD-PARTY-LICENSES.txt con los avisos de todo el código de terceros que contienen los binarios.

    python3 tools/audit/make_third_party_licenses.py <ruta_JUCE> <salida.txt>

Los componentes de JUCE se toman de su inventario SPDX (JUCE.spdx.json), filtrados por los módulos que enlaza
PRISM Q, y el texto de cada licencia se copia de los archivos vendorizados en el árbol de JUCE.
"""
import json, os, re, sys

# Módulos JUCE que enlaza el plugin (juce_audio_utils + juce_dsp y sus dependencias) y su contenido de terceros.
# Excluidos por no compilarse en PRISM Q: AAX SDK, ASIO SDK (JUCE_ASIO=0), Oboe (Android), LV2/lilv/serd/sord/
# sratom (alojamiento LV2 desactivado), QuickJS/CHOC de juce_javascript, Box2D, webview (JUCE_WEB_BROWSER=0),
# Chromium cubic_bezier (juce_animation no se enlaza).
LINKED = ["zlib", "HarfBuzz", "SheenBidi", "LunaSVG", "PlutoVG", "libpng", "jpeglib", "libwebp", "FLAC", "libogg",
          "libvorbis", "Opus", "opusfile", "libopusenc", "VST3 SDK", "pslextensions", "AudioUnitSDK"]
LICENSE_NAMES = re.compile(r"^(LICEN[CS]E|COPYING|NOTICE|COPYRIGHT)(\..*)?$|LICEN[CS]E.*\.txt$", re.I)
# Licencias que no están en un archivo propio: (archivo, primera línea de la sección, línea donde termina)
SECTIONS = {"jpeglib": ("README", "LEGAL ISSUES", "REFERENCES")}
NOTES = {"pslextensions": "Cabeceras de extensiones de PreSonus distribuidas como dominio público (sin texto de licencia)."}

HEADER = """PRISM Q — Avisos de terceros
============================

Los binarios de PRISM Q incluyen el siguiente software de terceros. Cada componente se distribuye bajo su propia
licencia, cuyo texto se reproduce más abajo. Este archivo se genera automáticamente en la compilación a partir del
inventario SPDX de JUCE y de los archivos de licencia vendorizados (tools/audit/make_third_party_licenses.py).

"""

OWN = [
    ("JUCE 9.0.7", "AGPL-3.0-only OR licencia comercial JUCE",
     "PRISM Q usa los módulos de JUCE (https://juce.com). JUCE se ofrece bajo la AGPLv3 o bajo la licencia comercial de\n"
     "JUCE 9 (que incluye un nivel gratuito \"Starter\" con límite de ingresos). La licencia bajo la que se distribuye\n"
     "PRISM Q determina cuál aplica; ver docs/LICENSING.md del repositorio. Texto: https://www.gnu.org/licenses/agpl-3.0.txt\n"
     "y https://juce.com/legal/juce-9-licence/"),
    ("musicnn (modelo MTT_vgg)", "ISC",
     "El clasificador de instrumentos usa los pesos del modelo MTT_vgg de musicnn (Jordi Pons, Xavier Serra;\n"
     "https://github.com/jordipons/musicnn), convertidos a un formato propio. Código y pesos bajo licencia ISC (texto\n"
     "más abajo). Nota: el modelo se entrenó con MagnaTagATune, cuyo audio tiene licencia CC BY-NC-SA 3.0; ver\n"
     "docs/LICENSING.md sobre el uso comercial."),
    ("librosa (matriz de filtros mel)", "ISC",
     "Los coeficientes del banco de filtros mel del analizador se exportaron con librosa (https://librosa.org),\n"
     "licencia ISC: Copyright (c) 2013--2023, librosa development team. Permission to use, copy, modify, and/or\n"
     "distribute this software for any purpose with or without fee is hereby granted, provided that the above\n"
     "copyright notice and this permission notice appear in all copies. THE SOFTWARE IS PROVIDED \"AS IS\" AND THE\n"
     "AUTHOR DISCLAIMS ALL WARRANTIES WITH REGARD TO THIS SOFTWARE."),
]


def main():
    juce, out = sys.argv[1], sys.argv[2]
    spdx = json.load(open(os.path.join(juce, "JUCE.spdx.json")))
    pkgs = {p["name"]: p for p in spdx["packages"]}
    parts = [HEADER]
    for name, lic, text in OWN:
        parts.append(f"\n{'-' * 100}\n{name} — {lic}\n{'-' * 100}\n{text}\n")
    root = os.path.dirname(os.path.abspath(__file__))
    musicnn_license = os.path.join(root, "..", "..", "third_party", "musicnn", "LICENSE.md")
    if os.path.exists(musicnn_license):
        parts.append("\n[Texto de la licencia de musicnn]\n" + open(musicnn_license, encoding="utf-8", errors="replace").read())
    missing = []
    for name in LINKED:
        p = pkgs.get(name)
        if not p:
            missing.append(name)
            continue
        m = re.search(r"Vendored at (\S+)", p.get("sourceInfo", ""))
        folder = os.path.join(juce, m.group(1).rstrip(";,")) if m else None
        texts = []
        if folder and os.path.exists(folder):
            base = folder if os.path.isdir(folder) else os.path.dirname(folder)
            # Primero los archivos de licencia de la carpeta del paquete; solo si no hay, los de sus subcarpetas
            # (así LunaSVG no se lleva la licencia de PlutoVG, que es un paquete aparte).
            top = [f for f in sorted(os.listdir(base)) if LICENSE_NAMES.search(f) and os.path.isfile(os.path.join(base, f))]
            found = [os.path.join(base, f) for f in top]
            if not found:
                for dp, dns, fs in os.walk(base):
                    dns.sort()
                    found += [os.path.join(dp, f) for f in sorted(fs) if LICENSE_NAMES.search(f)]
            for path in found[:4]:
                texts.append((os.path.relpath(path, juce), open(path, encoding="utf-8", errors="replace").read()))
        if name in SECTIONS and folder:
            fn, start, end = SECTIONS[name]
            txt = open(os.path.join(folder, fn), encoding="utf-8", errors="replace").read()
            i = txt.find("\n" + start + "\n"); j = txt.find("\n" + end + "\n", i + 1)
            if i >= 0 and j > i:
                texts.append((os.path.relpath(os.path.join(folder, fn), juce) + f" (sección {start})", txt[i:j]))
        lic = p.get("licenseConcluded") or p.get("licenseDeclared")
        parts.append(f"\n{'-' * 100}\n{name} {p.get('versionInfo', '')} — {lic}\nOrigen: {p.get('downloadLocation', '')}\n{'-' * 100}\n")
        if name in NOTES:
            parts.append(NOTES[name] + "\n")
        elif texts:
            for rel, t in texts:
                parts.append(f"[{rel}]\n{t.strip()}\n\n")
        else:
            missing.append(name)
            parts.append(f"(Licencia {lic}; el texto no está como archivo aparte en el árbol de JUCE: ver la cabecera de los "
                         f"archivos fuente vendorizados o {p.get('downloadLocation', '')})\n")
    open(out, "w", encoding="utf-8").write("".join(parts))
    print(f"{out}: {len(LINKED)} componentes de JUCE + {len(OWN)} propios; sin archivo de licencia separado: {missing or 'ninguno'}")


if __name__ == "__main__":
    main()
