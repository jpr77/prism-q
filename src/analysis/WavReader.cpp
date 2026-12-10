#include "WavReader.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <fstream>

namespace prism::analysis
{
bool readWav (const std::string& path, std::vector<float>& l, std::vector<float>& r, double& fs)
{
    std::ifstream f (path, std::ios::binary);
    char id[4];
    uint32_t size;
    f.read (id, 4); f.read ((char*) &size, 4); f.read (id, 4);
    if (std::strncmp (id, "WAVE", 4) != 0) return false;
    uint16_t fmt = 0, ch = 0, bits = 0;
    uint32_t rate = 0;
    while (f.read (id, 4) && f.read ((char*) &size, 4))
    {
        if (std::strncmp (id, "fmt ", 4) == 0)
        {
            std::vector<char> b (size);
            f.read (b.data(), size);
            std::memcpy (&fmt, &b[0], 2); std::memcpy (&ch, &b[2], 2); std::memcpy (&rate, &b[4], 4); std::memcpy (&bits, &b[14], 2);
            if (fmt == 0xFFFE && size >= 26) std::memcpy (&fmt, &b[24], 2);
        }
        else if (std::strncmp (id, "data", 4) == 0)
        {
            std::vector<unsigned char> b (size);
            f.read ((char*) b.data(), size);
            const int bps = bits / 8;
            const size_t frames = size / (size_t) (bps * ch);
            l.resize (frames); if (ch > 1) r.resize (frames);
            for (size_t i = 0; i < frames; ++i)
                for (int c = 0; c < std::min<int> (ch, 2); ++c)
                {
                    const unsigned char* p = &b[(i * ch + (size_t) c) * (size_t) bps];
                    float v = 0;
                    if (fmt == 3 && bits == 32) std::memcpy (&v, p, 4);
                    else if (bits == 16) v = (float) (int16_t) (p[0] | p[1] << 8) / 32768.0f;
                    else if (bits == 24) v = (float) ((int32_t) ((uint32_t) p[0] << 8 | (uint32_t) p[1] << 16 | (uint32_t) p[2] << 24) >> 8) / 8388608.0f;
                    (c == 0 ? l : r)[i] = v;
                }
            fs = rate;
            return true;
        }
        else f.seekg (size + (size & 1), std::ios::cur);
    }
    return false;
}


} // namespace prism::analysis
