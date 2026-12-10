#!/usr/bin/env python3
"""Validación independiente del diseño de filtros de PRISM Q con SciPy.

Construye cada prototipo analógico, aplica la transformada bilineal con pre-warping
(scipy.signal.bilinear_zpk) y compara magnitud y fase con el volcado del motor C++
(prism_dump_response). Uso:

    ./build/prism_dump_response > /tmp/resp.csv
    python3 tools/validation/validate_filters.py /tmp/resp.csv
"""
import sys

import numpy as np
from scipy import signal

BELL, LOWSHELF, HIGHSHELF, LOWCUT, HIGHCUT, NOTCH, BANDPASS = range(7)
SLOPE_ORDER = [1, 2, 3, 4, 6, 8, 12, 16]


def analog_prototype(t, gain_db, q, order):
    """Numerador/denominador en s normalizada (wc = 1), potencias descendentes."""
    A = 10 ** (gain_db / 40)
    sA = np.sqrt(A)
    if t == BELL:
        return [1, A / q, 1], [1, 1 / (A * q), 1]
    if t == LOWSHELF:
        return [A, A * sA / q, A * A], [A, sA / q, 1]
    if t == HIGHSHELF:
        return [A * A, A * sA / q, A], [1, sA / q, A]
    if t == NOTCH:
        return [1, 0, 1], [1, 1 / q, 1]
    if t == BANDPASS:
        return [1 / q, 0], [1, 1 / q, 1]
    btype = "highpass" if t == LOWCUT else "lowpass"
    if order == 2:  # resonancia controlada por Q
        return ([1, 0, 0] if btype == "highpass" else [1]), [1, 1 / q, 1]
    return signal.butter(order, 1.0, btype=btype, analog=True, output="zpk")


def main(path):
    data = np.genfromtxt(path, delimiter=",", names=True)
    worst_mag = worst_phase = 0.0
    checked = 0
    for case in np.unique(data["case"]):
        rows = data[data["case"] == case]
        t, fs, f0, g, q, slope = (int(rows["type"][0]), rows["fs"][0], rows["f0"][0],
                                  rows["gain"][0], rows["q"][0], int(rows["slope"][0]))
        order = SLOPE_ORDER[slope]
        if t in (LOWCUT, HIGHCUT) and order > 2 and abs(q - 0.7071067811865476) > 1e-9:
            continue  # la resonancia de órdenes altos es una extensión propia, no un prototipo estándar
        if t not in (BELL, LOWSHELF, HIGHSHELF):
            g = 0.0
        wc = 2 * fs * np.tan(np.pi * min(f0, 0.499 * fs) / fs)  # pre-warping
        proto = analog_prototype(t, g, q, order)
        z, p, k = proto if len(proto) == 3 else signal.tf2zpk(*proto)
        # Desnormalizar s -> s/wc en forma zpk (bien condicionada para órdenes altos)
        z, p = np.asarray(z) * wc, np.asarray(p) * wc
        k = k * wc ** (len(p) - len(z))
        zd, pd, kd = signal.bilinear_zpk(z, p, k, fs)
        _, h = signal.freqz_zpk(zd, pd, kd, worN=rows["f"], fs=fs)
        mag = 20 * np.log10(np.abs(h))
        valid = mag > -100
        if not valid.any():
            continue
        dm = np.abs(mag - rows["mag_db"])[valid]
        dp = np.abs(np.angle(h * np.exp(-1j * rows["phase_rad"])))[valid]
        worst_mag = max(worst_mag, dm.max())
        worst_phase = max(worst_phase, dp.max())
        checked += 1
    print(f"Casos comparados con SciPy: {checked}")
    print(f"Error máximo de magnitud: {worst_mag:.3e} dB")
    print(f"Error máximo de fase:     {worst_phase:.3e} rad")
    ok = worst_mag < 1e-5 and worst_phase < 1e-5
    print("RESULTADO:", "OK" if ok else "FALLO")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1] if len(sys.argv) > 1 else "/dev/stdin"))
