// Mini framework de pruebas sin dependencias externas.
#pragma once

#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace prismtest
{
struct TestCase
{
    const char* name;
    std::function<void()> fn;
};

inline std::vector<TestCase>& registry()
{
    static std::vector<TestCase> r;
    return r;
}

inline int& failures()
{
    static int f = 0;
    return f;
}

struct Registrar
{
    Registrar (const char* name, std::function<void()> fn) { registry().push_back ({ name, std::move (fn) }); }
};

inline void fail (const char* file, int line, const std::string& msg)
{
    ++failures();
    std::printf ("    FALLO %s:%d: %s\n", file, line, msg.c_str());
}

/** Métrica medida (se imprime siempre; así el informe refleja la ejecución real). */
inline void metric (const char* what, double value, const char* unit)
{
    std::printf ("    · %-58s %14.6g %s\n", what, value, unit);
}
} // namespace prismtest

#define PT_CONCAT2(a, b) a##b
#define PT_CONCAT(a, b) PT_CONCAT2 (a, b)
#define TEST(name)                                                                                        \
    static void name();                                                                                   \
    static prismtest::Registrar PT_CONCAT (reg_, name) (#name, name);                                     \
    static void name()

#define CHECK(cond)                                                                                       \
    do { if (! (cond)) prismtest::fail (__FILE__, __LINE__, "CHECK(" #cond ")"); } while (0)

#define CHECK_LT(a, b)                                                                                    \
    do { const double va_ = (a), vb_ = (b);                                                               \
         if (! (va_ < vb_)) prismtest::fail (__FILE__, __LINE__, std::string (#a " < " #b "  (")         \
                                                  + std::to_string (va_) + " vs " + std::to_string (vb_) + ")"); } while (0)

#define CHECK_NEAR(a, b, tol)                                                                             \
    do { const double va_ = (a), vb_ = (b);                                                               \
         if (! (std::abs (va_ - vb_) <= (tol))) prismtest::fail (__FILE__, __LINE__,                      \
             std::string (#a " ≈ " #b "  (") + std::to_string (va_) + " vs " + std::to_string (vb_) + ")"); } while (0)
