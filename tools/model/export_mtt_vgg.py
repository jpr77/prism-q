#!/usr/bin/env python3
"""Exporta el modelo musicnn MTT_vgg (ISC, MTG-UPF) al formato binario de PRISM Q (.pqnn)
y genera vectores de referencia (TensorFlow + librosa) para las pruebas de paridad en C++.

Uso (desde la raíz del proyecto, con third_party/.venv activado):
    python tools/model/export_mtt_vgg.py

Salidas:
    resources/models/mtt_vgg.pqnn   pesos + banco de filtros mel + etiquetas
    tests/data/mtt_vgg_ref.pqnn     audio de prueba, log-mel de librosa, salidas de TF
"""
import os
import struct
import sys

os.environ.setdefault("TF_CPP_MIN_LOG_LEVEL", "3")
import librosa  # noqa: E402
import numpy as np  # noqa: E402
import tensorflow as tf  # noqa: E402

sys.path.insert(0, "third_party/musicnn")
import configuration as cfg  # noqa: E402

CKPT = "third_party/musicnn/MTT_vgg/"
N_FRAMES = 187
BN_EPS = 1e-3  # valor por defecto de tf.compat.v1.layers.batch_normalization


def write_pqnn(path, tensors, labels):
    """Formato: 'PQNN' u32 versión, u32 nTensores, [u32 lenNombre, nombre, u32 ndim, u32 dims..., f32 datos],
    u32 nEtiquetas, [u32 len, utf8]."""
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(b"PQNN")
        f.write(struct.pack("<II", 1, len(tensors)))
        for name, arr in tensors:
            arr = np.ascontiguousarray(arr, dtype="<f4")
            nb = name.encode()
            f.write(struct.pack("<I", len(nb)))
            f.write(nb)
            f.write(struct.pack("<I", arr.ndim))
            f.write(struct.pack("<%dI" % arr.ndim, *arr.shape))
            f.write(arr.tobytes())
        f.write(struct.pack("<I", len(labels)))
        for lab in labels:
            lb = lab.encode()
            f.write(struct.pack("<I", len(lb)))
            f.write(lb)


def vgg(x, num_filters=128, num_classes=50):
    """Copia fiel de musicnn.models.vgg en modo inferencia (is_training=False)."""
    L = tf.compat.v1.layers
    h = L.batch_normalization(tf.expand_dims(x, 3), training=False)
    pools = [([4, 1], [2, 2]), ([2, 2], [2, 2]), ([2, 2], [2, 2]), ([2, 2], [2, 2]), ([4, 4], [4, 4])]
    for i, (ps, st) in enumerate(pools):
        h = L.conv2d(h, num_filters, [3, 3], padding="same", activation=tf.nn.relu, name="%dCNN" % (i + 1))
        h = L.batch_normalization(h, training=False)
        h = L.max_pooling2d(h, pool_size=ps, strides=st)
    pool5 = h
    logits = L.dense(L.flatten(h), units=num_classes, activation=None)
    return logits, pool5


def logmel(audio16k):
    mel = librosa.feature.melspectrogram(y=audio16k, sr=cfg.SR, hop_length=cfg.FFT_HOP, n_fft=cfg.FFT_SIZE,
                                         n_mels=cfg.N_MELS, pad_mode="reflect").T
    # musicnn original multiplica en float16 y desborda a inf con señales fuertes; aquí en float32.
    return np.log10(10000 * mel.astype(np.float16).astype(np.float32) + 1).astype(np.float32)


def test_signals():
    sr = cfg.SR
    t = np.arange(int(3.3 * sr)) / sr
    rng = np.random.default_rng(1)
    # 1) tono armónico con vibrato + ruido suave
    f0 = 220 * (1 + 0.01 * np.sin(2 * np.pi * 5 * t))
    ph = 2 * np.pi * np.cumsum(f0) / sr
    tone = sum((0.5 / k) * np.sin(k * ph) for k in range(1, 12)) + 0.01 * rng.standard_normal(t.size)
    # 2) patrón percusivo: clics graves + ráfagas de ruido
    drums = np.zeros_like(t)
    for start in np.arange(0, 3.3, 0.25):
        n0 = int(start * sr)
        n = np.arange(min(4000, t.size - n0))
        drums[n0:n0 + n.size] += np.sin(2 * np.pi * 60 * n / sr) * np.exp(-n / 900)
        if int(start / 0.25) % 2:
            drums[n0:n0 + n.size] += 0.4 * rng.standard_normal(n.size) * np.exp(-n / 400)
    return [("tone", (0.3 * tone).astype(np.float32)), ("drums", (0.5 * drums).astype(np.float32))]


def main():
    reader = tf.compat.v1.train.NewCheckpointReader(CKPT)
    get = reader.get_tensor

    tensors = []
    # BN de entrada (1 canal) y BN tras cada convolución, plegadas a escala/desplazamiento
    def bn(prefix):
        g, b, m, v = (get(prefix + "/" + k) for k in ("gamma", "beta", "moving_mean", "moving_variance"))
        scale = g / np.sqrt(v + BN_EPS)
        return scale, b - m * scale

    s, o = bn("batch_normalization")
    tensors += [("bn0.scale", s), ("bn0.shift", o)]
    for i in range(1, 6):
        tensors += [("conv%d.kernel" % i, get("%dCNN/kernel" % i)),  # [3,3,in,out]
                    ("conv%d.bias" % i, get("%dCNN/bias" % i))]
        s, o = bn("batch_normalization_%d" % i)
        tensors += [("bn%d.scale" % i, s), ("bn%d.shift" % i, o)]
    tensors += [("dense.kernel", get("dense/kernel")), ("dense.bias", get("dense/bias"))]
    mel_basis = librosa.filters.mel(sr=cfg.SR, n_fft=cfg.FFT_SIZE, n_mels=cfg.N_MELS)  # [96, 257]
    tensors += [("mel.basis", mel_basis)]
    write_pqnn("resources/models/mtt_vgg.pqnn", tensors, cfg.MTT_LABELS)
    print("resources/models/mtt_vgg.pqnn escrito")

    # ---- Referencias con el grafo original de TensorFlow
    tf.compat.v1.disable_eager_execution()
    x = tf.compat.v1.placeholder(tf.float32, [None, N_FRAMES, cfg.N_MELS])
    logits, pool5 = vgg(x)
    probs = tf.nn.sigmoid(logits)
    sess = tf.compat.v1.Session()
    tf.compat.v1.train.Saver().restore(sess, CKPT)

    ref = []
    for name, audio in test_signals():
        mel = logmel(audio)[:N_FRAMES]
        p, p5 = sess.run([probs, pool5], feed_dict={x: mel[None]})
        ref += [(name + ".audio16k", audio), (name + ".logmel", mel), (name + ".probs", p[0]), (name + ".pool5", p5[0])]
        top = np.argsort(-p[0])[:5]
        print(name, [(cfg.MTT_LABELS[i], round(float(p[0][i]), 3)) for i in top])
    write_pqnn("tests/data/mtt_vgg_ref.pqnn", ref, [])
    print("tests/data/mtt_vgg_ref.pqnn escrito")


if __name__ == "__main__":
    main()
