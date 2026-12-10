#include "EqOptimizer.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>

#include "core/Svf.h"

namespace prism::analysis
{
namespace
{
    constexpr double kPi = 3.14159265358979323846;

    double clampQ (double q, const OptimizerSettings& s) { return std::clamp (q, s.minQ, s.maxQ); }

    /** Nelder–Mead sin restricciones (las restricciones se imponen al decodificar los parámetros). */
    template <size_t N>
    std::array<double, N> nelderMead (const std::function<double (const std::array<double, N>&)>& f,
                                      std::array<double, N> x0, const std::array<double, N>& step,
                                      int maxIter, int& evals)
    {
        std::array<std::array<double, N>, N + 1> pts;
        std::array<double, N + 1> val;
        pts[0] = x0;
        for (size_t i = 0; i < N; ++i)
        {
            pts[i + 1] = x0;
            pts[i + 1][i] += step[i];
        }
        for (size_t i = 0; i <= N; ++i) { val[i] = f (pts[i]); ++evals; }

        for (int it = 0; it < maxIter; ++it)
        {
            std::array<size_t, N + 1> idx;
            for (size_t i = 0; i <= N; ++i) idx[i] = i;
            std::sort (idx.begin(), idx.end(), [&] (size_t a, size_t b) { return val[a] < val[b]; });
            const size_t best = idx[0], worst = idx[N], second = idx[N - 1];
            if (std::abs (val[worst] - val[best]) < 1e-7)
                break;

            std::array<double, N> c {};
            for (size_t i = 0; i < N; ++i)
                for (size_t d = 0; d < N; ++d) c[d] += pts[idx[i]][d] / (double) N;

            auto along = [&] (double t)
            {
                std::array<double, N> p;
                for (size_t d = 0; d < N; ++d) p[d] = c[d] + t * (pts[worst][d] - c[d]);
                return p;
            };
            const auto xr = along (-1.0);
            const double fr = f (xr); ++evals;
            if (fr < val[best])
            {
                const auto xe = along (-2.0);
                const double fe = f (xe); ++evals;
                if (fe < fr) { pts[worst] = xe; val[worst] = fe; }
                else { pts[worst] = xr; val[worst] = fr; }
            }
            else if (fr < val[second])
            {
                pts[worst] = xr; val[worst] = fr;
            }
            else
            {
                const auto xc = fr < val[worst] ? along (-0.5) : along (0.5);
                const double fc = f (xc); ++evals;
                if (fc < std::min (fr, val[worst])) { pts[worst] = xc; val[worst] = fc; }
                else
                {
                    for (size_t i = 1; i <= N; ++i)
                    {
                        auto& p = pts[idx[i]];
                        for (size_t d = 0; d < N; ++d) p[d] = pts[best][d] + 0.5 * (p[d] - pts[best][d]);
                        val[idx[i]] = f (p); ++evals;
                    }
                }
            }
        }
        size_t best = 0;
        for (size_t i = 1; i <= N; ++i) if (val[i] < val[best]) best = i;
        return pts[best];
    }

    class Fitter
    {
    public:
        Fitter (const FitProblem& p, const OptimizerSettings& s) : pr (p), st (s)
        {
            n = pr.freqs.size();
            weightSum = 0;
            for (double w : pr.fitWeight) weightSum += w;
            timbreSum = 0;
            for (double w : pr.timbreWeight) timbreSum += w;
            fMin = std::max (20.0, pr.freqs.front());
            fMax = std::min (0.45 * pr.sampleRate, pr.freqs.back());
            base.assign (n, 0.0);
            if (pr.fixedDb.size() == n) base = pr.fixedDb;
        }

        struct Item
        {
            BandParams p;
            std::vector<double> db;
        };

        std::vector<double> response (const BandParams& b) const
        {
            std::vector<double> r (n, 0.0);
            addBandResponseDb (b, pr.freqs, pr.sampleRate, 1.0, r);
            return r;
        }

        /** Coste total para la suma "others" + una banda candidata con respuesta r. */
        double cost (const std::vector<double>& others, const std::vector<double>* r, int numBands, double extraGainPen,
                     FitReport* rep = nullptr) const
        {
            double err = 0, timbre = 0, cx = 0, ceil = 0;
            double prev2 = 0, prev1 = 0;
            for (size_t i = 0; i < n; ++i)
            {
                const double total = others[i] + (r ? (*r)[i] : 0.0);
                const double d = total - pr.targetDb[i];
                err += pr.fitWeight[i] * d * d;
                // Las penalizaciones se aplican a la corrección propia, no a lo que fijó el usuario
                const double c = pr.userDb.empty() ? total : total - pr.userDb[i];
                if (! pr.timbreWeight.empty()) timbre += pr.timbreWeight[i] * c * c;
                if (! pr.boostCeilingDb.empty()) { const double o = std::max (0.0, c - pr.boostCeilingDb[i]); ceil += o * o; }
                if (i >= 2) cx += std::abs (c - 2.0 * prev1 + prev2);
                prev2 = prev1;
                prev1 = c;
            }
            err /= weightSum;
            timbre = timbreSum > 0 ? timbre / timbreSum : 0.0;
            cx /= (double) std::max<size_t> (1, n - 2);
            ceil /= (double) n;
            const double total = err + 40.0 * ceil + st.lambdaTimbre * timbre + st.lambdaComplexity * cx + st.lambdaBand * numBands + extraGainPen;
            if (rep)
            {
                rep->cost = total;
                rep->fitRmsDb = std::sqrt (err);
                rep->complexity = cx;
                rep->timbreDb = std::sqrt (timbre);
            }
            return total;
        }

        double gainPenalty (const BandParams& b) const
        {
            const double over = std::max (0.0, std::abs (b.gainDb) - st.softGainDb);
            return st.lambdaGain * over * over;
        }

        std::vector<double> sumExcept (int skip) const
        {
            std::vector<double> s = base;
            for (size_t k = 0; k < items.size(); ++k)
                if ((int) k != skip)
                    for (size_t i = 0; i < n; ++i) s[i] += items[k].db[i];
            return s;
        }

        /** Campanas vecinas (≤ 0,5 oct) de signo opuesto: forma de "S" difícil de justificar al oído. */
        static double opposedPenalty (const BandParams& a, const BandParams& b)
        {
            if (a.type != FilterType::Bell || b.type != FilterType::Bell || a.gainDb * b.gainDb >= 0)
                return 0.0;
            const double oct = std::abs (std::log2 (a.freqHz / b.freqHz));
            if (oct >= 0.5) return 0.0;
            const double g = std::min (std::abs (a.gainDb), std::abs (b.gainDb));
            return 0.05 * g * g * (1.0 - oct / 0.5);
        }

        double pairPenalty (const BandParams& b, int skip) const
        {
            double p = 0;
            for (size_t k = 0; k < items.size(); ++k)
                if ((int) k != skip) p += opposedPenalty (b, items[k].p);
            return p;
        }

        double penaltyExcept (int skip) const
        {
            double p = 0;
            for (size_t k = 0; k < items.size(); ++k)
                if ((int) k != skip)
                {
                    p += gainPenalty (items[k].p);
                    for (size_t j = k + 1; j < items.size(); ++j)
                        if ((int) j != skip) p += opposedPenalty (items[k].p, items[j].p);
                }
            return p;
        }

        BandParams decode (FilterType type, const std::array<double, 3>& x) const
        {
            BandParams b;
            b.enabled = true;
            b.type = type;
            b.freqHz = std::clamp (std::exp2 (x[0]), fMin, fMax);
            b.gainDb = std::clamp (x[1], -st.maxCutDb, st.maxBoostDb);
            b.q = type == FilterType::Bell ? clampQ (std::exp2 (x[2]), st) : std::clamp (std::exp2 (x[2]), 0.5, 1.0);
            if (type == FilterType::LowShelf) b.freqHz = std::clamp (b.freqHz, 40.0, 400.0);
            if (type == FilterType::LowShelf && ! st.allowLowShelfBoost) b.gainDb = std::min (0.0, b.gainDb);
            if (type == FilterType::Bell && b.gainDb > 0) b.freqHz = std::max (40.0, b.freqHz);
            if (type == FilterType::HighShelf) b.freqHz = std::clamp (b.freqHz, 3000.0, std::min (16000.0, fMax));
            return b;
        }

        /** Optimiza la banda 'slot' (o una nueva si slot == -1) partiendo de 'init'. Devuelve el coste. */
        double optimiseBand (const BandParams& init, int slot, BandParams& out)
        {
            const auto others = sumExcept (slot);
            const double otherPen = penaltyExcept (slot);
            const int numBands = (int) items.size() + (slot < 0 ? 1 : 0);
            const FilterType type = init.type;
            std::function<double (const std::array<double, 3>&)> f = [&] (const std::array<double, 3>& x)
            {
                const auto b = decode (type, x);
                const auto r = response (b);
                // Penaliza salirse de los límites (Nelder–Mead no conoce las cajas)
                double outside = 0;
                outside += std::max (0.0, std::abs (x[1]) - (x[1] > 0 ? st.maxBoostDb : st.maxCutDb));
                return cost (others, &r, numBands, otherPen + gainPenalty (b) + pairPenalty (b, slot)) + 0.5 * outside * outside;
            };
            const std::array<double, 3> x0 { std::log2 (init.freqHz), init.gainDb, std::log2 (init.q) };
            const std::array<double, 3> step { 0.12, init.gainDb >= 0 ? 0.8 : -0.8, 0.3 };
            const auto x = nelderMead<3> (f, x0, step, 140, evals);
            out = decode (type, x);
            const auto r = response (out);
            return cost (others, &r, numBands, otherPen + gainPenalty (out) + pairPenalty (out, slot));
        }

        double totalCost (FitReport* rep = nullptr) const
        {
            return cost (sumExcept (-1), nullptr, (int) items.size(), penaltyExcept (-1), rep);
        }

        void run()
        {
            double current = totalCost();
            for (int k = 0; k < st.maxBands; ++k)
            {
                // Residuo ponderado: dónde más falta (o sobra) corrección
                const auto sum = sumExcept (-1);
                size_t peak = 0;
                double peakVal = 0;
                for (size_t i = 0; i < n; ++i)
                {
                    const double v = std::sqrt (pr.fitWeight[i]) * std::abs (pr.targetDb[i] - sum[i]);
                    if (v > peakVal) { peakVal = v; peak = i; }
                }
                if (peakVal < 0.15)
                    break;
                const double resid = pr.targetDb[peak] - sum[peak];
                // Ancho del lóbulo del residuo a media altura → Q inicial
                size_t lo = peak, hi = peak;
                while (lo > 0 && std::abs (pr.targetDb[lo - 1] - sum[lo - 1]) > 0.5 * std::abs (resid)
                       && (pr.targetDb[lo - 1] - sum[lo - 1]) * resid > 0) --lo;
                while (hi + 1 < n && std::abs (pr.targetDb[hi + 1] - sum[hi + 1]) > 0.5 * std::abs (resid)
                       && (pr.targetDb[hi + 1] - sum[hi + 1]) * resid > 0) ++hi;
                const double bwOct = std::max (0.08, std::log2 (pr.freqs[hi] / pr.freqs[lo]));
                const double q0 = std::sqrt (std::exp2 (bwOct)) / (std::exp2 (bwOct) - 1.0);

                std::vector<BandParams> inits;
                BandParams bell;
                bell.enabled = true;
                bell.type = FilterType::Bell;
                bell.freqHz = pr.freqs[peak];
                bell.gainDb = std::clamp (resid, -st.maxCutDb, st.maxBoostDb);
                bell.q = clampQ (q0, st);
                inits.push_back (bell);
                if (st.allowShelves && pr.freqs[peak] < 220.0)
                {
                    auto sh = bell;
                    sh.type = FilterType::LowShelf;
                    sh.freqHz = std::max (fMin, pr.freqs[hi]);
                    sh.q = 0.7071;
                    inits.push_back (sh);
                }
                if (st.allowShelves && pr.freqs[peak] > 5000.0)
                {
                    auto sh = bell;
                    sh.type = FilterType::HighShelf;
                    sh.freqHz = std::min (fMax, pr.freqs[lo]);
                    sh.q = 0.7071;
                    inits.push_back (sh);
                }

                double bestCost = current;
                BandParams best;
                bool found = false;
                for (const auto& init : inits)
                {
                    BandParams cand;
                    const double c = optimiseBand (init, -1, cand);
                    if (c < bestCost - 1e-4 && std::abs (cand.gainDb) >= 0.3) { bestCost = c; best = cand; found = true; }
                }
                if (! found)
                    break;
                items.push_back ({ best, response (best) });
                refine (1);
                current = totalCost();
            }
            refine (2);
            merge();
            prune();
        }

        /** Une campanas vecinas (≤ 0,5 oct) si una sola explica casi lo mismo: curvas más simples. */
        void merge()
        {
            bool changed = true;
            while (changed)
            {
                changed = false;
                for (size_t a = 0; a < items.size() && ! changed; ++a)
                    for (size_t b = a + 1; b < items.size() && ! changed; ++b)
                    {
                        const auto& pa = items[a].p;
                        const auto& pb = items[b].p;
                        if (pa.type != FilterType::Bell || pb.type != FilterType::Bell
                            || std::abs (std::log2 (pa.freqHz / pb.freqHz)) > 0.5)
                            continue;
                        const double before = totalCost();
                        const auto saved = items;
                        const double wa = std::abs (pa.gainDb), wb = std::abs (pb.gainDb);
                        BandParams init = pa;
                        init.freqHz = std::exp2 ((wa * std::log2 (pa.freqHz) + wb * std::log2 (pb.freqHz)) / std::max (1e-9, wa + wb));
                        init.gainDb = std::clamp (pa.gainDb + pb.gainDb, -st.maxCutDb, st.maxBoostDb);
                        if (std::abs (init.gainDb) < 0.3) init.gainDb = wa >= wb ? pa.gainDb : pb.gainDb;
                        init.q = std::min (pa.q, pb.q);
                        items.erase (items.begin() + (long) b);
                        items[a] = { init, response (init) };
                        BandParams opt;
                        optimiseBand (init, (int) a, opt);
                        items[a] = { opt, response (opt) };
                        if (totalCost() <= before + 0.5 * st.lambdaBand) changed = true;
                        else items = saved;
                    }
            }
        }

        void refine (int passes)
        {
            for (int p = 0; p < passes; ++p)
                for (size_t k = 0; k < items.size(); ++k)
                {
                    BandParams b;
                    const double before = totalCost();
                    const double c = optimiseBand (items[k].p, (int) k, b);
                    if (c < before)
                    {
                        items[k].p = b;
                        items[k].db = response (b);
                    }
                }
        }

        void prune()
        {
            bool changed = true;
            while (changed && ! items.empty())
            {
                changed = false;
                const double now = totalCost();
                for (size_t k = 0; k < items.size(); ++k)
                {
                    auto saved = items[k];
                    items.erase (items.begin() + (long) k);
                    if (totalCost() <= now || std::abs (saved.p.gainDb) < 0.3)
                    {
                        changed = true;
                        break;
                    }
                    items.insert (items.begin() + (long) k, saved);
                }
            }
        }

        const FitProblem& pr;
        const OptimizerSettings& st;
        size_t n = 0;
        double weightSum = 1, timbreSum = 0, fMin = 20, fMax = 20000;
        std::vector<double> base;
        std::vector<Item> items;
        int evals = 0;
    };
} // namespace

void addBandResponseDb (const BandParams& band, const std::vector<double>& freqs, double fs, double intensity,
                        std::vector<double>& accum)
{
    if (! band.enabled)
        return;
    BandDesign d;
    designBand (band, intensity, fs, d);
    for (size_t i = 0; i < freqs.size(); ++i)
    {
        const double w = 2.0 * kPi * std::clamp (freqs[i], 0.0, 0.499 * fs) / fs;
        accum[i] += 20.0 * std::log10 (std::max (1e-12, std::abs (d.response (w))));
    }
}

std::vector<double> responseDb (const std::vector<BandParams>& bands, const std::vector<double>& freqs, double fs, double intensity)
{
    std::vector<double> r (freqs.size(), 0.0);
    for (const auto& b : bands)
        if (b.placement == Placement::Stereo || b.placement == Placement::Mid)
            addBandResponseDb (b, freqs, fs, intensity, r);
    return r;
}

std::vector<BandParams> fitBands (const FitProblem& problem, const OptimizerSettings& settings, FitReport* report)
{
    if (problem.freqs.size() < 8 || problem.targetDb.size() != problem.freqs.size()
        || problem.fitWeight.size() != problem.freqs.size())
        return {};
    Fitter f (problem, settings);
    f.run();
    if (report)
    {
        f.totalCost (report);
        report->evaluations = f.evals;
    }
    std::vector<BandParams> out;
    for (const auto& it : f.items) out.push_back (it.p);
    std::sort (out.begin(), out.end(), [] (const BandParams& a, const BandParams& b) { return a.freqHz < b.freqHz; });
    return out;
}

} // namespace prism::analysis
