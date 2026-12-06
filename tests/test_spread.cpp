#include "rflink/lfsr.hpp"
#include "rflink/modulation.hpp"
#include "rflink/spread.hpp"

#include <cstdlib>
#include <iostream>
#include <set>
#include <stdexcept>
#include <vector>

namespace {

void check(bool cond, const char* expr, int line) {
    if (!cond) {
        std::cerr << "Test failed at line " << line << ": " << expr << '\n';
        std::exit(EXIT_FAILURE);
    }
}

#define CHECK(expr) check((expr), #expr, __LINE__)

void test_lfsr_m_sequence() {
    rflink::Lfsr pn(7, 0x60u, 0x01u);
    const std::uint32_t initial = pn.state();

    std::vector<int> chips;
    chips.reserve(127);

    int sum = 0;
    for (int i = 0; i < 127; ++i) {
        if (i > 0) {
            CHECK(pn.state() != initial);
        }
        const int c = pn.next_chip();
        chips.push_back(c);
        sum += c;
    }

    CHECK(pn.state() == initial);
    CHECK(sum == 1);

    for (std::size_t lag = 0; lag < 127; ++lag) {
        int corr = 0;
        for (std::size_t i = 0; i < 127; ++i) {
            corr += chips[i] * chips[(i + lag) % 127];
        }
        if (lag == 0) {
            CHECK(corr == 127);
        } else {
            CHECK(corr == -1);
        }
    }
}

void test_dsss_rejects_narrowband_bias() {
    rflink::BitBuffer tx_bits;
    tx_bits.append_bits(0xA5C3960Fu, 32);

    const auto tx_syms = rflink::modulate(tx_bits, rflink::Modulation::Qpsk);

    rflink::Lfsr tx_pn(7, 0x60u, 0x55u);
    auto chips = rflink::dsss_spread(tx_syms, 31, tx_pn);

    // Constant tone offset strong enough to flip unspread QPSK symbols
    for (auto& c : chips) {
        c += rflink::Symbol(1.5, -1.5);
    }

    rflink::Lfsr rx_pn(7, 0x60u, 0x55u);
    const auto rx_syms = rflink::dsss_despread(chips, 31, rx_pn);
    const auto rx_bits = rflink::demodulate(rx_syms, rflink::Modulation::Qpsk);

    CHECK(rx_bits.read_bits(0, 32) == 0xA5C3960Fu);
}

void test_cdma_multi_user_orthogonality() {
    constexpr std::size_t kOrder = 8;

    for (std::size_t i = 0; i < kOrder; ++i) {
        const auto ci = rflink::walsh_code(kOrder, i);
        for (std::size_t j = 0; j < kOrder; ++j) {
            const auto cj = rflink::walsh_code(kOrder, j);
            int dot = 0;
            for (std::size_t k = 0; k < kOrder; ++k) {
                dot += ci[k] * cj[k];
            }
            CHECK(dot == (i == j ? static_cast<int>(kOrder) : 0));
        }
    }

    rflink::BitBuffer u1_bits, u2_bits, u3_bits;
    u1_bits.append_bits(0xF0CAu, 16);
    u2_bits.append_bits(0x395Au, 16);
    u3_bits.append_bits(0x8E17u, 16);

    const auto c1 = rflink::walsh_code(kOrder, 1);
    const auto c2 = rflink::walsh_code(kOrder, 3);
    const auto c3 = rflink::walsh_code(kOrder, 6);

    const auto s1 = rflink::cdma_spread(rflink::modulate(u1_bits, rflink::Modulation::Qpsk), c1);
    const auto s2 = rflink::cdma_spread(rflink::modulate(u2_bits, rflink::Modulation::Qpsk), c2);
    const auto s3 = rflink::cdma_spread(rflink::modulate(u3_bits, rflink::Modulation::Qpsk), c3);

    std::vector<rflink::Symbol> composite(s1.size());
    for (std::size_t i = 0; i < composite.size(); ++i) {
        composite[i] = s1[i] + s2[i] + s3[i];
    }

    const auto d1 = rflink::demodulate(rflink::cdma_despread(composite, c1), rflink::Modulation::Qpsk);
    const auto d2 = rflink::demodulate(rflink::cdma_despread(composite, c2), rflink::Modulation::Qpsk);
    const auto d3 = rflink::demodulate(rflink::cdma_despread(composite, c3), rflink::Modulation::Qpsk);

    CHECK(d1.read_bits(0, 16) == 0xF0CAu);
    CHECK(d2.read_bits(0, 16) == 0x395Au);
    CHECK(d3.read_bits(0, 16) == 0x8E17u);
}

void test_fhss_slow_and_fast() {
    rflink::BitBuffer bits;
    bits.append_bits(0xCAFEBABEu, 32);
    const auto syms = rflink::modulate(bits, rflink::Modulation::Qpsk);

    rflink::Lfsr tx_pn(7, 0x60u, 0x2Au);
    const auto slow_hops = rflink::fhss_hop_slow(syms, 16, 4, tx_pn);
    CHECK(slow_hops.size() == 4);

    std::set<std::size_t> used_channels;
    for (const auto& h : slow_hops) {
        CHECK(h.channel < 16);
        used_channels.insert(h.channel);
    }
    CHECK(used_channels.size() > 1);

    rflink::Lfsr rx_pn(7, 0x60u, 0x2Au);
    const auto slow_rx = rflink::fhss_dehop_slow(slow_hops, 16, rx_pn);
    CHECK(rflink::demodulate(slow_rx, rflink::Modulation::Qpsk).read_bits(0, 32) == 0xCAFEBABEu);

    tx_pn.reset();
    auto fast_hops = rflink::fhss_hop_fast(syms, 16, 3, tx_pn);
    CHECK(fast_hops.size() == syms.size() * 3);

    // Jam every hop landing on channel 5 with a moderate interferer; 3x diversity recovers symbols
    for (auto& h : fast_hops) {
        if (h.channel == 5) {
            h.symbols[0] = rflink::Symbol(0.0, 0.0);
        }
    }

    rx_pn.reset();
    const auto fast_rx = rflink::fhss_dehop_fast(fast_hops, 16, 3, rx_pn);
    CHECK(rflink::demodulate(fast_rx, rflink::Modulation::Qpsk).read_bits(0, 32) == 0xCAFEBABEu);

    rflink::Lfsr wrong_pn(7, 0x60u, 0x11u);
    bool threw = false;
    try {
        (void)rflink::fhss_dehop_slow(slow_hops, 16, wrong_pn);
    } catch (const std::runtime_error&) {
        threw = true;
    }
    CHECK(threw);
}

} // namespace

int main() {
    test_lfsr_m_sequence();
    test_dsss_rejects_narrowband_bias();
    test_cdma_multi_user_orthogonality();
    test_fhss_slow_and_fast();
    std::cout << "spread spectrum tests passed\n";
    return 0;
}
