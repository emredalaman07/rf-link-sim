#pragma once

#include "rflink/lfsr.hpp"
#include "rflink/modulation.hpp"

#include <cstddef>
#include <span>
#include <vector>

namespace rflink {

struct FhssHop {
    std::size_t channel = 0;
    std::vector<Symbol> symbols;
};

std::vector<Symbol> dsss_spread(std::span<const Symbol> symbols,
                                std::size_t chips_per_symbol,
                                Lfsr& pn);

std::vector<Symbol> dsss_despread(std::span<const Symbol> chips,
                                  std::size_t chips_per_symbol,
                                  Lfsr& pn);

std::vector<int> walsh_code(std::size_t order, std::size_t index);

std::vector<Symbol> cdma_spread(std::span<const Symbol> symbols,
                                std::span<const int> code);

std::vector<Symbol> cdma_despread(std::span<const Symbol> chips,
                                  std::span<const int> code);

std::vector<FhssHop> fhss_hop_slow(std::span<const Symbol> symbols,
                                   std::size_t num_channels,
                                   std::size_t symbols_per_hop,
                                   Lfsr& pn);

std::vector<Symbol> fhss_dehop_slow(std::span<const FhssHop> hops,
                                    std::size_t num_channels,
                                    Lfsr& pn);

std::vector<FhssHop> fhss_hop_fast(std::span<const Symbol> symbols,
                                   std::size_t num_channels,
                                   std::size_t hops_per_symbol,
                                   Lfsr& pn);

std::vector<Symbol> fhss_dehop_fast(std::span<const FhssHop> hops,
                                    std::size_t num_channels,
                                    std::size_t hops_per_symbol,
                                    Lfsr& pn);

} // namespace rflink
