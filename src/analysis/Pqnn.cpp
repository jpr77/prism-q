#include "Pqnn.h"

#include <cstring>
#include <fstream>
#include <iterator>

namespace prism::analysis
{
namespace
{
    struct Reader
    {
        const uint8_t* p;
        const uint8_t* end;
        bool ok = true;

        bool need (size_t n) { if ((size_t) (end - p) < n) ok = false; return ok; }
        uint32_t u32()
        {
            if (! need (4)) return 0;
            uint32_t v;
            std::memcpy (&v, p, 4); // el formato es little-endian, igual que x86-64/ARM64
            p += 4;
            return v;
        }
        std::string str (uint32_t n)
        {
            if (! need (n)) return {};
            std::string s ((const char*) p, n);
            p += n;
            return s;
        }
    };
} // namespace

bool PqnnFile::parse (const void* data, size_t size)
{
    tensors.clear();
    labels.clear();
    Reader r { (const uint8_t*) data, (const uint8_t*) data + size };
    if (size < 12 || std::memcmp (data, "PQNN", 4) != 0)
        return false;
    r.p += 4;
    if (r.u32() != 1)
        return false;
    const uint32_t count = r.u32();
    for (uint32_t i = 0; i < count && r.ok; ++i)
    {
        const auto name = r.str (r.u32());
        Tensor t;
        const uint32_t nd = r.u32();
        if (nd > 8) return false;
        size_t total = 1;
        for (uint32_t d = 0; d < nd; ++d)
        {
            t.dims.push_back (r.u32());
            total *= t.dims.back();
        }
        if (! r.need (total * 4)) return false;
        t.data.resize (total);
        std::memcpy (t.data.data(), r.p, total * 4);
        r.p += total * 4;
        tensors.emplace (name, std::move (t));
    }
    const uint32_t nl = r.u32();
    for (uint32_t i = 0; i < nl && r.ok; ++i)
        labels.push_back (r.str (r.u32()));
    return r.ok;
}

const Tensor* PqnnFile::find (const std::string& name) const
{
    const auto it = tensors.find (name);
    return it == tensors.end() ? nullptr : &it->second;
}

std::vector<uint8_t> readFileBytes (const std::string& path)
{
    std::ifstream f (path, std::ios::binary);
    return { std::istreambuf_iterator<char> (f), std::istreambuf_iterator<char>() };
}

} // namespace prism::analysis
