#include "rflink/link_pipeline.hpp"
#include "rflink/arq.hpp"
#include "rflink/hamming.hpp"
#include "rflink/interleaver.hpp"
#include "rflink/lfsr.hpp"
#include "rflink/spread.hpp"

#include <algorithm>
#include <random>
#include <thread>

namespace rflink {

namespace {

BitBuffer transmit_frame_over_phy(const Frame& frame,
                                  const LinkConfig& cfg,
                                  std::uint32_t hop_seed,
                                  std::mt19937& rng,
                                  LinkTransferStats& stats) {
    BitBuffer tx_bits = frame.encode();
    BlockInterleaver interleaver(cfg.interleaver_rows, 8);

    if (cfg.enable_fec) {
        tx_bits = interleaver.interleave(hamming_encode(tx_bits));
    }

    std::vector<Symbol> symbols = modulate(tx_bits, cfg.modulation);
    double bits_per_sample = static_cast<double>(bits_per_symbol(cfg.modulation));

    const std::uint32_t pn_seed = ((hop_seed * 2654435761u) % 32766u) + 1u;
    if (cfg.enable_dsss) {
        Lfsr tx_pn(15, 0x6000u, pn_seed);
        symbols = dsss_spread(symbols, cfg.dsss_chips, tx_pn);
        bits_per_sample /= static_cast<double>(cfg.dsss_chips);
    }

    if (cfg.enable_fhss) {
        Lfsr tx_hop_pn(15, 0x6000u, pn_seed);
        auto hops = fhss_hop_slow(symbols, cfg.fhss_channels, cfg.fhss_symbols_per_hop, tx_hop_pn);

        if (!cfg.multipath_taps.empty()) {
            for (FhssHop& h : hops) {
                h.symbols = apply_multipath(h.symbols, cfg.multipath_taps);
            }
        }
        if (!cfg.jammed_fhss_channels.empty()) {
            hops = apply_fhss_jammer(hops, cfg.jammed_fhss_channels, cfg.fhss_jammer_js_db, rng);
        }
        for (FhssHop& h : hops) {
            h.symbols = apply_awgn(h.symbols, cfg.eb_n0_db, bits_per_sample, rng);
            if (!cfg.multipath_taps.empty() && cfg.enable_dfe && !cfg.enable_dsss) {
                h.symbols = equalize_multipath_dfe(h.symbols, cfg.multipath_taps, cfg.modulation);
            }
        }

        Lfsr rx_hop_pn(15, 0x6000u, pn_seed);
        symbols = fhss_dehop_slow(hops, cfg.fhss_channels, rx_hop_pn);
    } else {
        if (!cfg.multipath_taps.empty()) {
            symbols = apply_multipath(symbols, cfg.multipath_taps);
        }
        if (cfg.enable_tone_jammer) {
            symbols = apply_tone_jammer(symbols, cfg.tone_jammer_js_db, 0.23);
        }
        symbols = apply_awgn(symbols, cfg.eb_n0_db, bits_per_sample, rng);
        if (!cfg.multipath_taps.empty() && cfg.enable_dfe && !cfg.enable_dsss) {
            symbols = equalize_multipath_dfe(symbols, cfg.multipath_taps, cfg.modulation);
        }
    }

    if (cfg.enable_dsss) {
        Lfsr rx_pn(15, 0x6000u, pn_seed);
        symbols = dsss_despread(symbols, cfg.dsss_chips, rx_pn);
        if (!cfg.multipath_taps.empty() && cfg.enable_dfe) {
            symbols = equalize_multipath_dfe(symbols, cfg.multipath_taps, cfg.modulation);
        }
    }

    BitBuffer rx_bits = demodulate(symbols, cfg.modulation);
    if (cfg.enable_fec) {
        const BitBuffer deinterleaved = interleaver.deinterleave(rx_bits);
        HammingDecodeResult fec = hamming_decode(deinterleaved);
        stats.fec_corrected_bits += fec.corrected_bits;
        stats.fec_uncorrectable_blocks += fec.uncorrectable_blocks;
        rx_bits = std::move(fec.data);
    }

    return rx_bits;
}

std::size_t count_errors(const BitBuffer& a, const BitBuffer& b) {
    std::size_t errs = 0;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (a.get_bit(i) != b.get_bit(i)) {
            ++errs;
        }
    }
    return errs;
}

BerPoint evaluate_single_snr(double eb_n0_db,
                             std::size_t bit_count,
                             Modulation scheme,
                             std::uint32_t seed) {
    const std::size_t aligned_bits = ((bit_count + 7u) / 8u) * 8u;
    std::mt19937 rng(seed);

    BitBuffer tx;
    tx.reserve_bits(aligned_bits);
    for (std::size_t i = 0; i < aligned_bits; ++i) {
        tx.push_bit((rng() & 1u) != 0);
    }

    const double bps = static_cast<double>(bits_per_symbol(scheme));

    const auto uncoded_syms = modulate(tx, scheme);
    const auto uncoded_noisy = apply_awgn(uncoded_syms, eb_n0_db, bps, rng);
    const auto uncoded_rx = demodulate(uncoded_noisy, scheme);
    const double uncoded_ber = static_cast<double>(count_errors(tx, uncoded_rx)) /
                               static_cast<double>(aligned_bits);

    BlockInterleaver interleaver(32, 8);
    const auto coded_tx = interleaver.interleave(hamming_encode(tx));
    const auto coded_syms = modulate(coded_tx, scheme);
    const auto coded_noisy = apply_awgn(coded_syms, eb_n0_db, bps, rng);
    const auto coded_demod = demodulate(coded_noisy, scheme);
    const auto coded_rx = hamming_decode(interleaver.deinterleave(coded_demod)).data;
    const double coded_ber = static_cast<double>(count_errors(tx, coded_rx)) /
                             static_cast<double>(aligned_bits);

    BerPoint pt;
    pt.eb_n0_db = eb_n0_db;
    pt.theoretical_ber = theoretical_bpsk_qpsk_ber(eb_n0_db);
    pt.uncoded_ber = uncoded_ber;
    pt.coded_ber = coded_ber;
    return pt;
}

} // namespace

LinkTransferStats simulate_link_transfer(std::span<const std::uint8_t> payload,
                                         const LinkConfig& cfg) {
    ArqSender sender(cfg.arq_window, cfg.arq_timeout_ticks, cfg.frame_chunk_bytes);
    ArqReceiver receiver(cfg.arq_window);
    sender.enqueue_bytes(payload);

    std::mt19937 rng(cfg.seed);
    LinkTransferStats stats;
    std::uint32_t tx_counter = 1;

    for (std::uint64_t tick = 0; tick < cfg.max_arq_ticks && !sender.all_acked(); ++tick) {
        const auto frames = sender.poll_outgoing(tick);
        for (const Frame& f : frames) {
            const BitBuffer rx_wire = transmit_frame_over_phy(
                f, cfg, cfg.seed + tx_counter++, rng, stats);
            const auto ctrls = receiver.on_receive_bits(rx_wire);
            for (const Frame& ctrl : ctrls) {
                sender.on_control_frame(ctrl);
            }
        }
    }

    stats.received_bytes = receiver.delivered_bytes();
    stats.total_frames = sender.total_frames();
    stats.total_transmissions = sender.total_transmissions();
    stats.retransmissions = sender.retransmissions();
    stats.crc_failures = receiver.corrupted_frames();
    stats.success = sender.all_acked() &&
                    stats.received_bytes.size() == payload.size() &&
                    std::equal(stats.received_bytes.begin(), stats.received_bytes.end(), payload.begin());
    return stats;
}

std::vector<BerPoint> run_ber_benchmark(std::span<const double> eb_n0_points_db,
                                        std::size_t bits_per_point,
                                        Modulation scheme,
                                        unsigned num_threads) {
    std::vector<BerPoint> results(eb_n0_points_db.size());
    if (eb_n0_points_db.empty()) {
        return results;
    }

    unsigned workers = num_threads;
    if (workers == 0) {
        workers = std::thread::hardware_concurrency();
        if (workers == 0) {
            workers = 2;
        }
    }
    workers = std::min<unsigned>(workers, static_cast<unsigned>(eb_n0_points_db.size()));

    std::vector<std::thread> pool;
    pool.reserve(workers);

    for (unsigned t = 0; t < workers; ++t) {
        pool.emplace_back([&, t]() {
            for (std::size_t idx = t; idx < eb_n0_points_db.size(); idx += workers) {
                const auto seed = static_cast<std::uint32_t>(10007u + idx * 7919u);
                results[idx] = evaluate_single_snr(
                    eb_n0_points_db[idx], bits_per_point, scheme, seed);
            }
        });
    }

    for (std::thread& th : pool) {
        th.join();
    }
    return results;
}

} // namespace rflink
