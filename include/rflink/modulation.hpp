#pragma once

#include "rflink/bit_buffer.hpp"

#include <complex>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace rflink {

using Symbol = std::complex<double>;

enum class Modulation : std::uint8_t {
    Bpsk,
    Qpsk,
};

std::size_t bits_per_symbol(Modulation scheme) noexcept;
std::vector<Symbol> modulate(const BitBuffer& bits, Modulation scheme);
BitBuffer demodulate(std::span<const Symbol> symbols, Modulation scheme);

} // namespace rflink
