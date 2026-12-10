#include "SpectralAnalysis.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <numeric>

#include "core/Fft.h"

namespace prism::analysis
{
namespace
{
    constexpr double kPi = 3.14159265358979323846;
    constexpr double kTiny = 1e-20;

    double db (double p) { return 10.0 * std::log10 (std::max (p, kTiny)); }

    double percentile (std::vector<double> v, double p)
    {
        if (v.empty()) return 0.0;
        const auto k = (size_t) std::llround (p * (double) (v.size() - 1));
        std::nth_element (v.begin(), v.begin() + (long) k, v.end());
        return v[k];
    }

    std::vector<double> hann (int n)
    {
        std::vector<double> w ((size_t) n);
        for (int i = 0; i < n; ++i)
            w[(size_t) i] = 0.5 - 0.5 * std::cos (2.0 * kPi * i / n);
        return w;
    }

    /** STFT de potencia normalizada (seno de amplitud A en un bin → A²). Llama fn(frameIndex, startSample, P). */
    template <typename Fn>
    void stft (const std::vector<float>& x, int N, int hop, Fn&& fn, const std::vector<float>* x2 = nullptr,
               std::vector<std::complex<double>>* spec2 = nullptr)
    {
        if ((int) x.size() < N) return;
        const auto w = hann (N);
        const double sumW = std::accumulate (w.begin(), w.end(), 0.0);
        const double norm = (2.0 / sumW) * (2.0 / sumW);
        std::vector<std::complex<double>> buf ((size_t) N), buf2;
        std::vector<double> P ((size_t) N / 2 + 1);
        if (x2 != nullptr) buf2.resize ((size_t) N);
        int frame = 0;
        for (size_t s = 0; s + (size_t) N <= x.size(); s += (size_t) hop, ++frame)
        {
            for (int i = 0; i < N; ++i)
                buf[(size_t) i] = x[s + (size_t) i] * w[(size_t) i];
            prism::fft (buf, false);
            for (int k = 0; k <= N / 2; ++k)
                P[(size_t) k] = std::norm (buf[(size_t) k]) * norm;
            if (x2 != nullptr && spec2 != nullptr)
            {
                for (int i = 0; i < N; ++i)
                    buf2[(size_t) i] = (*x2)[s + (size_t) i] * w[(size_t) i];
                prism::fft (buf2, false);
                spec2->assign (buf2.begin(), buf2.begin() + N / 2 + 1);
                for (auto& c : *spec2) c *= std::sqrt (norm);
            }
            fn (frame, s, P, buf, std::sqrt (norm));
        }
    }

    double frameRmsDb (const std::vector<float>& x, size_t s, size_t n)
    {
        double e = 0.0;
        const size_t end = std::min (x.size(), s + n);
        for (size_t i = s; i < end; ++i) e += (double) x[i] * x[i];
        return db (e / (double) std::max<size_t> (1, end - s)) + 3.0103; // re seno a 0 dBFS
    }
} // namespace

LogGrid LogGrid::make (double fs)
{
    LogGrid g;
    const double hi = std::min (20000.0, 0.45 * fs);
    for (double f = 20.0; f <= hi; f *= std::pow (2.0, 1.0 / 24.0))
        g.freqs.push_back (f);
    return g;
}

SpectralProfile analyzeSpectrum (const std::vector<float>& left, const std::vector<float>& right, double fs)
{
    SpectralProfile r;
    r.grid = LogGrid::make (fs);
    const size_t G = r.grid.freqs.size();
    r.stereo = ! right.empty() && right.size() == left.size();
    std::vector<float> mono (left.size());
    for (size_t i = 0; i < left.size(); ++i)
        mono[i] = r.stereo ? 0.5f * (left[i] + right[i]) : left[i];
    if (mono.size() < (size_t) (0.5 * fs))
        return r;

    // ---------- Compuerta de actividad (frames de 50 ms)
    const auto fr50 = (size_t) (0.05 * fs);
    std::vector<double> rms50;
    for (size_t s = 0; s + fr50 <= mono.size(); s += fr50)
        rms50.push_back (frameRmsDb (mono, s, fr50));
    const double loudest = rms50.empty() ? -144.0 : *std::max_element (rms50.begin(), rms50.end());
    const double gate = std::max (-70.0, loudest - 45.0);
    auto isActive = [&] (size_t start, size_t len) { return frameRmsDb (mono, start, len) > gate; };

    // ---------- Dinámica y ruido
    {
        std::vector<double> active, pauseNoise;
        for (double v : rms50)
        {
            if (v > gate) active.push_back (v);
            else if (v > -140.0) pauseNoise.push_back (v); // pausa con señal: ruido de fondo medible
        }
        r.activeSeconds = 0.05 * (double) active.size();
        size_t firstA = rms50.size(), lastA = 0;
        for (size_t k = 0; k < rms50.size(); ++k)
            if (rms50[k] > gate) { firstA = std::min (firstA, k); lastA = k; }
        r.activeSpanSeconds = firstA <= lastA ? 0.05 * (double) (lastA - firstA + 1) : 0.0;
        double peak = 0.0, sumSq = 0.0;
        size_t n = 0;
        for (size_t i = 0; i < left.size(); ++i)
        {
            peak = std::max (peak, (double) std::abs (left[i]));
            if (r.stereo) peak = std::max (peak, (double) std::abs (right[i]));
        }
        for (size_t s = 0, k = 0; s + fr50 <= mono.size(); s += fr50, ++k)
            if (rms50[k] > gate)
                for (size_t i = s; i < s + fr50; ++i) { sumSq += (double) mono[i] * mono[i]; ++n; }
        r.peakDbfs = 20.0 * std::log10 (std::max (peak, 1e-10));
        r.truePeakApproxDbfs = r.peakDbfs;
        r.rmsDbfs = n > 0 ? db (sumSq / (double) n) : -144.0;
        r.crestDb = r.peakDbfs - r.rmsDbfs;
        r.dynamicRangeDb = active.size() > 2 ? percentile (active, 0.95) - percentile (active, 0.10) : 0.0;
        // Fase 5: el ruido se mide solo en las pausas reales (≥ 0,5 s por debajo de la compuerta y no en silencio
        // digital). Antes se tomaba el percentil 10 de todos los frames no silenciosos: con pausas en silencio
        // digital (pistas editadas o con puerta) ese percentil caía en la propia señal y daba un "ruido" falso.
        r.noiseFloorDbfs = pauseNoise.size() >= 10 ? percentile (pauseNoise, 0.5) - 3.0103 : -144.0; // de vuelta a RMS dBFS
    }

    // ---------- Espectro de largo plazo multirresolución
    const int nLow = nextPowerOfTwo ((int) (fs * 0.34));
    const int nMid = nextPowerOfTwo ((int) (fs * 0.085));
    const int nHigh = nextPowerOfTwo ((int) (fs * 0.021));
    std::vector<std::vector<float>> perPoint (G); // dB por frame activo
    std::vector<double> sumPow (G, 0.0);
    std::vector<int> countPow (G, 0);

    auto accumulate = [&] (int N, double fLo, double fHi)
    {
        const double binHz = fs / N;
        stft (mono, N, N / 4, [&] (int, size_t start, const std::vector<double>& P, auto&, double)
        {
            if (! isActive (start, (size_t) N)) return;
            for (size_t g = 0; g < G; ++g)
            {
                const double f = r.grid.freqs[g];
                if (f < fLo || f >= fHi) continue;
                const double lo = f * std::pow (2.0, -1.0 / 48.0), hi = f * std::pow (2.0, 1.0 / 48.0);
                const int k0 = (int) std::ceil (lo / binHz), k1 = (int) std::floor (hi / binHz);
                double p = 0.0;
                if (k1 >= k0)
                {
                    for (int k = k0; k <= std::min (k1, N / 2); ++k) p += P[(size_t) k];
                    p /= 1.5; // ancho de banda equivalente de ruido de Hann
                }
                else
                {
                    // Banda más estrecha que un bin: densidad interpolada × ancho de banda (calibrado para ruido)
                    const double kf = f / binHz;
                    const int k = std::min ((int) kf, N / 2 - 1);
                    p = (P[(size_t) k] + (kf - k) * (P[(size_t) k + 1] - P[(size_t) k])) / 1.5 * ((hi - lo) / binHz);
                }
                perPoint[g].push_back ((float) db (p));
                sumPow[g] += p;
                ++countPow[g];
            }
        });
    };
    accumulate (nLow, 0.0, 300.0);
    accumulate (nMid, 300.0, 3000.0);
    accumulate (nHigh, 3000.0, 1e9);

    r.meanDb.assign (G, -144.0f);
    r.medianDb = r.p90Db = r.p10Db = r.meanDb;
    for (size_t g = 0; g < G; ++g)
    {
        if (countPow[g] == 0) continue;
        r.meanDb[g] = (float) db (sumPow[g] / countPow[g]);
        std::vector<double> v (perPoint[g].begin(), perPoint[g].end());
        r.medianDb[g] = (float) percentile (v, 0.5);
        r.p90Db[g] = (float) percentile (v, 0.9);
        r.p10Db[g] = (float) percentile (v, 0.1);
    }

    // Suavizado a 1/3 de octava (±4 puntos de 1/24) en potencia
    r.smoothDb.assign (G, -144.0f);
    for (size_t g = 0; g < G; ++g)
    {
        double acc = 0.0;
        int c = 0;
        for (int d = -4; d <= 4; ++d)
        {
            const long k = (long) g + d;
            if (k < 0 || k >= (long) G) continue;
            acc += std::pow (10.0, r.meanDb[(size_t) k] / 10.0);
            ++c;
        }
        r.smoothDb[g] = (float) db (acc / c);
    }

    // Energía por zonas
    {
        double total = 0.0;
        BandEnergy b;
        double low150 = 0, high5k = 0;
        for (size_t g = 0; g < G; ++g)
        {
            const double f = r.grid.freqs[g];
            const double p = std::pow (10.0, r.meanDb[g] / 10.0);
            total += p;
            if (f < 60) b.sub += p;
            else if (f < 250) b.bass += p;
            else if (f < 500) b.lowMid += p;
            else if (f < 2000) b.mid += p;
            else if (f < 4000) b.upperMid += p;
            else if (f < 6000) b.presence += p;
            else b.brilliance += p;
            if (f < 150) low150 += p;
            if (f > 5000) high5k += p;
        }
        if (total > 0)
        {
            for (double* v : { &b.sub, &b.bass, &b.lowMid, &b.mid, &b.upperMid, &b.presence, &b.brilliance })
                *v /= total;
            r.lowEnergyRatio = low150 / total;
            r.highEnergyRatio = high5k / total;
        }
        r.bands = b;
    }

    // Inclinación global (Theil–Sen sobre 50 Hz–12 kHz) y desviaciones LOCALES por zona.
    // No se compara con un espectro plano ni con una recta: cada zona se compara con la forma amplia
    // del propio espectro (mediana en ±1 octava), y solo dentro del ancho de banda activo de la señal
    // (hasta 45 dB por debajo de su máximo). Así se detectan bultos y huecos de ~1/2–1 octava —lo que
    // corrige una campana— sin penalizar la forma natural del instrumento (p. ej. una trompeta sin graves).
    {
        std::vector<double> X, Y;
        for (size_t g = 0; g < G; g += 2)
            if (r.grid.freqs[g] >= 50 && r.grid.freqs[g] <= std::min (12000.0, 0.4 * fs) && r.smoothDb[g] > -140)
            {
                X.push_back (std::log2 (r.grid.freqs[g] / 1000.0));
                Y.push_back (r.smoothDb[g]);
            }
        if (X.size() > 6)
        {
            std::vector<double> slopes;
            for (size_t i = 0; i < X.size(); ++i)
                for (size_t j = i + 1; j < X.size(); ++j)
                    if (X[j] - X[i] > 0.25) slopes.push_back ((Y[j] - Y[i]) / (X[j] - X[i]));
            r.tiltDbPerOct = percentile (slopes, 0.5);
        }

        const double top = *std::max_element (r.smoothDb.begin(), r.smoothDb.end());
        auto activeAt = [&] (size_t g) { return r.smoothDb[g] > top - 45.0; };
        // Desviación local por punto: frente a la mediana de ±1 oct (para gráficos y resonancias amplias)
        r.localDevDb.assign (G, 0.0f);
        std::vector<double> win;
        for (size_t g = 0; g < G; ++g)
        {
            if (! activeAt (g)) continue;
            win.clear();
            for (long d = -24; d <= 24; ++d)
            {
                const long k = (long) g + d;
                if (k >= 0 && k < (long) G && activeAt ((size_t) k)) win.push_back (r.smoothDb[(size_t) k]);
            }
            r.localDevDb[g] = (float) (r.smoothDb[g] - percentile (win, 0.5));
        }
        // Zona frente a su entorno: nivel medio de la zona menos la mediana de las bandas vecinas
        // (±1,5 oct alrededor, excluyendo la zona y ±1/4 oct de margen). Solo si la zona está activa.
        auto zoneDev = [&] (double lo, double hi)
        {
            double acc = 0; int c = 0, total = 0;
            std::vector<double> around;
            for (size_t g = 0; g < G; ++g)
            {
                const double f = r.grid.freqs[g];
                if (f >= lo && f < hi)
                {
                    ++total;
                    if (activeAt (g)) { acc += r.smoothDb[g]; ++c; }
                }
                else if (activeAt (g) && f >= lo / std::pow (2.0, 1.5) && f < hi * std::pow (2.0, 1.5)
                         && (f < lo / std::pow (2.0, 0.25) || f >= hi * std::pow (2.0, 0.25)))
                    around.push_back (r.smoothDb[g]);
            }
            if (c < std::max (3, total / 2) || around.size() < 6) return 0.0;
            return acc / c - percentile (around, 0.5);
        };
        r.devBass = zoneDev (60, 250);
        r.devLowMid = zoneDev (250, 800);
        r.devMid = zoneDev (800, 2000);
        r.devPresence = zoneDev (2000, 5000);
        r.devSibilance = zoneDev (5000, 10000);
        r.devAir = zoneDev (10000, 16000);
    }

    // ---------- Descriptores por frame (resolución media) + estéreo por octava + sibilancia
    {
        std::vector<double> centroids, rolloffs, flats, spreads, sibil;
        r.octaveCenters = { 63, 125, 250, 500, 1000, 2000, 4000, 8000, 16000 };
        std::vector<double> octM (r.octaveCenters.size(), 0.0), octS (r.octaveCenters.size(), 0.0);
        std::vector<std::complex<double>> specR;
        const double binHz = fs / nMid;
        stft (mono, nMid, nMid / 4, [&] (int, size_t start, const std::vector<double>& P, auto&, double)
        {
            if (! isActive (start, (size_t) nMid)) return;
            double tot = 0, wsum = 0, hf = 0;
            for (int k = 1; k <= nMid / 2; ++k)
            {
                const double f = k * binHz;
                if (f < 20 || f > 20000) continue;
                tot += P[(size_t) k];
                wsum += P[(size_t) k] * f;
                if (f >= 5000 && f <= 10000) hf += P[(size_t) k];
            }
            if (tot <= 0) return;
            const double c = wsum / tot;
            centroids.push_back (c);
            double spread = 0, cum = 0, roll = 0;
            for (int k = 1; k <= nMid / 2; ++k)
            {
                const double f = k * binHz;
                if (f < 20 || f > 20000) continue;
                spread += P[(size_t) k] * (f - c) * (f - c);
                cum += P[(size_t) k];
                if (roll == 0 && cum >= 0.85 * tot) roll = f;
            }
            spreads.push_back (std::sqrt (spread / tot));
            rolloffs.push_back (roll);
            // Planitud (geométrica/aritmética) solo en la banda activa de la señal (bins a ≤ 40 dB del máximo),
            // para que un hi-hat filtrado o una voz sin agudos no se midan contra bins vacíos.
            double pmax = 0;
            for (int k = 1; k <= nMid / 2; ++k) if (k * binHz >= 50 && k * binHz <= 16000) pmax = std::max (pmax, P[(size_t) k]);
            double arith = 0, lsum = 0; int na = 0;
            for (int k = 1; k <= nMid / 2; ++k)
                if (k * binHz >= 50 && k * binHz <= 16000 && P[(size_t) k] > pmax * 1e-4)
                { arith += P[(size_t) k]; lsum += std::log (P[(size_t) k]); ++na; }
            if (na > 8)
                flats.push_back (std::exp (lsum / na) / (arith / na));
            sibil.push_back (db (hf) - db (tot));
        });
        if (r.stereo)
        {
            // Ancho por octava: espectros complejos de L y R
            std::vector<float> l = left, rr = right;
            stft (l, nMid, nMid / 4, [&] (int, size_t start, const std::vector<double>&, auto& specL, double scale)
            {
                if (! isActive (start, (size_t) nMid)) return;
                for (size_t o = 0; o < r.octaveCenters.size(); ++o)
                {
                    const double c = r.octaveCenters[o];
                    const int k0 = std::max (1, (int) (c / std::sqrt (2.0) / binHz));
                    const int k1 = std::min (nMid / 2, (int) (c * std::sqrt (2.0) / binHz));
                    for (int k = k0; k <= k1; ++k)
                    {
                        const auto L = specL[(size_t) k] * scale;
                        const auto R = specR[(size_t) k];
                        octM[o] += std::norm (0.5 * (L + R));
                        octS[o] += std::norm (0.5 * (L - R));
                    }
                }
            }, &rr, &specR);
            for (size_t o = 0; o < octM.size(); ++o)
                r.bandWidthRatio.push_back (octM[o] > kTiny ? (float) (octS[o] / octM[o]) : 0.0f);
        }
        auto mean = [] (const std::vector<double>& v) { return v.empty() ? 0.0 : std::accumulate (v.begin(), v.end(), 0.0) / (double) v.size(); };
        r.centroidHz = mean (centroids);
        r.rolloffHz = mean (rolloffs);
        r.flatness = mean (flats);
        r.bandwidthHz = mean (spreads);
        double var = 0;
        for (double c : centroids) var += (c - r.centroidHz) * (c - r.centroidHz);
        r.centroidStdHz = centroids.size() > 1 ? std::sqrt (var / (double) (centroids.size() - 1)) : 0.0;
        r.sibilanceIndexDb = sibil.size() > 4 ? percentile (sibil, 0.95) - percentile (sibil, 0.5) : 0.0;
    }

    // ---------- Estéreo global
    if (r.stereo)
    {
        double ll = 0, rr = 0, lr = 0, mm = 0, ss = 0;
        for (size_t i = 0; i < left.size(); ++i)
        {
            const double l = left[i], q = right[i];
            ll += l * l; rr += q * q; lr += l * q;
            mm += 0.25 * (l + q) * (l + q);
            ss += 0.25 * (l - q) * (l - q);
        }
        r.correlation = (ll > 0 && rr > 0) ? lr / std::sqrt (ll * rr) : 1.0;
        r.widthRatio = mm > kTiny ? ss / mm : 0.0;
        r.balanceDb = db (ll) - db (rr);
    }

    // ---------- HPSS, flujo espectral y ataques (N = ~1024, hop = N/4)
    {
        const int N = nHigh, hop = N / 4, K = N / 2 + 1;
        std::vector<std::vector<float>> mag;
        std::vector<char> act;
        stft (mono, N, hop, [&] (int, size_t start, const std::vector<double>& P, auto&, double)
        {
            std::vector<float> m ((size_t) K);
            for (int k = 0; k < K; ++k) m[(size_t) k] = (float) std::sqrt (P[(size_t) k]);
            mag.push_back (std::move (m));
            act.push_back (isActive (start, (size_t) N) ? 1 : 0);
        });
        const size_t T = mag.size();
        if (T > 20)
        {
            const int halfT = std::max (8, (int) std::lround (0.2 * fs / hop)); // ±0,2 s en el tiempo
            constexpr int half = 8;                                             // ±8 bins en frecuencia
            double eH = 0, eP = 0;
            std::vector<float> tmp;
            for (size_t t = 0; t < T; ++t)
            {
                if (! act[t]) continue;
                for (int k = 0; k < K; ++k)
                {
                    tmp.clear();
                    for (long d = -halfT; d <= halfT; d += 2) // submuestreo ×2: misma mediana, mitad de coste
                    {
                        const long tt = (long) t + d;
                        if (tt >= 0 && tt < (long) T) tmp.push_back (mag[(size_t) tt][(size_t) k]);
                    }
                    std::nth_element (tmp.begin(), tmp.begin() + (long) tmp.size() / 2, tmp.end());
                    const double H = tmp[tmp.size() / 2];
                    tmp.clear();
                    for (int d = -half; d <= half; ++d)
                    {
                        const int kk = k + d;
                        if (kk >= 0 && kk < K) tmp.push_back (mag[t][(size_t) kk]);
                    }
                    std::nth_element (tmp.begin(), tmp.begin() + (long) tmp.size() / 2, tmp.end());
                    const double Pm = tmp[tmp.size() / 2];
                    const double s2 = (double) mag[t][(size_t) k] * mag[t][(size_t) k];
                    const double den = H * H + Pm * Pm + kTiny;
                    eH += s2 * H * H / den;
                    eP += s2 * Pm * Pm / den;
                }
            }
            r.percussiveRatio = (eH + eP) > 0 ? eP / (eH + eP) : 0.0;

            // Flujo espectral (diferencias positivas de log-magnitud)
            std::vector<double> flux (T, 0.0);
            for (size_t t = 1; t < T; ++t)
            {
                double acc = 0;
                for (int k = 1; k < K; ++k)
                {
                    const double d = std::log1p (1000.0 * mag[t][(size_t) k]) - std::log1p (1000.0 * mag[t - 1][(size_t) k]);
                    if (d > 0) acc += d;
                }
                flux[t] = acc / K;
            }
            std::vector<double> activeFlux;
            for (size_t t = 0; t < T; ++t) if (act[t]) activeFlux.push_back (flux[t]);
            if (! activeFlux.empty())
            {
                r.fluxMean = std::accumulate (activeFlux.begin(), activeFlux.end(), 0.0) / (double) activeFlux.size();
                double v = 0;
                for (double f : activeFlux) v += (f - r.fluxMean) * (f - r.fluxMean);
                r.fluxStd = std::sqrt (v / (double) activeFlux.size());
            }
            // Detección de ataques: flujo suavizado (3 frames), máximo local en ±30 ms y umbral adaptativo
            // (mediana + 3·MAD en ±0,5 s) más un mínimo absoluto relativo al flujo medio.
            std::vector<double> sm (T, 0.0);
            for (size_t t = 1; t + 1 < T; ++t) sm[t] = (flux[t - 1] + flux[t] + flux[t + 1]) / 3.0;
            const int win = std::max (3, (int) (0.5 * fs / hop));
            const int loc = std::max (2, (int) (0.03 * fs / hop));
            const int minGap = std::max (1, (int) (0.06 * fs / hop));
            int last = -minGap;
            std::vector<double> window, dev;
            for (int t = loc; t + loc < (int) T; ++t)
            {
                if (! act[(size_t) t]) continue;
                bool isMax = true;
                for (int d = -loc; d <= loc && isMax; ++d) if (d != 0 && sm[(size_t) (t + d)] > sm[(size_t) t]) isMax = false;
                if (! isMax) continue;
                window.clear();
                for (int d = -win; d <= win; ++d)
                    if (t + d >= 0 && t + d < (int) T) window.push_back (sm[(size_t) (t + d)]);
                const double med = percentile (window, 0.5);
                dev.clear();
                for (double v : window) dev.push_back (std::abs (v - med));
                const double mad = percentile (dev, 0.5);
                if (sm[(size_t) t] > med + 3.0 * mad + 0.5 * r.fluxMean && t - last >= minGap)
                {
                    r.onsetTimes.push_back ((double) std::max (0, t - 1) * hop / fs);
                    last = t;
                }
            }
            r.onsetRate = r.activeSpanSeconds > 0 ? (double) r.onsetTimes.size() / r.activeSpanSeconds : 0.0;
        }
    }

    // ---------- Ataque y caída alrededor de cada onset (envolvente RMS de 2 ms, paso 1 ms)
    {
        const auto step = (size_t) std::max (1.0, 0.001 * fs);
        const auto len = (size_t) std::max (2.0, 0.002 * fs);
        std::vector<double> env;
        for (size_t s = 0; s + len <= mono.size(); s += step)
        {
            double e = 0;
            for (size_t i = s; i < s + len; ++i) e += (double) mono[i] * mono[i];
            env.push_back (std::sqrt (e / (double) len));
        }
        std::vector<double> attacks, decays;
        int isolated = 0;
        // Energía transitoria: fracción de la energía activa contenida en [ataque - 10 ms, ataque + 60 ms]
        {
            double total = 0, trans = 0;
            std::vector<char> mark (env.size(), 0);
            for (double ot : r.onsetTimes)
                for (long t = (long) (ot * 1000.0) - 10; t < (long) (ot * 1000.0) + 60; ++t)
                    if (t >= 0 && t < (long) env.size()) mark[(size_t) t] = 1;
            for (size_t t = 0; t < env.size(); ++t)
            {
                const double e = env[t] * env[t];
                total += e;
                if (mark[t]) trans += e;
            }
            r.transientEnergy = total > 0 ? trans / total : 0.0;
        }
        for (size_t oi = 0; oi < r.onsetTimes.size(); ++oi)
        {
            const long t0 = (long) (r.onsetTimes[oi] * 1000.0) - 25;
            const long tMax = std::min<long> ((long) env.size() - 1, t0 + 175);
            if (t0 < 0 || tMax <= t0) continue;
            long pk = t0;
            for (long t = t0; t <= tMax; ++t) if (env[(size_t) t] > env[(size_t) pk]) pk = t;
            double base = env[(size_t) pk];
            for (long t = t0; t <= pk; ++t) base = std::min (base, env[(size_t) t]);
            const double peak = env[(size_t) pk];
            if (peak <= base * 1.5) continue;
            long t10 = t0, t90 = pk;
            for (long t = t0; t <= pk; ++t) if (env[(size_t) t] >= base + 0.1 * (peak - base)) { t10 = t; break; }
            for (long t = t0; t <= pk; ++t) if (env[(size_t) t] >= base + 0.9 * (peak - base)) { t90 = t; break; }
            attacks.push_back ((double) (t90 - t10));
            const long nextOnset = oi + 1 < r.onsetTimes.size() ? (long) (r.onsetTimes[oi + 1] * 1000.0) : (long) env.size();
            const long limit = std::min<long> ({ (long) env.size(), pk + 2000, nextOnset });
            long t = pk;
            while (t < limit && env[(size_t) t] > 0.1 * peak) ++t;
            if (t < limit) decays.push_back ((double) (t - pk));
            else decays.push_back ((double) (limit - pk)); // cota inferior: sostiene hasta el siguiente evento
            // ¿El golpe se extingue (-20 dB) antes del 60 % del intervalo hasta el siguiente evento?
            if (t < limit && (double) (t - pk) < 0.6 * (double) (nextOnset - pk)) ++isolated;
        }
        r.isolatedDecayRatio = decays.empty() ? 0.0 : (double) isolated / (double) decays.size();
        r.attackMs = attacks.empty() ? 0.0 : percentile (attacks, 0.5);
        r.decayMs = decays.empty() ? 0.0 : percentile (decays, 0.5);
    }
    // ---------- Variedad tímbrica entre golpes: centroide de los 50 ms tras cada ataque
    {
        const int N = nextPowerOfTwo ((int) (0.05 * fs));
        const auto w = hann (N);
        std::vector<std::complex<double>> buf ((size_t) N);
        std::vector<double> logC;
        for (double ot : r.onsetTimes)
        {
            const auto s0 = (size_t) std::max (0.0, ot * fs);
            if (s0 + (size_t) N > mono.size()) break;
            for (int i = 0; i < N; ++i) buf[(size_t) i] = mono[s0 + (size_t) i] * w[(size_t) i];
            prism::fft (buf, false);
            double ws = 0, fsum = 0;
            for (int k = 1; k <= N / 2; ++k)
            {
                const double p = std::norm (buf[(size_t) k]);
                ws += p; fsum += p * k * fs / N;
            }
            if (ws > 0) logC.push_back (std::log2 (std::max (20.0, fsum / ws)));
        }
        if (logC.size() >= 3)
        {
            const double m = std::accumulate (logC.begin(), logC.end(), 0.0) / (double) logC.size();
            double v = 0;
            for (double c : logC) v += (c - m) * (c - m);
            r.onsetTimbreSpreadOct = std::sqrt (v / (double) logC.size());
        }
    }
    return r;
}

} // namespace prism::analysis
