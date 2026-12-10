// PRISM Q — Etiquetador musical preentrenado: musicnn MTT_vgg (ISC, MTG-UPF), inferencia nativa en C++.
//
// Front-end idéntico al de entrenamiento: audio mono 16 kHz, STFT 512/256 (Hann periódica, centrada con
// reflexión), espectro de potencia, 96 bandas mel (matriz exportada de librosa), redondeo a float16 y
// log10(10000·x + 1). Red: BN → 5×[conv 3×3 (128) → ReLU → BN → max-pool] → dense(50) → sigmoide.
// Paridad verificada contra TensorFlow en tests/analysis (vectores de tests/data).
#pragma once

#include <array>
#include <string>
#include <vector>

#include "Pqnn.h"

namespace prism::analysis
{
class VggTagger
{
public:
    static constexpr int kSampleRate = 16000;
    static constexpr int kFftSize = 512;
    static constexpr int kHop = 256;
    static constexpr int kMels = 96;
    static constexpr int kPatchFrames = 187; // 3 s
    static constexpr int kNumTags = 50;

    /** Carga pesos desde un .pqnn en memoria. */
    bool load (const PqnnFile& file);
    bool isLoaded() const noexcept { return loaded; }
    const std::vector<std::string>& getLabels() const noexcept { return labels; }

    /** Log-mel [frames][96] de audio mono a 16 kHz. */
    std::vector<std::array<float, kMels>> logMel (const std::vector<float>& audio16k) const;

    /** Probabilidades (sigmoide) para un parche de exactamente 187 frames. pool5 opcional (256 valores). */
    std::array<float, kNumTags> predictPatch (const std::array<float, kMels>* patch, std::vector<float>* pool5 = nullptr) const;

    /** Promedio de etiquetas sobre todos los parches no silenciosos del audio. Devuelve nº de parches usados. */
    int predict (const std::vector<float>& audio16k, std::array<float, kNumTags>& meanProbs) const;

private:
    struct Conv
    {
        int in = 0, out = 0;
        std::vector<float> w; // disposición TensorFlow [ky][kx][in][out]
        std::vector<float> bias, bnScale, bnShift;
    };

    bool loaded = false;
    float bn0Scale = 1.0f, bn0Shift = 0.0f;
    std::array<Conv, 5> convs;
    std::vector<float> denseW, denseB; // [256][50], [50]
    std::vector<float> melBasis;       // [96][257]
    std::vector<std::string> labels;
};

/** Redondeo a half precision (IEEE 754 binary16, round-to-nearest-even), devuelto como float. */
float roundToHalf (float x) noexcept;

} // namespace prism::analysis
