#include "rflink/modulation.hpp"

#include <numbers>
#include <stdexcept>

namespace rflink {

std::size_t bits_per_symbol(Modulation scheme) noexcept {
    return scheme == Modulation::Qpsk ? 2 : 1;
}

std::vector<Symbol> modulate(const BitBuffer& bits, Modulation scheme) {
    if (scheme == Modulation::Bpsk) {
        std::vector<Symbol> out;
        out.reserve(bits.size());
        for (std::size_t i = 0; i < bits.size(); ++i) {
            out.emplace_back(bits.get_bit(i) ? 1.0 : -1.0, 0.0);
        }
        return out;
    }

    if ((bits.size() & 1u) != 0) {
        throw std::invalid_argument("qpsk modulation requires an even bit count");
    }

    constexpr double amp = 1.0 / std::numbers::sqrt2;
    std::vector<Symbol> out;
    out.reserve(bits.size() / 2);

    for (std::size_t i = 0; i < bits.size(); i += 2) {
        const double in_phase = bits.get_bit(i) ? amp : -amp;
        const double quad = bits.get_bit(i + 1) ? amp : -amp;
        out.emplace_back(in_phase, quad);
    }
    return out;
}

BitBuffer demodulate(std::span<const Symbol> symbols, Modulation scheme) {
    BitBuffer out;
    out.reserve_bits(symbols.size() * bits_per_symbol(scheme));

    if (scheme == Modulation::Bpsk) {
        for (const Symbol& s : symbols) {
            out.push_bit(s.real() >= 0.0);
        }
        return out;
    }

    for (const Symbol& s : symbols) {
        out.push_bit(s.real() >= 0.0);
        out.push_bit(s.imag() >= 0.0);
    }
    return out;
}

} // namespace rflink
