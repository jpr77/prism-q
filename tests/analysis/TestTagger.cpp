// Paridad del etiquetador C++ con TensorFlow/librosa (vectores generados por export_mtt_vgg.py).
#include <chrono>

#include "../core/TestFramework.h"
#include "analysis/VggTagger.h"

using namespace prism::analysis;

namespace
{
const PqnnFile& model()
{
    static PqnnFile f = [] { PqnnFile p; auto b = readFileBytes (PRISM_MODEL_PATH); p.parse (b.data(), b.size()); return p; }();
    return f;
}
const PqnnFile& refs()
{
    static PqnnFile f = [] { PqnnFile p; auto b = readFileBytes (PRISM_TEST_DATA_DIR "/mtt_vgg_ref.pqnn"); p.parse (b.data(), b.size()); return p; }();
    return f;
}
} // namespace

TEST (Tagger_HalfRounding)
{
    CHECK (roundToHalf (1.0f) == 1.0f);
    CHECK (roundToHalf (0.1f) == 0.0999755859375f);     // valor half más cercano a 0.1
    CHECK (roundToHalf (65504.0f) == 65504.0f);
    CHECK (std::isinf (roundToHalf (70000.0f)));
    CHECK (roundToHalf (1.0e-6f) == 1.013278961181640625e-06f); // subnormal de half
}

TEST (Tagger_LogMelMatchesLibrosa)
{
    VggTagger t;
    CHECK (t.load (model()));
    double worst = 0.0;
    for (const char* name : { "tone", "drums" })
    {
        const auto* audio = refs().find (std::string (name) + ".audio16k");
        const auto* ref = refs().find (std::string (name) + ".logmel");
        CHECK (audio && ref);
        if (! audio || ! ref) return;
        auto mel = t.logMel (audio->data);
        for (int f = 0; f < VggTagger::kPatchFrames; ++f)
            for (int m = 0; m < VggTagger::kMels; ++m)
                worst = std::max (worst, (double) std::abs (mel[(size_t) f][(size_t) m] - ref->data[(size_t) f * VggTagger::kMels + m]));
    }
    prismtest::metric ("Log-mel C++ vs. librosa: diferencia máxima", worst, "");
    // El redondeo a float16 puede cambiar un cuanto cuando librosa (float32) y C++ (double) difieren en el último bit.
    CHECK_LT (worst, 2e-3);
}

TEST (Tagger_NetworkMatchesTensorFlow)
{
    VggTagger t;
    CHECK (t.load (model()));
    double worstProb = 0.0, worstPool = 0.0, ms = 0.0;
    for (const char* name : { "tone", "drums" })
    {
        const auto* mel = refs().find (std::string (name) + ".logmel");
        const auto* probs = refs().find (std::string (name) + ".probs");
        const auto* pool5 = refs().find (std::string (name) + ".pool5");
        std::vector<std::array<float, VggTagger::kMels>> patch (VggTagger::kPatchFrames);
        for (int f = 0; f < VggTagger::kPatchFrames; ++f)
            for (int m = 0; m < VggTagger::kMels; ++m)
                patch[(size_t) f][(size_t) m] = mel->data[(size_t) f * VggTagger::kMels + m];
        std::vector<float> p5;
        const auto t0 = std::chrono::steady_clock::now();
        const auto p = t.predictPatch (patch.data(), &p5);
        ms += std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
        for (int i = 0; i < VggTagger::kNumTags; ++i)
            worstProb = std::max (worstProb, (double) std::abs (p[(size_t) i] - probs->data[(size_t) i]));
        for (size_t i = 0; i < p5.size(); ++i)
            worstPool = std::max (worstPool, (double) std::abs (p5[i] - pool5->data[i]));
        CHECK (p5.size() == pool5->size());
    }
    prismtest::metric ("Red C++ vs. TensorFlow: diferencia máx. en probabilidades", worstProb, "");
    prismtest::metric ("Red C++ vs. TensorFlow: diferencia máx. en pool5", worstPool, "");
    prismtest::metric ("Tiempo de inferencia por parche de 3 s", ms / 2.0, "ms");
    CHECK_LT (worstProb, 1e-4);
    CHECK_LT (worstPool, 1e-3);
}
