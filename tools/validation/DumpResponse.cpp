// Vuelca la respuesta analítica del motor (CSV) para validarla con SciPy (validate_filters.py).
#include <cmath>
#include <cstdio>

#include "core/Svf.h"

using namespace prism;

int main()
{
    std::printf ("case,type,fs,f0,gain,q,slope,f,mag_db,phase_rad\n");
    const double rates[] = { 44100.0, 48000.0, 96000.0 };
    int id = 0;
    for (double fs : rates)
        for (int t = 0; t < (int) FilterType::Count; ++t)
            for (double f0 : { 60.0, 1000.0, 12000.0 })
                for (double q : { 0.5, 0.7071067811865476, 3.0 })
                    for (int slope : { 0, 1, 3, 5 })
                    {
                        const bool cut = t == (int) FilterType::LowCut || t == (int) FilterType::HighCut;
                        if (! cut && slope != 1)
                            continue;
                        BandParams p;
                        p.enabled = true; p.type = (FilterType) t; p.freqHz = f0; p.gainDb = 7.5; p.q = q; p.slope = slope;
                        BandDesign d;
                        designBand (p, 1.0, fs, d);
                        for (int i = 0; i < 200; ++i)
                        {
                            const double f = 20.0 * std::pow (0.49 * fs / 20.0, i / 199.0);
                            const auto h = d.response (2.0 * 3.14159265358979323846 * f / fs);
                            std::printf ("%d,%d,%.1f,%.6f,%.3f,%.17g,%d,%.10g,%.17g,%.17g\n", id, t, fs, f0, p.gainDb, q, slope, f,
                                         20.0 * std::log10 (std::abs (h)), std::arg (h));
                        }
                        ++id;
                    }
    return 0;
}
