// PRISM Q — Remuestreo offline de alta calidad (sinc con ventana de Kaiser, tabla interpolada).
#pragma once

#include <vector>

namespace prism::analysis
{
/** Remuestrea x de fsIn a fsOut. Paso de banda plano hasta ~0.45·min(fsIn, fsOut), rechazo > 90 dB. */
std::vector<float> resample (const std::vector<float>& x, double fsIn, double fsOut);
} // namespace prism::analysis
