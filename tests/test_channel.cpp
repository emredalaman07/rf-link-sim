#include "rflink/channel.hpp"
#include "rflink/frame.hpp"
#include "rflink/hamming.hpp"
#include "rflink/interleaver.hpp"

#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <random>

namespace {

void check(bool cond, const char* expr, int line) {
    if (!cond) {
        std::cerr << "Test failed at line " << line << ": " << expr << '\n';
        std::exit(EXIT_FAILURE);
    }
}

#define CHECK(expr) check((expr), #expr, __LINE__)

std::size_t count_bit_errors(const rflink::BitBuffer& a, const rflink::BitBuffer& b) {
    CHECK(a.size() == b.size());
    std::size_t errs = 0;
    for (std::size_t i = 0; i < a.size(); ++i) {
        if (a.get_bit(i) != b.get_bit(i)) {
            ++errs;
        }
    }
    return errs;
}

void test_awgn_matches_theoretical_ber() {
    constexpr std::size_t kBitCount = 60000;
    std::mt19937 rng(1337u);

    rflink::BitBuffer tx;
    tx.reserve_bits(kBitCount);
    for (std::size_t i = 0; i < kBitCount; ++i) {
        tx.push_bit((rng() & 1u) != 0);
    }

    const auto syms = rflink::modulate(tx, rflink::Modulation::Qpsk);
    const auto noisy = rflink::apply_awgn(syms, 4.0, 2.0, rng);
    const auto rx = rflink::demodulate(noisy, rflink::Modulation::Qpsk);

    const double empirical_ber = static_cast<double>(count_bit_errors(tx, rx)) /
                                 static_cast<double>(kBitCount);
    const double expected_ber = rflink::theoretical_bpsk_qpsk_ber(4.0);

    CHECK(std::abs(empirical_ber - expected_ber) < 0.004);
}

void test_multipath_isi_and_dfe_equalization() {
    rflink::Frame tx;
    tx.type = rflink::FrameType::Data;
    tx.seq = 12;
    tx.payload = {0x52, 0x46, 0x4C, 0x69, 0x6E, 0x6B, 0x32, 0x30};

    const auto bits = tx.encode();
    const auto syms = rflink::modulate(bits, rflink::Modulation::Qpsk);

    const std::array<rflink::MultipathTap, 3> taps{{
        {0, rflink::Symbol(0.90, 0.15)},
        {1, rflink::Symbol(0.60, -0.45)},
        {2, rflink::Symbol(-0.35, 0.30)},
    }};

    const auto distorted = rflink::apply_multipath(syms, taps);

    // Without equalization, severe ISI corrupts the frame
    const auto raw_rx = rflink::demodulate(distorted, rflink::Modulation::Qpsk);
    CHECK(!rflink::Frame::decode(raw_rx).has_value());

    const auto equalized = rflink::equalize_multipath_dfe(distorted, taps, rflink::Modulation::Qpsk);
    const auto clean_rx = rflink::demodulate(equalized, rflink::Modulation::Qpsk);
    const auto decoded = rflink::Frame::decode(clean_rx);
    CHECK(decoded.has_value());
    CHECK(decoded->payload == tx.payload);
}

void test_dsss_defeats_tone_jammer() {
    rflink::Frame tx;
    tx.seq = 5;
    tx.payload = {0xDE, 0xAD, 0xBE, 0xEF, 0x11, 0x22};

    const auto tx_bits = tx.encode();
    const auto tx_syms = rflink::modulate(tx_bits, rflink::Modulation::Qpsk);

    // +7 dB continuous-wave tone jammer breaks unspread QPSK
    const auto jammed_unspread = rflink::apply_tone_jammer(tx_syms, 7.0, 0.25);
    CHECK(!rflink::Frame::decode(rflink::demodulate(jammed_unspread, rflink::Modulation::Qpsk)).has_value());

    rflink::Lfsr tx_pn(7, 0x60u, 0x3Du);
    const auto chips = rflink::dsss_spread(tx_syms, 31, tx_pn);
    const auto jammed_chips = rflink::apply_tone_jammer(chips, 7.0, 0.25);

    rflink::Lfsr rx_pn(7, 0x60u, 0x3Du);
    const auto despread = rflink::dsss_despread(jammed_chips, 31, rx_pn);
    const auto decoded = rflink::Frame::decode(rflink::demodulate(despread, rflink::Modulation::Qpsk));
    CHECK(decoded.has_value());
    CHECK(decoded->payload == tx.payload);
}

void test_fhss_with_fec_survives_subband_jammer() {
    rflink::Frame tx;
    tx.seq = 21;
    tx.payload.resize(32, 0x5Au);

    const auto raw_bits = tx.encode();
    const auto fec_bits = rflink::hamming_encode(raw_bits);

    rflink::BlockInterleaver interleaver(64, 8);
    const auto interleaved = interleaver.interleave(fec_bits);
    const auto syms = rflink::modulate(interleaved, rflink::Modulation::Qpsk);

    std::mt19937 rng(99u);
    const std::array<std::size_t, 1> jammed_band{14};

    // Static link stuck on jammed channel 14 fails completely
    std::vector<rflink::FhssHop> static_link{{14, syms}};
    const auto jammed_static = rflink::apply_fhss_jammer(static_link, jammed_band, 16.0, rng);
    const auto static_fec = rflink::hamming_decode(
        interleaver.deinterleave(rflink::demodulate(jammed_static[0].symbols, rflink::Modulation::Qpsk)));
    CHECK(!rflink::Frame::decode(static_fec.data).has_value());

    // Hopping across 32 channels with interleaving + Hamming heals jammed hops
    rflink::Lfsr tx_pn(7, 0x60u, 0x4Bu);
    const auto hops = rflink::fhss_hop_slow(syms, 32, 2, tx_pn);
    const auto jammed_hops = rflink::apply_fhss_jammer(hops, jammed_band, 16.0, rng);

    rflink::Lfsr rx_pn(7, 0x60u, 0x4Bu);
    const auto rx_syms = rflink::fhss_dehop_slow(jammed_hops, 32, rx_pn);
    const auto rx_interleaved = rflink::demodulate(rx_syms, rflink::Modulation::Qpsk);
    const auto rx_fec = interleaver.deinterleave(rx_interleaved);
    const auto fec_result = rflink::hamming_decode(rx_fec);

    CHECK(fec_result.uncorrectable_blocks == 0);
    const auto decoded = rflink::Frame::decode(fec_result.data);
    CHECK(decoded.has_value());
    CHECK(decoded->payload == tx.payload);
}

} // namespace

int main() {
    test_awgn_matches_theoretical_ber();
    test_multipath_isi_and_dfe_equalization();
    test_dsss_defeats_tone_jammer();
    test_fhss_with_fec_survives_subband_jammer();
    std::cout << "channel and jammer tests passed\n";
    return 0;
}
