// @component cb11_ports
// @purpose   Abstraktni port pro paralelni beh davek (InlineExecutor, JThreadExecutor, vlastni pool).
// @depends   -
// @thread    any
//
// Core fragmenty L1-L3 nikdy samy nevytvareji vlakna. Kdyz volajici chce paralelizovat
// nezavisle polozky davky (napr. vety v batchi), preda implementaci ExecutorPort.
// V testech se pouziva deterministicky InlineExecutor (1 vlakno, nulova rezie).
#pragma once

#include <cstddef>
#include <functional>

namespace ithaca::cb11 {

class ExecutorPort {
public:
    virtual ~ExecutorPort() = default;

    // Nazev exekutoru (napr. "inline", "jthread").
    virtual const char* name() const noexcept = 0;

    // Pocet pracovnich vlaken (>= 1).
    virtual std::size_t workerCount() const noexcept = 0;

    // Spusti funkci fn(i) pro vsechna i v intervalu [0, count).
    // Volani je blokujici: vraci se az po dokonceni vsech uloh.
    virtual void parallelFor(std::size_t count, const std::function<void(std::size_t)>& fn) const = 0;
};

}  // namespace ithaca::cb11
