#include "rflink/spread.hpp"

#include <algorithm>
#include <bit>
#include <stdexcept>

namespace rflink {

namespace {

std::size_t next_channel(Lfsr& pn, std::size_t num_channels) {
    if (num_channels <= 1) {
        return 0;
    }
    const auto bits = static_cast<unsigned>(std::bit_width(num_channels - 1));
    return static_cast<std::size_t>(pn.next_uint(bits)) % num_channels;
}

} // namespace

std::vector<Symbol> dsss_spread(std::span<const Symbol> symbols,
                                std::size_t chips_per_symbol,
                                Lfsr& pn) {
    if (chips_per_symbol == 0) {
        throw std::invalid_argument("chips_per_symbol must be non-zero");
    }

    std::vector<Symbol> out;
    out.reserve(symbols.size() * chips_per_symbol);

    for (const Symbol& s : symbols) {
        for (std::size_t c = 0; c < chips_per_symbol; ++c) {
            out.push_back(s * static_cast<double>(pn.next_chip()));
        }
    }
    return out;
}

std::vector<Symbol> dsss_despread(std::span<const Symbol> chips,
                                  std::size_t chips_per_symbol,
                                  Lfsr& pn) {
    if (chips_per_symbol == 0 || (chips.size() % chips_per_symbol) != 0) {
        throw std::invalid_argument("chip count must be a non-zero multiple of chips_per_symbol");
    }

    const std::size_t sym_count = chips.size() / chips_per_symbol;
    const double scale = 1.0 / static_cast<double>(chips_per_symbol);

    std::vector<Symbol> out;
    out.reserve(sym_count);

    for (std::size_t i = 0; i < sym_count; ++i) {
        Symbol acc(0.0, 0.0);
        for (std::size_t c = 0; c < chips_per_symbol; ++c) {
            acc += chips[i * chips_per_symbol + c] * static_cast<double>(pn.next_chip());
        }
        out.push_back(acc * scale);
    }
    return out;
}

std::vector<int> walsh_code(std::size_t order, std::size_t index) {
    if (!std::has_single_bit(order)) {
        throw std::invalid_argument("walsh order must be a power of two");
    }
    if (index >= order) {
        throw std::out_of_range("walsh code index out of range");
    }

    std::vector<int> code(order);
    for (std::size_t c = 0; c < order; ++c) {
        const bool odd_parity = (std::popcount(index & c) & 1) != 0;
        code[c] = odd_parity ? -1 : 1;
    }
    return code;
}

std::vector<Symbol> cdma_spread(std::span<const Symbol> symbols,
                                std::span<const int> code) {
    if (code.empty()) {
        throw std::invalid_argument("cdma code cannot be empty");
    }

    std::vector<Symbol> out;
    out.reserve(symbols.size() * code.size());

    for (const Symbol& s : symbols) {
        for (int chip : code) {
            out.push_back(s * static_cast<double>(chip));
        }
    }
    return out;
}

std::vector<Symbol> cdma_despread(std::span<const Symbol> chips,
                                  std::span<const int> code) {
    if (code.empty() || (chips.size() % code.size()) != 0) {
        throw std::invalid_argument("chip count must be a multiple of cdma code length");
    }

    const std::size_t sym_count = chips.size() / code.size();
    const double scale = 1.0 / static_cast<double>(code.size());

    std::vector<Symbol> out;
    out.reserve(sym_count);

    for (std::size_t i = 0; i < sym_count; ++i) {
        Symbol acc(0.0, 0.0);
        for (std::size_t c = 0; c < code.size(); ++c) {
            acc += chips[i * code.size() + c] * static_cast<double>(code[c]);
        }
        out.push_back(acc * scale);
    }
    return out;
}

std::vector<FhssHop> fhss_hop_slow(std::span<const Symbol> symbols,
                                   std::size_t num_channels,
                                   std::size_t symbols_per_hop,
                                   Lfsr& pn) {
    if (num_channels == 0 || symbols_per_hop == 0) {
        throw std::invalid_argument("num_channels and symbols_per_hop must be non-zero");
    }

    std::vector<FhssHop> hops;
    hops.reserve((symbols.size() + symbols_per_hop - 1) / symbols_per_hop);

    for (std::size_t offset = 0; offset < symbols.size(); offset += symbols_per_hop) {
        const std::size_t chunk = std::min(symbols_per_hop, symbols.size() - offset);
        FhssHop hop;
        hop.channel = next_channel(pn, num_channels);
        hop.symbols.assign(symbols.begin() + static_cast<std::ptrdiff_t>(offset),
                           symbols.begin() + static_cast<std::ptrdiff_t>(offset + chunk));
        hops.push_back(std::move(hop));
    }
    return hops;
}

std::vector<Symbol> fhss_dehop_slow(std::span<const FhssHop> hops,
                                    std::size_t num_channels,
                                    Lfsr& pn) {
    if (num_channels == 0) {
        throw std::invalid_argument("num_channels must be non-zero");
    }

    std::vector<Symbol> out;
    for (const FhssHop& hop : hops) {
        if (hop.channel != next_channel(pn, num_channels)) {
            throw std::runtime_error("fhss hop channel mismatch");
        }
        out.insert(out.end(), hop.symbols.begin(), hop.symbols.end());
    }
    return out;
}

std::vector<FhssHop> fhss_hop_fast(std::span<const Symbol> symbols,
                                   std::size_t num_channels,
                                   std::size_t hops_per_symbol,
                                   Lfsr& pn) {
    if (num_channels == 0 || hops_per_symbol == 0) {
        throw std::invalid_argument("num_channels and hops_per_symbol must be non-zero");
    }

    std::vector<FhssHop> hops;
    hops.reserve(symbols.size() * hops_per_symbol);

    for (const Symbol& s : symbols) {
        for (std::size_t h = 0; h < hops_per_symbol; ++h) {
            FhssHop hop;
            hop.channel = next_channel(pn, num_channels);
            hop.symbols.push_back(s);
            hops.push_back(std::move(hop));
        }
    }
    return hops;
}

std::vector<Symbol> fhss_dehop_fast(std::span<const FhssHop> hops,
                                    std::size_t num_channels,
                                    std::size_t hops_per_symbol,
                                    Lfsr& pn) {
    if (num_channels == 0 || hops_per_symbol == 0 || (hops.size() % hops_per_symbol) != 0) {
        throw std::invalid_argument("invalid fast fhss hop parameters");
    }

    const std::size_t sym_count = hops.size() / hops_per_symbol;
    const double scale = 1.0 / static_cast<double>(hops_per_symbol);

    std::vector<Symbol> out;
    out.reserve(sym_count);

    for (std::size_t i = 0; i < sym_count; ++i) {
        Symbol acc(0.0, 0.0);
        for (std::size_t h = 0; h < hops_per_symbol; ++h) {
            const FhssHop& hop = hops[i * hops_per_symbol + h];
            if (hop.channel != next_channel(pn, num_channels) || hop.symbols.size() != 1) {
                throw std::runtime_error("fast fhss hop sync or payload mismatch");
            }
            acc += hop.symbols[0];
        }
        out.push_back(acc * scale);
    }
    return out;
}

} // namespace rflink
