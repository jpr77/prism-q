#include "CandidateGenerator.h"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cmath>
#include <cstdio>

#include "EqOptimizer.h"
#include "core/AutoGain.h"
#include "core/CurveModel.h"

namespace prism::analysis
{
namespace
{
    // ------------------------------------------------------------------------------------------------
    // Reglas tonales por familia (escritas a mano). Cada "movimiento" es una intención, no una banda
    // final: se suma a la curva objetivo, se escala según haya energía real en esa zona (no se realza
    // lo que no existe ni se recorta lo que no suena) y el optimizador decide con cuántos filtros lo logra.
    // ------------------------------------------------------------------------------------------------
    struct Move
    {
        FilterType type;
        double freq, gainDb, q;
    };

    struct Look
    {
        const char* name;
        const char* tagline;
        std::vector<Move> moves;
    };

    using FT = FilterType;

    std::array<Look, 3> looksFor (Family fam)
    {
        switch (fam)
        {
            case Family::Vocal:
                return { Look { "Natural", "Corrige solo lo evidente y conserva la voz tal como es.", {} },
                         Look { "Cálida", "Más cuerpo en los medios graves y un agudo más suave.",
                                { { FT::Bell, 220, 1.5, 0.8 }, { FT::HighShelf, 9000, -1.0, 0.7071 } } },
                         Look { "Aire y presencia", "Voz más adelante: presencia en 3 kHz y aire por encima de 10 kHz.",
                                { { FT::Bell, 3200, 2.0, 0.9 }, { FT::HighShelf, 11000, 3.0, 0.7071 }, { FT::Bell, 300, -1.0, 1.0 } } } };
            case Family::Bass:
                return { Look { "Profundo", "Refuerza la fundamental grave y suaviza los medios.",
                                { { FT::LowShelf, 70, 2.0, 0.7071 }, { FT::Bell, 900, -1.0, 1.0 } } },
                         Look { "Equilibrado", "Corrige los problemas detectados sin cambiar el carácter.", {} },
                         Look { "Pegada y definición", "Menos barro en 250–300 Hz y más ataque en 1–1,5 kHz.",
                                { { FT::Bell, 110, 1.5, 1.1 }, { FT::Bell, 280, -2.0, 1.0 }, { FT::Bell, 1200, 2.5, 1.2 } } } };
            case Family::Drums:
                return { Look { "Orgánica", "Sonido de sala, mínima intervención.", {} },
                         Look { "Impacto", "Más peso en el golpe grave y menos caja en 400 Hz.",
                                { { FT::Bell, 80, 2.0, 1.0 }, { FT::Bell, 400, -2.0, 1.0 } } },
                         Look { "Definición", "Ataque más claro en 3–5 kHz, medios limpios y brillo.",
                                { { FT::Bell, 450, -1.5, 1.0 }, { FT::Bell, 4000, 2.0, 1.0 }, { FT::HighShelf, 10000, 1.5, 0.7071 } } } };
            case Family::Keys:
                return { Look { "Suave", "Agudo redondeado y algo de cuerpo.",
                                { { FT::HighShelf, 7000, -1.5, 0.7071 }, { FT::Bell, 250, 1.0, 0.8 } } },
                         Look { "Equilibrado", "Corrige los problemas detectados sin cambiar el carácter.", {} },
                         Look { "Brillante", "Más definición y brillo; menos medios graves.",
                                { { FT::Bell, 300, -1.0, 1.0 }, { FT::Bell, 3000, 1.5, 1.0 }, { FT::HighShelf, 9000, 2.5, 0.7071 } } } };
            case Family::Guitar:
                return { Look { "Natural", "Corrige solo lo evidente.", {} },
                         Look { "Cuerpo", "Más peso en 150–200 Hz y un agudo más suave.",
                                { { FT::Bell, 180, 2.0, 0.8 }, { FT::HighShelf, 8000, -1.0, 0.7071 } } },
                         Look { "Claridad", "Menos barro y más definición en 3 kHz.",
                                { { FT::Bell, 250, -1.5, 1.0 }, { FT::Bell, 3000, 2.5, 1.0 }, { FT::HighShelf, 10000, 1.5, 0.7071 } } } };
            case Family::Synth:
                return { Look { "Cálido", "Medios graves redondos y agudo atenuado.",
                                { { FT::Bell, 250, 1.5, 0.8 }, { FT::HighShelf, 8000, -2.0, 0.7071 } } },
                         Look { "Limpio", "Quita acumulación en los medios graves.", { { FT::Bell, 400, -1.5, 0.9 } } },
                         Look { "Definición", "Menos barro, más presencia y brillo.",
                                { { FT::Bell, 300, -1.5, 1.0 }, { FT::Bell, 2500, 2.0, 1.0 }, { FT::HighShelf, 10000, 2.0, 0.7071 } } } };
            case Family::Mix:
                return { Look { "Transparente", "Solo correcciones mínimas.", {} },
                         Look { "Cálida", "Medios graves algo más presentes y un agudo más suave.",
                                { { FT::Bell, 180, 1.2, 0.8 }, { FT::HighShelf, 8000, -1.2, 0.7071 } } },
                         Look { "Moderna", "Grave firme, medios más limpios y brillo.",
                                { { FT::LowShelf, 70, 1.5, 0.7071 }, { FT::Bell, 350, -1.0, 0.9 }, { FT::HighShelf, 10000, 2.0, 0.7071 } } } };
            case Family::Orchestral:
            case Family::Unknown:
            default:
                return { Look { "Natural", "Corrige solo lo evidente.", {} },
                         Look { "Equilibrado", "Corrige y equilibra sin cambiar el carácter.", {} },
                         Look { "Carácter", "Menos barro, más presencia y aire.",
                                { { FT::Bell, 300, -1.0, 1.0 }, { FT::Bell, 3000, 1.5, 1.0 }, { FT::HighShelf, 10000, 1.5, 0.7071 } } } };
        }
    }

    /** Ajustes de cada papel (A natural, B equilibrio, C carácter). */
    struct Role
    {
        double correction, balance, moveScale;
        OptimizerSettings opt;
        int hpSlope; // índice en kSlopeDbPerOct
    };

    Role roleFor (int k)
    {
        Role r {};
        if (k == 0)
        {
            r = { 0.55, 0.25, 1.0, {}, 1 };
            r.opt.maxBands = 4; r.opt.maxBoostDb = 2.5; r.opt.maxCutDb = 6.0; r.opt.softGainDb = 2.5;
            r.opt.lambdaBand = 0.08; r.opt.lambdaTimbre = 0.12; r.opt.lambdaComplexity = 0.08;
        }
        else if (k == 1)
        {
            r = { 0.85, 0.6, 1.0, {}, 2 };
            r.opt.maxBands = 6; r.opt.maxBoostDb = 4.0; r.opt.maxCutDb = 9.0; r.opt.softGainDb = 4.0;
            r.opt.lambdaBand = 0.04; r.opt.lambdaTimbre = 0.03; r.opt.lambdaComplexity = 0.05;
        }
        else
        {
            r = { 0.75, 0.4, 1.0, {}, 3 };
            r.opt.maxBands = 7; r.opt.maxBoostDb = 5.0; r.opt.maxCutDb = 9.0; r.opt.softGainDb = 4.5;
            r.opt.lambdaBand = 0.03; r.opt.lambdaTimbre = 0.015; r.opt.lambdaComplexity = 0.04;
        }
        return r;
    }

    double smoothstep (double x) { x = std::clamp (x, 0.0, 1.0); return x * x * (3.0 - 2.0 * x); }
    double softThreshold (double x, double t) { return x > t ? x - t : (x < -t ? x + t : 0.0); }

    std::string fmtHz (double f)
    {
        char buf[32];
        if (f >= 1000.0)
        {
            std::snprintf (buf, sizeof buf, f >= 10000.0 ? "%.0f kHz" : "%.1f kHz", f / 1000.0);
            for (char* c = buf; *c; ++c) if (*c == '.') *c = ',';
        }
        else
            std::snprintf (buf, sizeof buf, "%.0f Hz", f);
        return buf;
    }

    std::string fmtDb (double g)
    {
        char buf[32];
        std::snprintf (buf, sizeof buf, "%+.1f dB", g);
        for (char* c = buf; *c; ++c) if (*c == '.') *c = ',';
        return buf;
    }

    /** Estado compartido por las tres propuestas. */
    struct Context
    {
        const SuggestInput& in;
        Family family;
        double confScale = 1.0;
        std::vector<double> f, L, wa, fitW, timbreW, dev, relevance;
        double lMax = 0;
        bool perceptual = true, responsive = true;

        explicit Context (const SuggestInput& input)
            : in (input),
              // Con confianza baja se usan intenciones genéricas y más suaves (estrategia conservadora)
              family (input.confidence < 0.3 ? Family::Unknown : familyOf (input.instrument)),
              confScale (std::clamp ((input.confidence - 0.2) / 0.4, 0.35, 1.0)),
              perceptual (input.perceptualWeighting), responsive (input.responsiveIntentions) {}

        double interp (double x, const std::vector<double>& xs, const std::vector<double>& ys) const
        {
            if (x <= xs.front()) return ys.front();
            if (x >= xs.back()) return ys.back();
            const auto it = std::upper_bound (xs.begin(), xs.end(), x);
            const size_t i = (size_t) (it - xs.begin());
            const double t = std::log (x / xs[i - 1]) / std::log (xs[i] / xs[i - 1]);
            return ys[i - 1] + t * (ys[i] - ys[i - 1]);
        }

        double weightAt (double freq) const { return interp (freq, f, wa); }

        double meanWeight (double lo, double hi) const
        {
            double s = 0; int n = 0;
            for (size_t i = 0; i < f.size(); ++i)
                if (f[i] >= lo && f[i] <= hi) { s += wa[i]; ++n; }
            return n ? s / n : 0.0;
        }

        void build()
        {
            const double fTop = std::min (20000.0, 0.45 * in.sampleRate);
            for (double x = 20.0; x <= fTop; x *= std::exp2 (1.0 / 24.0))
                f.push_back (x);
            for (double x : f) L.push_back (interp (x, in.freqs, in.levelDb));
            auto sorted = L;
            std::sort (sorted.begin(), sorted.end());
            lMax = sorted[(size_t) (0.98 * (double) (sorted.size() - 1))];
            for (double l : L)
            {
                wa.push_back (smoothstep ((l - (lMax - 55.0)) / 35.0));
                timbreW.push_back (smoothstep ((l - (lMax - 22.0)) / 16.0));
            }
            relevance = perceptualRelevance();
            for (size_t i = 0; i < f.size(); ++i) fitW.push_back (0.12 + 0.88 * (perceptual ? relevance[i] : wa[i]));
            // Las resonancias detectadas pesan más: son el problema concreto que el usuario ve en el análisis.
            for (const auto& fd : in.findings)
                if (fd.type == FindingType::Resonance && fd.severity >= 0.15 && fd.freqLo > 0)
                    for (size_t i = 0; i < f.size(); ++i)
                        if (f[i] >= fd.freqLo / 1.15 && f[i] <= fd.freqHi * 1.15)
                            fitW[i] *= 1.0 + 4.0 * fd.severity;
            dev = localDeviation (L);
        }

        /**
         * Relevancia perceptiva por frecuencia (Fase 5), 0..1.
         * Escala ERB-rate de Glasberg y Moore (1990): E(f) = 21,4·log10(1 + 0,00437·f). Patrón de excitación con
         * dispersión del enmascaramiento de 25 dB/ERB hacia abajo y 10 dB/ERB hacia arriba (valores habituales en
         * los modelos de enmascaramiento simultáneo). Relevancia = sonoridad específica aproximada (E^0,23, Zwicker)
         * × densidad de ERB por octava normalizada (la malla es logarítmica; el oído resuelve en ERB) × cuánto
         * sobresale la señal de lo que enmascaran sus vecinas. Así un valle rodeado de zonas fuertes o una zona
         * muy débil pesan menos que donde se oye el detalle.
         */
        std::vector<double> perceptualRelevance() const
        {
            const size_t n = f.size();
            std::vector<double> erb (n), pw (n), exc (n, 0.0), others (n, 0.0), out (n);
            for (size_t i = 0; i < n; ++i)
            {
                erb[i] = 21.4 * std::log10 (1.0 + 0.00437 * f[i]);
                pw[i] = std::pow (10.0, (L[i] - lMax) / 10.0);
            }
            for (size_t i = 0; i < n; ++i)
                for (size_t j = 0; j < n; ++j)
                {
                    const double dz = erb[i] - erb[j]; // >0: i por encima del enmascarador j
                    const double attDb = dz >= 0 ? 10.0 * dz : 25.0 * -dz;
                    if (attDb > 60.0) continue;
                    const double e = pw[j] * std::pow (10.0, -attDb / 10.0);
                    exc[i] += e;
                    if (std::abs (dz) > 0.5) others[i] += e; // lo que aportan las vecinas (fuera de su propio ERB)
                }
            double maxRel = 1e-30;
            for (size_t i = 0; i < n; ++i)
            {
                const double density = (21.4 / std::log (10.0)) * (0.00437 * f[i] * std::log (2.0)) / (1.0 + 0.00437 * f[i]);
                const double loud = std::pow (exc[i], 0.23);
                const double ownOverMask = 10.0 * std::log10 ((pw[i] + 1e-30) / (others[i] * 0.1 + 1e-30)); // umbral ≈ −10 dB
                const double audible = smoothstep ((ownOverMask + 6.0) / 12.0);
                out[i] = loud * std::sqrt (density) * (0.3 + 0.7 * audible);
                maxRel = std::max (maxRel, out[i]);
            }
            for (size_t i = 0; i < n; ++i)
                out[i] = std::clamp (out[i] / maxRel, 0.0, 1.0) * (wa[i] > 0.02 ? 1.0 : wa[i] / 0.02); // sin señal → sin peso
            return out;
        }

        /** Factor total de una intención: confianza × presencia de señal × necesidad × separación de papeles.
            La separación (que acentúa intenciones cuando dos propuestas quedan iguales) no reamplifica una
            intención que la grabación ya ha atenuado: si el audio dice que sobra, se respeta. */
        double moveFactor (const Move& m, double separationScale) const
        {
            const double need = responsive ? needFactor (m) : 1.0;
            return confScale * presenceGuard (m) * need * (need >= 0.75 ? separationScale : 1.0);
        }

        /** Necesidad de una intención en su zona: si allí ya sobra lo que la intención añadiría, se reduce. */
        double needFactor (const Move& m) const
        {
            double lo = m.freq / 1.4, hi = m.freq * 1.4;
            if (m.type == FT::HighShelf) { lo = m.freq; hi = 20000.0; }
            if (m.type == FT::LowShelf) { lo = 20.0; hi = m.freq; }
            double s = 0, w = 0;
            for (size_t i = 0; i < f.size(); ++i)
                if (f[i] >= lo && f[i] <= hi) { s += wa[i] * dev[i]; w += wa[i]; }
            const double d = w > 0 ? s / w : 0.0; // dB sobre la forma amplia del propio espectro
            const double sign = m.gainDb >= 0 ? 1.0 : -1.0;
            // Solo atenúa (nunca exagera): el banco de pruebas mostró que amplificar hasta ×1,5 aumentaba la
            // intervención en señales sin problemas sin mejorar la corrección.
            return std::clamp (1.0 - sign * d / 4.0, 0.0, 1.0);
        }

        /** Desviación local: nivel menos la mediana en ±1 oct, suavizada a ±1/3 oct. */
        std::vector<double> localDeviation (const std::vector<double>& level) const
        {
            const size_t n = level.size();
            std::vector<double> d (n, 0.0), out (n, 0.0);
            for (size_t i = 0; i < n; ++i)
            {
                const size_t lo = i >= 24 ? i - 24 : 0, hi = std::min (n - 1, i + 24);
                std::vector<double> win (level.begin() + (long) lo, level.begin() + (long) hi + 1);
                std::nth_element (win.begin(), win.begin() + (long) win.size() / 2, win.end());
                d[i] = level[i] - win[win.size() / 2];
            }
            for (size_t i = 0; i < n; ++i)
            {
                const size_t lo = i >= 8 ? i - 8 : 0, hi = std::min (n - 1, i + 8);
                double s = 0;
                for (size_t j = lo; j <= hi; ++j) s += d[j];
                out[i] = s / (double) (hi - lo + 1);
            }
            return out;
        }

        void addShape (std::vector<double>& t, FilterType type, double freq, double gain, double q) const
        {
            if (std::abs (gain) < 0.05) return;
            BandParams b;
            b.enabled = true;
            b.type = type;
            b.freqHz = std::clamp (freq, 20.0, 0.45 * in.sampleRate);
            b.gainDb = gain;
            b.q = q;
            addBandResponseDb (b, f, in.sampleRate, 1.0, t);
        }

        /** Escala de una intención según haya energía en la zona que toca. */
        double presenceGuard (const Move& m) const
        {
            double w;
            if (m.type == FT::HighShelf) w = meanWeight (m.freq, 20000.0);
            else if (m.type == FT::LowShelf) w = meanWeight (20.0, m.freq);
            else w = meanWeight (m.freq / 1.4, m.freq * 1.4);
            return smoothstep (w / 0.6);
        }

        /** Frecuencia de un pasa-altos que no toca la señal (0 = no proponer). */
        double highPassFreq() const
        {
            const auto inst = in.instrument;
            if (family == Family::Bass || family == Family::Mix || inst == Instrument::Kick || inst == Instrument::Toms
                || inst == Instrument::DrumKit || inst == Instrument::Pad || inst == Instrument::Unknown)
                return 0.0;
            double fLow = 0;
            for (size_t i = 0; i < f.size(); ++i)
                if (L[i] >= lMax - 30.0) { fLow = f[i]; break; }
            double fc = 0.5 * fLow;
            if (in.medianF0 > 40.0) fc = std::min (fc, 0.6 * in.medianF0);
            fc = std::min (fc, 200.0);
            return fc >= 30.0 ? fc : 0.0;
        }

        std::vector<double> target (const Role& role, const Look& look) const
        {
            const size_t n = f.size();
            std::vector<double> fix (n, 0.0);
            const double a = role.correction;
            for (const auto& fd : in.findings)
            {
                const double s = 0.5 + 0.5 * fd.severity;
                const double maxCut = role.opt.maxCutDb, maxBoost = role.opt.maxBoostDb;
                switch (fd.type)
                {
                    case FindingType::Resonance:
                    {
                        if (fd.severity < 0.15 || fd.freqLo <= 0) break;
                        const double fc = std::sqrt (fd.freqLo * fd.freqHi);
                        const double q = std::clamp (1.0 / std::log2 (fd.freqHi / fd.freqLo), 2.0, 12.0);
                        addShape (fix, FT::Bell, fc, -std::min (maxCut, 0.75 * fd.valueDb) * a * s, q);
                        break;
                    }
                    case FindingType::BassBuildup:
                        addShape (fix, FT::Bell, 110, -std::min (maxCut, 0.8 * fd.valueDb) * a * s, 0.8); break;
                    case FindingType::LowMidExcess:
                        addShape (fix, FT::Bell, 450, -std::min (maxCut, 0.8 * fd.valueDb) * a * s, 0.9); break;
                    case FindingType::Harshness:
                        addShape (fix, FT::Bell, 3200, -std::min (maxCut, 0.8 * fd.valueDb) * a * s, 1.0); break;
                    case FindingType::LackOfClarity:
                        addShape (fix, FT::Bell, 3000, std::min (maxBoost, 0.35 * std::abs (fd.valueDb)) * a * s, 0.9); break;
                    case FindingType::LackOfAir:
                        addShape (fix, FT::HighShelf, 10000, std::min (maxBoost, 0.3 * std::abs (fd.valueDb)) * a * s, 0.7071); break;
                    case FindingType::Nasal:
                        addShape (fix, FT::Bell, 1150, -std::min (maxCut, 0.7 * fd.valueDb) * a * s, 1.3); break;
                    case FindingType::Brightness:
                        addShape (fix, FT::HighShelf, 6000, -std::min (maxCut, 0.6 * fd.valueDb) * a * s, 0.7071); break;
                    case FindingType::Sibilance:
                        addShape (fix, FT::Bell, 7000, -std::min (3.0, 0.3 * std::max (0.0, fd.valueDb - 6.0)) * a * s, 2.0); break;
                    default: break; // ruido, saturación, dinámica, fase: no se corrigen con ecualización estática
                }
            }

            // Equilibrio: devuelve hacia la forma amplia las zonas que sobresalen más de 2 dB (sin aplanar).
            std::vector<double> t (n, 0.0);
            for (size_t i = 0; i < n; ++i)
            {
                double b = -role.balance * softThreshold (dev[i], 2.0);
                if (b > 0) b = std::min (2.0, 0.6 * b); // rellenar valles con prudencia: suelen ser timbre
                b *= smoothstep ((wa[i] - 0.3) / 0.4);
                const double F = fix[i];
                t[i] = F * b > 0 ? (F > 0 ? std::max (F, b) : std::min (F, b)) : F + b;
            }

            // Intención tonal de la propuesta
            for (const auto& m : look.moves)
                addShape (t, m.type, m.freq, m.gainDb * moveFactor (m, role.moveScale), m.q);

            // No realzar donde no hay señal; respetar los límites del papel
            for (size_t i = 0; i < n; ++i)
            {
                if (t[i] > 0) t[i] *= smoothstep (wa[i] / 0.5);
                t[i] = std::clamp (t[i], -role.opt.maxCutDb, role.opt.maxBoostDb);
            }
            return t;
        }
    };

    std::string describe (const std::vector<BandParams>& bands)
    {
        std::vector<std::pair<double, std::string>> items;
        for (const auto& b : bands)
        {
            std::string s;
            double prio = std::abs (b.gainDb);
            if (b.type == FT::LowCut)
            {
                s = (b.placement == Placement::Side ? "graves en mono por debajo de " : "pasa-altos en ") + fmtHz (b.freqHz);
                prio = 0.5;
            }
            else if (b.type == FT::Bell && b.q >= 4.0 && b.gainDb < 0)
            {
                s = "resonancia en " + fmtHz (b.freqHz);
                bool dup = false;
                for (auto& it : items)
                    if (it.second.rfind (s, 0) == 0) { dup = true; it.first += std::abs (b.gainDb); }
                if (dup) continue;
                s += " (" + fmtDb (b.gainDb) + ")";
            }
            else if (b.type == FT::LowShelf)
                s = fmtDb (b.gainDb) + " por debajo de " + fmtHz (b.freqHz);
            else if (b.type == FT::HighShelf)
                s = fmtDb (b.gainDb) + " por encima de " + fmtHz (b.freqHz);
            else
                s = fmtDb (b.gainDb) + " en " + fmtHz (b.freqHz);
            items.push_back ({ prio, s });
        }
        std::stable_sort (items.begin(), items.end(), [] (const auto& x, const auto& y) { return x.first > y.first; });
        std::string out;
        for (size_t i = 0; i < items.size() && i < 5; ++i)
            out += (i ? ", " : "") + items[i].second;
        if (out.empty()) return "Sin cambios: la señal no necesita corrección con esta intención.";
        out[0] = (char) std::toupper ((unsigned char) out[0]);
        return out + ".";
    }

    double mean (const std::vector<double>& f, const std::vector<double>& v, const std::vector<double>* w, double lo, double hi)
    {
        double s = 0, ws = 0;
        for (size_t i = 0; i < f.size(); ++i)
            if (f[i] >= lo && f[i] <= hi)
            {
                const double wi = w ? std::max (0.05, (*w)[i]) : 1.0;
                s += wi * v[i];
                ws += wi;
            }
        return ws > 0 ? s / ws : 0.0;
    }

    CandidateScores score (const Context& cx, const std::vector<double>& curve, const FitReport& rep, int numBands)
    {
        CandidateScores sc;
        const auto& f = cx.f;
        const size_t n = f.size();

        // Equilibrio: zonas que siguen sobresaliendo de la forma amplia tras aplicar la curva
        std::vector<double> after (n);
        for (size_t i = 0; i < n; ++i) after[i] = cx.L[i] + curve[i];
        const auto dev = cx.localDeviation (after);
        double acc = 0, ws = 0;
        for (size_t i = 0; i < n; ++i)
        {
            const double w = cx.wa[i] > 0.5 ? cx.wa[i] : 0.0;
            const double e = softThreshold (dev[i], 2.0);
            acc += w * e * e;
            ws += w;
        }
        sc.balance = std::clamp (1.0 - std::sqrt (ws > 0 ? acc / ws : 0.0) / 4.0, 0.0, 1.0);

        // Naturalidad: corrección media donde está la energía, complejidad y número de filtros
        double mag = 0, mw = 0;
        for (size_t i = 0; i < n; ++i) { mag += cx.fitW[i] * std::abs (curve[i]); mw += cx.fitW[i]; }
        mag /= std::max (1e-9, mw);
        sc.naturalness = std::clamp (1.0 - mag / 6.0 - 0.15 * std::min (2.0, rep.complexity) - 0.025 * numBands, 0.0, 1.0);

        // Claridad: presencia frente a medios graves, relativa al original
        const double dClar = mean (f, curve, &cx.wa, 2000, 5000) - mean (f, curve, &cx.wa, 200, 500);
        sc.clarity = std::clamp (0.5 + dClar / 8.0, 0.0, 1.0);

        // Transientes (proxy espectral): restar la zona de ataque frente al cuerpo suaviza los golpes
        double atkLo = 2000, atkHi = 6000, bodyLo = 150, bodyHi = 600;
        if (cx.family == Family::Drums) { atkLo = 2000; atkHi = 8000; bodyLo = 60; bodyHi = 300; }
        if (cx.family == Family::Bass) { atkLo = 800; atkHi = 3000; bodyLo = 40; bodyHi = 150; }
        const double dt = mean (f, curve, &cx.wa, atkLo, atkHi) - mean (f, curve, &cx.wa, bodyLo, bodyHi);
        const double p = std::clamp (1.5 * cx.in.percussiveRatio, 0.2, 1.0);
        sc.transients = std::clamp (1.0 - p * std::max (0.0, -dt) / 6.0, 0.0, 1.0);
        return sc;
    }

    std::string fmtDb1 (double g)
    {
        char buf[32];
        std::snprintf (buf, sizeof buf, "%.1f", std::abs (g));
        for (char* p = buf; *p; ++p) if (*p == '.') *p = ',';
        return buf;
    }

    /** Explicaciones derivadas de lo detectado y de lo que la curva hace de verdad (no texto fijo). */
    std::vector<std::string> explain (const Context& cx, const Look& look, const Role& role, const std::vector<double>& curve, int numBands)
    {
        std::vector<std::string> out;
        const auto& f = cx.f;
        auto meanIn = [&] (double lo, double hi)
        {
            double s = 0, w = 0;
            for (size_t i = 0; i < f.size(); ++i)
                if (f[i] >= lo && f[i] <= hi) { const double wi = std::max (0.05, cx.wa[i]); s += wi * curve[i]; w += wi; }
            return w > 0 ? s / w : 0.0;
        };
        auto minIn = [&] (double lo, double hi)
        {
            double m = 0;
            for (size_t i = 0; i < f.size(); ++i) if (f[i] >= lo && f[i] <= hi) m = std::min (m, curve[i]);
            return m;
        };
        for (const auto& fd : cx.in.findings)
        {
            if (fd.severity < 0.15) continue;
            std::string s;
            switch (fd.type)
            {
                case FindingType::Resonance:
                    if (const double d = minIn (fd.freqLo, fd.freqHi); d <= -0.7)
                        s = "Suaviza una resonancia persistente en " + fmtHz (std::sqrt (fd.freqLo * fd.freqHi)) + " (sobresalía "
                            + fmtDb1 (fd.valueDb) + " dB): −" + fmtDb1 (d) + " dB";
                    break;
                case FindingType::LowMidExcess:
                    if (const double d = meanIn (250, 800); d <= -0.7)
                        s = "Reduce la acumulación de medios graves (barro): estaba " + fmtDb1 (fd.valueDb) + " dB por encima de sus vecinas";
                    break;
                case FindingType::BassBuildup:
                    if (const double d = meanIn (60, 250); d <= -0.7)
                        s = "Controla el exceso de graves en 60–250 Hz (+" + fmtDb1 (fd.valueDb) + " dB sobre sus vecinas)";
                    break;
                case FindingType::Harshness:
                    if (const double d = meanIn (2000, 5000); d <= -0.7)
                        s = "Suaviza la dureza en 2–5 kHz sin quitar definición del resto";
                    break;
                case FindingType::Nasal:
                    if (const double d = meanIn (800, 2000); d <= -0.7)
                        s = "Reduce el carácter nasal en 0,8–2 kHz (+" + fmtDb1 (fd.valueDb) + " dB sobre sus vecinas)";
                    break;
                case FindingType::Brightness:
                    if (const double d = meanIn (5000, 10000); d <= -0.7)
                        s = "Atenúa un brillo excesivo y sostenido en 5–10 kHz";
                    break;
                case FindingType::Sibilance:
                    if (const double d = minIn (5000, 10000); d <= -0.7)
                        s = "Atenúa algo la sibilancia (corrección estática; la dinámica llegará con la EQ dinámica)";
                    break;
                case FindingType::LackOfClarity:
                    if (const double d = meanIn (2000, 5000); d >= 0.7)
                        s = "Mejora la definición en 2–5 kHz (estaba " + fmtDb1 (fd.valueDb) + " dB por debajo de sus vecinas)";
                    break;
                case FindingType::LackOfAir:
                    if (const double d = meanIn (10000, 16000); d >= 0.7)
                        s = "Añade aire por encima de 10 kHz, donde faltaba energía";
                    break;
                default: break;
            }
            if (! s.empty()) out.push_back (s);
        }
        // Intención de la propuesta y cómo se adaptó al audio
        for (const auto& m : look.moves)
        {
            const double guard = cx.presenceGuard (m), need = cx.responsive ? cx.needFactor (m) : 1.0;
            const double eff = m.gainDb * cx.moveFactor (m, role.moveScale);
            if (guard < 0.2) continue; // zona sin señal: no aplica
            if (need < 0.35 && std::abs (m.gainDb) >= 1.0)
                out.push_back (std::string (m.gainDb > 0 ? "No realza " : "No recorta ") + (m.type == FT::HighShelf ? "por encima de " : m.type == FT::LowShelf ? "por debajo de " : "en ")
                               + fmtHz (m.freq) + (m.gainDb > 0 ? ": esa zona ya sobresale en esta grabación" : ": esa zona ya está por debajo de sus vecinas"));
            else if (std::abs (eff) >= 0.6
                     && (m.type == FT::HighShelf ? meanIn (m.freq * 1.2, 16000.0) : m.type == FT::LowShelf ? meanIn (30.0, m.freq / 1.2) : meanIn (m.freq / 1.2, m.freq * 1.2))
                                * (eff > 0 ? 1.0 : -1.0) >= 0.4) // solo si la curva final de verdad lo hace
                out.push_back (std::string ("Intención «") + look.name + "»: " + (eff > 0 ? "+" : "−") + fmtDb1 (eff) + " dB "
                               + (m.type == FT::HighShelf ? "por encima de " : m.type == FT::LowShelf ? "por debajo de " : "alrededor de ") + fmtHz (m.freq)
                               + (need < 0.75 ? (m.gainDb > 0 ? " (reducida: esa zona ya sobresale)" : " (reducida: esa zona ya está baja)") : ""));
        }
        // Lo que conserva
        double lowMax = 0, lowW = 0;
        for (size_t i = 0; i < f.size(); ++i)
            if (f[i] >= 80 && f[i] <= 300) { lowMax = std::max (lowMax, std::abs (curve[i])); lowW += cx.wa[i]; }
        if (lowMax < 0.5 && lowW > 10 && numBands > 0)
            out.push_back ("Conserva el cuerpo natural (80–300 Hz sin cambios)");
        if (numBands == 0)
            out.push_back ("No interviene: con esta intención no hay nada que justifique una corrección");
        else if (out.empty())
            out.push_back ("Ajuste leve del equilibrio general: no hay problemas marcados que corregir");
        if (out.size() > 5) out.resize (5);
        return out;
    }

    void makeCandidate (const Context& cx, int k, double moveScale, double correctionScale, Candidate& out, FitReport& rep)
    {
        auto role = roleFor (k);
        role.moveScale *= moveScale;
        role.correction *= correctionScale;
        const auto looks = looksFor (cx.family);
        const auto& look = looks[(size_t) k];

        FitProblem pr;
        pr.sampleRate = cx.in.sampleRate;
        pr.freqs = cx.f;
        pr.targetDb = cx.target (role, look);
        pr.fitWeight = cx.fitW;
        pr.timbreWeight = cx.timbreW;
        // Nunca realzar subgraves: solo consumen margen. En instrumentos sin función de graves, tampoco por
        // debajo de 90 Hz (ahí solo hay ruido de manipulación, efecto de proximidad o retumbe).
        const auto inst = cx.in.instrument;
        const bool lowRole = cx.family == Family::Bass || cx.family == Family::Mix || inst == Instrument::Kick
                             || inst == Instrument::Toms || inst == Instrument::DrumKit || inst == Instrument::Unknown;
        const double boostFloor = lowRole ? 35.0 : 90.0;
        role.opt.allowLowShelfBoost = lowRole;
        for (double fr : cx.f)
            pr.boostCeilingDb.push_back (fr < boostFloor ? 0.0 : role.opt.maxBoostDb);

        // Bandas bloqueadas: su respuesta forma parte de la curva y donde actúan no se corrige nada más
        const auto lockedDb = responseDb (cx.in.lockedBands, cx.f, cx.in.sampleRate);
        bool lockedHighPass = false;
        for (const auto& b : cx.in.lockedBands)
            lockedHighPass |= b.type == FT::LowCut && (b.placement == Placement::Stereo || b.placement == Placement::Mid);
        for (size_t i = 0; i < pr.targetDb.size(); ++i)
            if (std::abs (lockedDb[i]) > 0.5) pr.targetDb[i] = 0.0;

        std::vector<BandParams> fixed;
        int freeBands = std::max (0, cx.in.maxBands);
        if (const double hp = cx.highPassFreq(); hp > 0 && ! lockedHighPass && freeBands > 0)
        {
            BandParams b;
            b.enabled = true;
            b.type = FT::LowCut;
            b.freqHz = hp;
            b.slope = role.hpSlope;
            b.q = 0.7071;
            fixed.push_back (b);
            --freeBands;
        }
        pr.fixedDb = responseDb (fixed, cx.f, cx.in.sampleRate);
        if (! cx.in.lockedBands.empty()) pr.userDb = lockedDb;
        for (size_t i = 0; i < pr.targetDb.size(); ++i)
        {
            pr.fixedDb[i] += lockedDb[i];
            pr.targetDb[i] += pr.fixedDb[i]; // el pasa-altos y las bandas bloqueadas son intencionados
        }
        const bool wantsSideCut = k > 0 && cx.in.stereo
                                  && std::any_of (cx.in.findings.begin(), cx.in.findings.end(),
                                                  [] (const Finding& fd) { return fd.type == FindingType::NarrowStereo && fd.severity > 0.25; });
        role.opt.maxBands = std::min (role.opt.maxBands, freeBands - (wantsSideCut ? 1 : 0));
        auto bands = role.opt.maxBands > 0 ? fitBands (pr, role.opt, &rep) : std::vector<BandParams> {};
        if (role.opt.maxBands <= 0) { rep = {}; }
        bands.insert (bands.begin(), fixed.begin(), fixed.end());

        // Graves con mucho Side: llevarlos a mono (solo B y C, solo estéreo)
        if (wantsSideCut && freeBands > 0)
            for (const auto& fd : cx.in.findings)
                if (fd.type == FindingType::NarrowStereo && fd.severity > 0.25)
                {
                    BandParams b;
                    b.enabled = true;
                    b.type = FT::LowCut;
                    b.placement = Placement::Side;
                    b.freqHz = 150.0;
                    b.slope = 1;
                    b.q = 0.7071;
                    bands.push_back (b);
                }

        out.key = std::string (1, (char) ('A' + k));
        out.name = look.name;
        out.tagline = look.tagline;
        out.description = describe (bands);
        out.bands = {};
        out.numBands = (int) std::min<size_t> (bands.size(), (size_t) kMaxBands);
        for (int i = 0; i < out.numBands; ++i) out.bands[(size_t) i] = bands[(size_t) i];
        out.fitRmsDb = rep.fitRmsDb;
        out.curveDb = responseDb (bands, cx.f, cx.in.sampleRate);
        for (size_t i = 0; i < out.curveDb.size(); ++i) out.curveDb[i] += lockedDb[i]; // lo que se oirá, con lo bloqueado
        out.scores = score (cx, out.curveDb, rep, out.numBands);
        out.reasons = explain (cx, look, role, out.curveDb, out.numBands);
        {
            BandArray all = out.bands;
            int slot = out.numBands;
            for (const auto& b : cx.in.lockedBands) if (slot < kMaxBands) all[(size_t) slot++] = b;
            out.loudnessChangeDb = estimateLoudnessChangeDb (cx.in, all, 1.0);
        }
    }
} // namespace

double estimateLoudnessChangeDb (const SuggestInput& in, const BandArray& bands, double intensity)
{
    if (in.freqs.empty() || in.levelDb.size() != in.freqs.size())
        return 0.0;
    CurveModel model;
    model.set (bands, intensity, in.sampleRate);
    if (! model.anyEnabled())
        return 0.0;
    double num = 0, den = 0;
    const double fTop = std::min (20000.0, 0.49 * in.sampleRate);
    for (size_t i = 0; i < in.freqs.size(); ++i)
    {
        const double fr = in.freqs[i];
        if (fr < 20.0 || fr > fTop) continue;
        const double kw = kWeightingMagnitude (fr);
        const double p = std::pow (10.0, in.levelDb[i] / 10.0) * kw * kw;
        const auto d = model.domains (fr);
        const double g2 = in.stereo ? 0.5 * (d.left * d.left + d.right * d.right) * (0.8 * d.mid * d.mid + 0.2 * d.side * d.side)
                                    : d.mono * d.mono;
        num += p * g2;
        den += p;
    }
    if (! (den > 0) || ! (num > 0)) return 0.0;
    return 10.0 * std::log10 (num / den);
}

double curveDistanceDb (const SuggestInput& in, const std::vector<double>& freqs, const std::vector<double>& a,
                        const std::vector<double>& b)
{
    Context cx (in);
    cx.build();
    double s = 0, ws = 0;
    for (size_t i = 0; i < freqs.size() && i < a.size() && i < b.size(); ++i)
    {
        const double w = 0.12 + 0.88 * cx.weightAt (freqs[i]);
        s += w * (a[i] - b[i]) * (a[i] - b[i]);
        ws += w;
    }
    return ws > 0 ? std::sqrt (s / ws) : 0.0;
}

SuggestInput suggestInputFrom (const AnalysisResult& r, Instrument instrument)
{
    SuggestInput in;
    in.sampleRate = r.sampleRate;
    in.instrument = instrument;
    in.stereo = r.spectrum.stereo;
    in.freqs = r.spectrum.grid.freqs;
    in.levelDb.assign (r.spectrum.smoothDb.begin(), r.spectrum.smoothDb.end());
    in.findings = r.findings;
    in.percussiveRatio = r.spectrum.percussiveRatio;
    in.medianF0 = r.pitch.medianF0;
    return in;
}

CandidateSet generateCandidates (const SuggestInput& input)
{
    const auto t0 = std::chrono::steady_clock::now();
    CandidateSet set;
    if (input.freqs.size() < 8 || input.levelDb.size() != input.freqs.size() || input.sampleRate <= 0)
        return set;
    Context cx (input);
    cx.build();
    set.freqs = cx.f;

    std::array<FitReport, 3> reps;
    std::array<double, 3> moveScale { 1.0, 1.0, 1.0 }, corrScale { 1.0, 1.0, 1.0 };
    for (int k = 0; k < 3; ++k)
        makeCandidate (cx, k, 1.0, 1.0, set.candidates[(size_t) k], reps[(size_t) k]);

    const auto looks = looksFor (cx.family);
    auto distance = [&] (int i, int j)
    { return curveDistanceDb (input, cx.f, set.candidates[(size_t) i].curveDb, set.candidates[(size_t) j].curveDb); };
    // Si dos propuestas quedan casi iguales se separan sus papeles (hasta 3 veces): la más prudente del par
    // corrige menos y la otra acentúa su intención (o, si no tiene intención propia, corrige más).
    for (int round = 0; round < 3; ++round)
    {
        int bi = 0, bj = 1;
        double best = 1e9;
        for (int i = 0; i < 3; ++i)
            for (int j = i + 1; j < 3; ++j)
                if (const double d = distance (i, j); d < best) { best = d; bi = i; bj = j; }
        set.minDistanceDb = best;
        if (best >= 0.8)
            break;
        if (bi == 0) corrScale[0] *= 0.7;
        if (looks[(size_t) bj].moves.empty()) corrScale[(size_t) bj] *= 1.25;
        else moveScale[(size_t) bj] *= 1.5;
        for (int k : { bi, bj })
            makeCandidate (cx, k, moveScale[(size_t) k], corrScale[(size_t) k], set.candidates[(size_t) k], reps[(size_t) k]);
    }
    {
        double m = 1e9;
        for (int i = 0; i < 3; ++i)
            for (int j = i + 1; j < 3; ++j) m = std::min (m, distance (i, j));
        set.minDistanceDb = m;
    }
    // Fase 6: las bandas que corrigen un problema intermitente pasan a ser dinámicas (DynamicsAdvisor)
    if (input.dynamicBands)
        for (auto& c : set.candidates)
            for (auto& a : adviseDynamics (c.bands, c.numBands, input.levelProfile, input.findings, input.resonances))
                c.reasons.push_back (a.reason);
    set.conservative = input.confidence < 0.6;
    set.valid = true;
    set.processingSec = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
    return set;
}

} // namespace prism::analysis
