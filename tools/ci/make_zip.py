#!/usr/bin/env python3
"""Empaqueta carpetas/archivos en un .zip determinista y sin metadatos personales.

    python3 tools/ci/make_zip.py salida.zip <ruta> [<ruta> ...]

Cada ruta se guarda con su nombre base como raíz dentro del zip. Todas las entradas llevan la misma fecha fija
(la del commit si SOURCE_DATE_EPOCH está definida), orden alfabético, permisos normalizados (755 ejecutables /
644 resto) y ningún campo de usuario/grupo, ruta absoluta ni atributo extendido.
"""
import os
import stat
import sys
import time
import zipfile


def entries(path):
    base = os.path.dirname(os.path.abspath(path))
    if os.path.isfile(path):
        yield os.path.abspath(path), os.path.relpath(os.path.abspath(path), base)
        return
    for dp, dns, fns in os.walk(path):
        dns.sort()
        for f in sorted(fns):
            full = os.path.join(dp, f)
            if os.path.islink(full):
                raise SystemExit(f"enlace simbólico no soportado en {full}")
            yield full, os.path.relpath(full, base)


def main():
    out, paths = sys.argv[1], sys.argv[2:]
    epoch = int(os.environ.get("SOURCE_DATE_EPOCH", "315532800"))  # 1980-01-01 si no hay fecha de commit
    dt = time.gmtime(max(epoch, 315532800))[:6]
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as z:
        for p in paths:
            for full, rel in entries(p):
                arc = rel.replace(os.sep, "/")
                info = zipfile.ZipInfo(arc, date_time=dt)
                mode = os.stat(full).st_mode
                execbit = bool(mode & stat.S_IXUSR) or arc.endswith((".so", ".dll", ".vst3", ".exe"))
                info.external_attr = ((0o100755 if execbit else 0o100644) & 0xFFFF) << 16
                info.create_system = 3  # Unix: los permisos se respetan al descomprimir
                info.compress_type = zipfile.ZIP_DEFLATED
                with open(full, "rb") as fh:
                    z.writestr(info, fh.read())
    print(f"{out}: {sum(1 for p in paths for _ in entries(p))} archivos")


if __name__ == "__main__":
    main()
