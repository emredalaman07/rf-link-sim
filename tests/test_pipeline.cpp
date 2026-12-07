#include "rflink/link_pipeline.hpp"

#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <vector>

namespace {

void check(bool cond, const char* expr, int line) {
    if (!cond) {
        std::cerr << "Test failed at line " << line << ": " << expr << '\n';
        std::exit(EXIT_FAILURE);
    }
}

#define CHECK(expr) check((expr), #expr, __LINE__)

void test_end_to_end_jammed_multipath_transfer() {
    std::vector<std::uint8_t> payload(1536);
    for (std::size_t i = 0; i < payload.size(); ++i) {
        payload[i] = static_cast<std::uint8_t>((i * 53 + 7) & 0xFFu);
    }

    rflink::LinkConfig cfg;
    cfg.eb_n0_db = 9.0;
    cfg.fhss_channels = 64;
    cfg.jammed_fhss_channels = {4, 18, 33, 51};
    cfg.fhss_jammer_js_db = 16.0;
    cfg.multipath_taps = {
        {0, rflink::Symbol(0.95, 0.08)},
        {1, rflink::Symbol(0.32, -0.20)},
    };
    cfg.seed = 2026u;

    const auto stats = rflink::simulate_link_transfer(payload, cfg);
    CHECK(stats.success);
    CHECK(stats.received_bytes == payload);
    CHECK(stats.total_frames == 24);
    CHECK(stats.fec_corrected_bits > 0);
}

void test_dsss_tone_jammed_transfer() {
    std::vector<std::uint8_t> payload(512, 0xA6u);

    rflink::LinkConfig cfg;
    cfg.enable_fhss = false;
    cfg.enable_dsss = true;
    cfg.dsss_chips = 63;
    cfg.enable_tone_jammer = true;
    cfg.tone_jammer_js_db = 6.0;
    cfg.eb_n0_db = 9.0;
    cfg.seed = 77u;

    const auto stats = rflink::simulate_link_transfer(payload, cfg);
    CHECK(stats.success);
    CHECK(stats.received_bytes == payload);
}

void test_multithreaded_ber_benchmark() {
    constexpr std::array<double, 4> kPoints{0.0, 3.0, 6.0, 9.0};
    const auto res = rflink::run_ber_benchmark(kPoints, 40000, rflink::Modulation::Qpsk, 4);
    CHECK(res.size() == 4);

    for (std::size_t i = 0; i < res.size(); ++i) {
        CHECK(std::abs(res[i].uncoded_ber - res[i].theoretical_ber) < 0.008);
        if (i > 0) {
            CHECK(res[i].uncoded_ber < res[i - 1].uncoded_ber);
        }
    }
    CHECK(res.back().coded_ber <= res.back().uncoded_ber);
}

} // namespace

int main() {
    test_end_to_end_jammed_multipath_transfer();
    test_dsss_tone_jammed_transfer();
    test_multithreaded_ber_benchmark();
    std::cout << "end-to-end link pipeline tests passed\n";
    return 0;
}
