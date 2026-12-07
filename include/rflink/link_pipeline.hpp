#pragma once

#include "rflink/channel.hpp"
#include "rflink/modulation.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace rflink {

struct LinkConfig {
    Modulation modulation = Modulation::Qpsk;
    bool enable_fec = true;
    std::size_t interleaver_rows = 64;

    bool enable_dsss = false;
    std::size_t dsss_chips = 63;

    bool enable_fhss = true;
    std::size_t fhss_channels = 64;
    std::size_t fhss_symbols_per_hop = 2;

    double eb_n0_db = 9.0;
    std::vector<MultipathTap> multipath_taps;
    bool enable_dfe = true;

    bool enable_tone_jammer = false;
    double tone_jammer_js_db = 7.0;

    std::vector<std::size_t> jammed_fhss_channels;
    double fhss_jammer_js_db = 16.0;

    std::size_t arq_window = 4;
    std::uint64_t arq_timeout_ticks = 3;
    std::size_t frame_chunk_bytes = 64;
    std::size_t max_arq_ticks = 2000;
    std::uint32_t seed = 42;
};

struct LinkTransferStats {
    std::vector<std::uint8_t> received_bytes;
    bool success = false;
    std::size_t total_frames = 0;
    std::size_t total_transmissions = 0;
    std::size_t retransmissions = 0;
    std::size_t crc_failures = 0;
    std::size_t fec_corrected_bits = 0;
    std::size_t fec_uncorrectable_blocks = 0;
};

struct BerPoint {
    double eb_n0_db = 0.0;
    double theoretical_ber = 0.0;
    double uncoded_ber = 0.0;
    double coded_ber = 0.0;
};

LinkTransferStats simulate_link_transfer(std::span<const std::uint8_t> payload,
                                         const LinkConfig& cfg);

std::vector<BerPoint> run_ber_benchmark(std::span<const double> eb_n0_points_db,
                                        std::size_t bits_per_point,
                                        Modulation scheme = Modulation::Qpsk,
                                        unsigned num_threads = 0);

} // namespace rflink
