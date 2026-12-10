// Ejecutor de pruebas del núcleo DSP + contador global de asignaciones.
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

#include "TestFramework.h"
#include "TestHelpers.h"

namespace prismtest
{
std::atomic<long>& allocationCount()
{
    static std::atomic<long> c { 0 };
    return c;
}
std::atomic<bool>& trackAllocations()
{
    static std::atomic<bool> t { false };
    return t;
}
} // namespace prismtest

void* operator new (std::size_t n)
{
    if (prismtest::trackAllocations().load (std::memory_order_relaxed))
        prismtest::allocationCount().fetch_add (1, std::memory_order_relaxed);
    if (void* p = std::malloc (n == 0 ? 1 : n))
        return p;
    throw std::bad_alloc();
}
void* operator new[] (std::size_t n) { return operator new (n); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete[] (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
void operator delete[] (void* p, std::size_t) noexcept { std::free (p); }
// Variantes nothrow: deben ir al mismo asignador que las anteriores (std::stable_sort, p. ej., usa
// new(nothrow) para su búfer temporal y lo libera con delete); antes quedaban fuera del contador y ASan
// detectaba la mezcla de asignadores.
void* operator new (std::size_t n, const std::nothrow_t&) noexcept
{
    if (prismtest::trackAllocations().load (std::memory_order_relaxed))
        prismtest::allocationCount().fetch_add (1, std::memory_order_relaxed);
    return std::malloc (n == 0 ? 1 : n);
}
void* operator new[] (std::size_t n, const std::nothrow_t& t) noexcept { return operator new (n, t); }
void operator delete (void* p, const std::nothrow_t&) noexcept { std::free (p); }
void operator delete[] (void* p, const std::nothrow_t&) noexcept { std::free (p); }

int main (int argc, char** argv)
{
    const char* filter = argc > 1 ? argv[1] : nullptr;
    int run = 0;
    for (auto& t : prismtest::registry())
    {
        if (filter != nullptr && std::strstr (t.name, filter) == nullptr)
            continue;
        const int before = prismtest::failures();
        std::printf ("[ RUN  ] %s\n", t.name);
        const auto t0 = std::chrono::steady_clock::now();
        t.fn();
        const double ms = std::chrono::duration<double, std::milli> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("[ %s ] %s (%.0f ms)\n", prismtest::failures() == before ? " OK " : "FAIL", t.name, ms);
        ++run;
    }
    std::printf ("\n%d pruebas ejecutadas, %d fallos de aserción\n", run, prismtest::failures());
    return prismtest::failures() == 0 ? 0 : 1;
}
