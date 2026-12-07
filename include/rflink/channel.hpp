#pragma once

#include "rflink/modulation.hpp"
#include "rflink/spread.hpp"

#include <cstddef>
#include <cstdint>
#include <random>
#include <span>
#include <vector>

namespace rflink {

struct MultipathTap {
    std::size_t delay = 0;
    Symbol gain{1.0, 0.0};
};

double theoretical_bpsk_qpsk_ber(double eb_n0_db) noexcept;

std::vector<Symbol> apply_awgn(std::span<const Symbol> signal,
                               double eb_n0_db,
                               double bits_per_sample,
                               std::mt19937& rng);

std::vector<Symbol> apply_multipath(std::span<const Symbol> signal,
                                    std::span<const MultipathTap> taps);

std::vector<Symbol> equalize_multipath_dfe(std::span<const Symbol> received,
                                           std::span<const MultipathTap> taps,
                                           Modulation scheme);

std::vector<Symbol> apply_tone_jammer(std::span<const Symbol> signal,
                                      double jammer_to_signal_db,
                                      double freq_rad_per_sample,
                                      double initial_phase_rad = 0.0);

std::vector<FhssHop> apply_fhss_jammer(std::span<const FhssHop> hops,
                                       std::span<const std::size_t> jammed_channels,
                                       double jammer_to_signal_db,
                                       std::mt19937& rng);

} // namespace rflink
