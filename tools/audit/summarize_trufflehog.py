#!/usr/bin/env python3
"""Resume la salida JSON de TruffleHog SIN imprimir ningún secreto: solo detector, archivo, línea y commit.

    python3 tools/audit/summarize_trufflehog.py trufflehog.jsonl

Sale con código 1 si hay hallazgos.
"""
import json
import sys


def main():
    findings = []
    for line in open(sys.argv[1], encoding="utf-8", errors="replace"):
        line = line.strip()
        if not line.startswith("{"):
            continue
        try:
            r = json.loads(line)
        except json.JSONDecodeError:
            continue
        if "DetectorName" not in r:
            continue  # líneas de log
        git = (r.get("SourceMetadata") or {}).get("Data", {}).get("Git", {})
        findings.append((r.get("DetectorName", "?"), git.get("file", "?"), git.get("line", "?"), (git.get("commit") or "?")[:10]))
    if not findings:
        print("TruffleHog: 0 hallazgos en el historial completo.")
        return 0
    print(f"TruffleHog: {len(findings)} hallazgo(s). Valores omitidos a propósito; revisar y, si son reales, REVOCAR/ROTAR la credencial.")
    for det, f, ln, c in sorted(set(findings)):
        print(f"  - detector={det} archivo={f} línea={ln} commit={c}")
    return 1


if __name__ == "__main__":
    sys.exit(main())
