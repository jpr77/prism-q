// PRISM Q — Ranuras de comparación A/B/C/Original, leídas por el hilo de audio sin bloqueos.
//
// El hilo de propuestas escribe las tres curvas en el banco INACTIVO y después publica, en un único
// atómico, el banco nuevo y la selección. El hilo de audio (y el de diseño del FIR) leen la selección
// y copian la curva del banco publicado. Las cargas ocurren solo cuando se regeneran las propuestas
// (acción del usuario, separadas por segundos); la copia en el lector dura microsegundos, así que un
// lector nunca ve un banco a medio escribir salvo que se carguen dos conjuntos durante esa copia.
#pragma once

#include <array>
#include <atomic>

#include "core/Types.h"

namespace prism
{
class CompareSlots
{
public:
    static constexpr int kOff = -1;
    static constexpr int kOriginal = 0; // 1..3 = propuestas A..C
    static constexpr int kCurrent = 4;  // las bandas actuales (personalizadas), también a igual sonoridad

    /** Hilo de propuestas (único escritor de curvas). */
    void load (const std::array<BandArray, 3>& candidates) noexcept
    {
        // Un solo productor de curvas a la vez (el hilo de propuestas); la selección puede cambiar en paralelo.
        const int next = 1 - bankOf (state.load (std::memory_order_acquire));
        banks[(size_t) next] = candidates;
        int s = state.load (std::memory_order_acquire);
        while (! state.compare_exchange_weak (s, pack (next, selectionOf (s)), std::memory_order_acq_rel)) {}
    }

    /** Hilo de mensajes: -1 apagado, 0 Original, 1..3 propuesta. */
    void select (int selection) noexcept
    {
        int s = state.load (std::memory_order_acquire);
        while (! state.compare_exchange_weak (s, pack (bankOf (s), selection), std::memory_order_acq_rel)) {}
    }

    void setMatchGainDb (int selection, float db) noexcept
    {
        if (selection >= 0 && selection <= 4) match[(size_t) selection].store (db, std::memory_order_relaxed);
    }

    int selection() const noexcept { return selectionOf (state.load (std::memory_order_acquire)); }

    /** Cualquier hilo (wait-free). Copia la curva si la selección es una propuesta (con kCurrent no toca 'bands'). */
    int read (BandArray& bands, float& matchGainDb) const noexcept
    {
        const int s = state.load (std::memory_order_acquire);
        const int sel = selectionOf (s);
        if (sel >= 1 && sel <= 3)
            bands = banks[(size_t) bankOf (s)][(size_t) (sel - 1)];
        matchGainDb = sel >= 0 ? match[(size_t) sel].load (std::memory_order_relaxed) : 0.0f;
        return sel;
    }

private:
    static int pack (int bank, int sel) noexcept { return (bank << 8) | ((sel + 1) & 0xff); }
    static int bankOf (int s) noexcept { return (s >> 8) & 1; }
    static int selectionOf (int s) noexcept { return (s & 0xff) - 1; }

    std::array<std::array<BandArray, 3>, 2> banks {};
    std::array<std::atomic<float>, 5> match {};
    std::atomic<int> state { pack (0, kOff) };
};

} // namespace prism
