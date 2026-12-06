#include "rflink/modulation.hpp"

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <stdexcept>

namespace {

void check(bool cond, const char* expr, int line) {
    if (!cond) {
        std::cerr << "Test failed at line " << line << ": " << expr << '\n';
        std::exit(EXIT_FAILURE);
    }
}

#define CHECK(expr) check((expr), #expr, __LINE__)

void test_bpsk_roundtrip_and_energy() {
    rflink::BitBuffer bits;
    bits.append_bits(0b10110010u, 8);

    const auto syms = rflink::modulate(bits, rflink::Modulation::Bpsk);
    CHECK(syms.size() == 8);

    for (const auto& s : syms) {
        CHECK(std::abs(std::norm(s) - 1.0) < 1e-12);
        CHECK(std::abs(s.imag()) < 1e-12);
    }

    const auto rx = rflink::demodulate(syms, rflink::Modulation::Bpsk);
    CHECK(rx.size() == bits.size());
    CHECK(rx.read_bits(0, 8) == 0b10110010u);
}

void test_qpsk_gray_constellation_and_slicing() {
    // Clockwise order around the unit circle: 00 -> 01 -> 11 -> 10
    rflink::BitBuffer gray_order;
    gray_order.append_bits(0b00'01'11'10u, 8);

    const auto syms = rflink::modulate(gray_order, rflink::Modulation::Qpsk);
    CHECK(syms.size() == 4);

    for (std::size_t i = 0; i < syms.size(); ++i) {
        CHECK(std::abs(std::norm(syms[i]) - 1.0) < 1e-12);

        const auto next = syms[(i + 1) % 4];
        const double dist_sq = std::norm(syms[i] - next);
        CHECK(std::abs(dist_sq - 2.0) < 1e-12);
    }

    std::vector<rflink::Symbol> perturbed = syms;
    perturbed[0] += rflink::Symbol(0.25, -0.15);
    perturbed[1] += rflink::Symbol(-0.10, -0.20);
    perturbed[2] += rflink::Symbol(-0.30, 0.10);
    perturbed[3] += rflink::Symbol(0.15, 0.25);

    const auto rx = rflink::demodulate(perturbed, rflink::Modulation::Qpsk);
    CHECK(rx.read_bits(0, 8) == 0b00'01'11'10u);
}

void test_qpsk_odd_bits_rejected() {
    rflink::BitBuffer odd;
    odd.append_bits(0b101u, 3);

    bool threw = false;
    try {
        (void)rflink::modulate(odd, rflink::Modulation::Qpsk);
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw);
}

} // namespace

int main() {
    test_bpsk_roundtrip_and_energy();
    test_qpsk_gray_constellation_and_slicing();
    test_qpsk_odd_bits_rejected();
    std::cout << "modulation tests passed\n";
    return 0;
}
