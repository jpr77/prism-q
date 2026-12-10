#!/usr/bin/env python3
"""Auditoría de los binarios distribuibles de PRISM Q (se ejecuta en la CI tras compilar).

    python3 tools/audit/audit_binaries.py <carpeta> --commit <sha> [--report informe.md]

Revisa cada archivo de la carpeta (VST3, AU, bibliotecas):
  * credenciales (tokens de GitHub, claves de Anthropic/OpenAI/AWS, claves privadas…) → FALLO
  * correos electrónicos y rutas de usuario (/home/x, /Users/x, C:\\Users\\x) → FALLO salvo las del runner
    de GitHub Actions (/home/runner, /Users/runner, D:\\a\\) y las direcciones conocidas de terceros
  * que el commit auditado esté incrustado en el binario del plugin → FALLO si no está
  * bibliotecas de las que depende (PE: tabla de importaciones; Mach-O: otool -L; ELF: readelf -d)
  * funciones de red importadas (informativo: JUCE las incluye aunque PRISM Q no las use)
Nunca imprime el valor de una credencial: solo la categoría, el archivo y el desplazamiento.
"""
import argparse
import os
import re
import struct
import subprocess
import sys

SECRETS = {
    "token de GitHub": rb"(?:ghp_|gho_|ghu_|ghs_|ghr_)[A-Za-z0-9]{30,}|github_pat_[A-Za-z0-9_]{40,}",
    "clave de Anthropic": rb"sk-ant-[A-Za-z0-9_\-]{20,}",
    "clave de OpenAI": rb"\bsk-(?:proj-)?[A-Za-z0-9]{32,}",
    "clave de AWS": rb"\bAKIA[0-9A-Z]{16}\b",
    "clave privada": rb"-----BEGIN [A-Z ]*PRIVATE KEY-----",
    "token de Slack": rb"xox[baprs]-[A-Za-z0-9-]{10,}",
    "clave de Google": rb"AIza[0-9A-Za-z_\-]{35}",
}
PERSONAL = {
    "correo": rb"[A-Za-z0-9._%+\-]{2,}@[A-Za-z0-9\-]+(?:\.[A-Za-z0-9\-]+)*\.[A-Za-z]{2,}",
    "ruta de usuario": rb"(?:/home/|/Users/)[A-Za-z0-9._\-]+|[A-Za-z]:\\\\?Users\\\\?[A-Za-z0-9._\- ]+",
}
# Rutas y direcciones que no identifican a nadie (runner de GitHub Actions, avisos de licencia de terceros)
ALLOWED = [
    rb"/home/runner", rb"/Users/runner", rb"(?i)[A-Z]:\\\\?Users\\\\?runneradmin",
    rb"/Users/Shared",  # carpeta común del sistema en macOS (JUCE: commonApplicationDataDirectory)
    # El compilador puede partir ese literal en inmediatos de 8 bytes: quedan "/Users/SH", "/Users/Share"…
    rb"(?i)^/Users/s(h(a(r(ed?)?)?)?)?$",
    rb"(?i)@(juce\.com|roli\.com|steinberg\.de|apple\.com|xiph\.org|harfbuzz\.org|example\.com|w3\.org|gnu\.org)",
    rb"(?i)@(2x|3x)\.", rb"(?i)@\d+x\.png",
]
NETWORK_IMPORTS = {"wininet.dll", "winhttp.dll", "ws2_32.dll", "wsock32.dll", "urlmon.dll", "libcurl", "CFNetwork", "libssl", "libcrypto"}


def strings_of(data, minimum=6):
    return re.finditer(rb"[\x20-\x7e]{%d,}" % minimum, data)


PE_FUNCS = {}


def mask(v):
    """Muestra la forma de la coincidencia sin revelar el dato: 'jo…(5)@g…(9).com', '/Users/ad…(8)'."""
    t = v.decode("latin1")
    m = re.match(r"(/home/|/Users/|[A-Za-z]:\\\\?Users\\\\?)(.*)", t)
    if m:
        return m.group(1) + m.group(2)[:2] + f"…({len(m.group(2))})"
    if "@" in t:
        u, d = t.split("@", 1)
        return u[:2] + f"…({len(u)})@" + d[:1] + f"…({len(d)})"
    return t[:2] + f"…({len(t)})"


def pe_imports(data):
    """DLL importadas por un PE (lectura mínima de la tabla de importaciones)."""
    try:
        pe = struct.unpack_from("<I", data, 0x3C)[0]
        if data[pe:pe + 4] != b"PE\0\0":
            return None
        coff = pe + 4
        nsec = struct.unpack_from("<H", data, coff + 2)[0]
        optsize = struct.unpack_from("<H", data, coff + 16)[0]
        opt = coff + 20
        magic = struct.unpack_from("<H", data, opt)[0]
        dd = opt + (112 if magic == 0x20B else 96)
        imp_rva = struct.unpack_from("<I", data, dd + 8)[0]
        secs = []
        for i in range(nsec):
            s = opt + optsize + i * 40
            va, vsize, raw, rawsize = struct.unpack_from("<IIII", data, s + 12)[0], struct.unpack_from("<I", data, s + 8)[0], \
                struct.unpack_from("<I", data, s + 20)[0], struct.unpack_from("<I", data, s + 16)[0]
            secs.append((va, max(vsize, rawsize), raw))

        def off(rva):
            for va, size, raw in secs:
                if va <= rva < va + size:
                    return raw + (rva - va)
            return None

        names, p = [], off(imp_rva)
        while p is not None:
            name_rva = struct.unpack_from("<I", data, p + 12)[0]
            if name_rva == 0:
                break
            o = off(name_rva)
            dll = data[o:data.index(b"\0", o)].decode("latin1")
            names.append(dll)
            # Funciones importadas (Import Lookup Table): se guardan para poder detallar las de red.
            funcs, ilt = [], off(struct.unpack_from("<I", data, p)[0] or struct.unpack_from("<I", data, p + 16)[0])
            wide = magic == 0x20B
            while ilt is not None:
                e = struct.unpack_from("<Q" if wide else "<I", data, ilt)[0]
                if e == 0:
                    break
                if e >> (63 if wide else 31):
                    funcs.append(f"#{e & 0xFFFF}")
                else:
                    h = off(e & 0x7FFFFFFF)
                    funcs.append(data[h + 2:data.index(b"\0", h + 2)].decode("latin1"))
                ilt += 8 if wide else 4
            PE_FUNCS[dll.lower()] = funcs
            p += 20
        return names
    except Exception:
        return None


def deps_of(path, data):
    if data[:2] == b"MZ":
        return pe_imports(data)
    if data[:4] in (b"\xcf\xfa\xed\xfe", b"\xca\xfe\xba\xbe", b"\xce\xfa\xed\xfe"):
        try:
            out = subprocess.run(["otool", "-L", path], capture_output=True, text=True).stdout
        except FileNotFoundError:
            return ["(otool no disponible fuera de macOS: dependencias auditadas en el job de macOS)"]
        return sorted({l.strip().split(" (")[0] for l in out.splitlines()[1:] if l.strip()})
    if data[:4] == b"\x7fELF":
        try:
            out = subprocess.run(["readelf", "-d", path], capture_output=True, text=True).stdout
        except FileNotFoundError:
            return ["(readelf no disponible)"]
        return re.findall(r"Shared library: \[(.+?)\]", out)
    return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("folder")
    ap.add_argument("--commit", required=True)
    ap.add_argument("--report")
    a = ap.parse_args()

    problems, lines, commit_found = [], [], False
    allowed = [re.compile(x) for x in ALLOWED]
    for dp, _, fs in os.walk(a.folder):
        for f in sorted(fs):
            path = os.path.join(dp, f)
            rel = os.path.relpath(path, a.folder)
            data = open(path, "rb").read()
            if a.commit.encode() in data:
                commit_found = True
            for cat, rx in SECRETS.items():
                for m in re.finditer(rx, data):
                    problems.append(f"{cat} en {rel} (desplazamiento {m.start()})")  # nunca el valor
            # Los textos de licencia de terceros citan, como exige su licencia, el nombre y correo de sus autores.
            attribution = f.upper().startswith(("THIRD-PARTY-LICENSES", "LICENSE", "LEEME"))
            for cat, rx in ({} if attribution else PERSONAL).items():
                found = set()
                for m in re.finditer(rx, data):
                    v = m.group(0)
                    if any(r.search(v) for r in allowed):
                        continue
                    found.add((m.start(), mask(v)))
                if found:
                    shown = ", ".join(sorted({x for _, x in found})[:5])
                    problems.append(f"{cat}: {len(found)} coincidencias en {rel} ({shown})")
            PE_FUNCS.clear()
            deps = deps_of(path, data)
            if deps is not None:
                net = [d for d in deps if any(n.lower() in d.lower() for n in NETWORK_IMPORTS)]
                lines.append(f"- `{rel}` ({len(data)} bytes): depende de {', '.join(deps) if deps else '—'}"
                             + (f" — **importa funciones de red:** {', '.join(net)}" if net else ""))
                launch = sorted({fn for fl in PE_FUNCS.values() for fn in fl
                                 if fn in ("CreateProcessA", "CreateProcessW", "ShellExecuteA", "ShellExecuteW",
                                           "ShellExecuteExA", "ShellExecuteExW", "WinExec")}) if data[:2] == b"MZ" else []
                if launch:
                    lines.append(f"  - funciones capaces de lanzar procesos (importadas por el framework): {', '.join(launch)}")
                for d in net:
                    fn = PE_FUNCS.get(d.lower())
                    if fn:
                        lines.append(f"  - {d}: {', '.join(sorted(fn))}")
            runner_paths = sum(1 for _ in re.finditer(rb"/home/runner|/Users/runner|[A-Z]:\\\\a\\\\", data))
            if runner_paths and deps is not None:
                lines.append(f"  - rutas del runner de CI incrustadas: {runner_paths} (no identifican a nadie)")
    if not commit_found:
        problems.append(f"el commit {a.commit[:12]} no está incrustado en ningún binario: el artefacto no se puede atribuir")

    out = ["# Auditoría de binarios", "", f"Commit esperado: `{a.commit}` — incrustado: {'sí' if commit_found else 'NO'}", "",
           "## Dependencias", ""] + lines + ["", "## Problemas", ""] + ([f"- {p}" for p in problems] or ["- Ninguno"])
    text = "\n".join(out) + "\n"
    print(text)
    if a.report:
        open(a.report, "w").write(text)
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
