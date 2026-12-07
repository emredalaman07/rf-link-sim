#include "rflink/channel.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace rflink {

namespace {

Symbol slice_hard(const Symbol& s, Modulation scheme) noexcept {
    if (scheme == Modulation::Bpsk) {
        return Symbol(s.real() >= 0.0 ? 1.0 : -1.0, 0.0);
    }
    constexpr double amp = 1.0 / std::numbers::sqrt2;
    return Symbol(s.real() >= 0.0 ? amp : -amp,
                  s.imag() >= 0.0 ? amp : -amp);
}

} // namespace

double theoretical_bpsk_qpsk_ber(double eb_n0_db) noexcept {
    const double eb_n0_lin = std::pow(10.0, eb_n0_db / 10.0);
    return 0.5 * std::erfc(std::sqrt(eb_n0_lin));
}

std::vector<Symbol> apply_awgn(std::span<const Symbol> signal,
                               double eb_n0_db,
                               double bits_per_sample,
                               std::mt19937& rng) {
    if (bits_per_sample <= 0.0) {
        throw std::invalid_argument("bits_per_sample must be positive");
    }

    const double eb_n0_lin = std::pow(10.0, eb_n0_db / 10.0);
    const double sigma = std::sqrt(1.0 / (2.0 * bits_per_sample * eb_n0_lin));
    std::normal_distribution<double> dist(0.0, sigma);

    std::vector<Symbol> out;
    out.reserve(signal.size());
    for (const Symbol& s : signal) {
        out.emplace_back(s.real() + dist(rng), s.imag() + dist(rng));
    }
    return out;
}

std::vector<Symbol> apply_multipath(std::span<const Symbol> signal,
                                    std::span<const MultipathTap> taps) {
    if (taps.empty()) {
        throw std::invalid_argument("multipath taps cannot be empty");
    }

    std::vector<Symbol> out(signal.size(), Symbol(0.0, 0.0));
    for (std::size_t n = 0; n < signal.size(); ++n) {
        Symbol acc(0.0, 0.0);
        for (const MultipathTap& tap : taps) {
            if (n >= tap.delay) {
                acc += tap.gain * signal[n - tap.delay];
            }
        }
        out[n] = acc;
    }
    return out;
}

std::vector<Symbol> equalize_multipath_dfe(std::span<const Symbol> received,
                                           std::span<const MultipathTap> taps,
                                           Modulation scheme) {
    Symbol main_gain(0.0, 0.0);
    bool found_main = false;
    for (const MultipathTap& tap : taps) {
        if (tap.delay == 0) {
            main_gain += tap.gain;
            found_main = true;
        }
    }
    if (!found_main || std::norm(main_gain) < 1e-18) {
        throw std::invalid_argument("dfe requires a non-zero zero-delay tap");
    }

    std::vector<Symbol> equalized(received.size());
    std::vector<Symbol> decisions(received.size());

    for (std::size_t n = 0; n < received.size(); ++n) {
        Symbol isi(0.0, 0.0);
        for (const MultipathTap& tap : taps) {
            if (tap.delay > 0 && n >= tap.delay) {
                isi += tap.gain * decisions[n - tap.delay];
            }
        }
        const Symbol cleaned = (received[n] - isi) / main_gain;
        equalized[n] = cleaned;
        decisions[n] = slice_hard(cleaned, scheme);
    }
    return equalized;
}

std::vector<Symbol> apply_tone_jammer(std::span<const Symbol> signal,
                                      double jammer_to_signal_db,
                                      double freq_rad_per_sample,
                                      double initial_phase_rad) {
    const double js_lin = std::pow(10.0, jammer_to_signal_db / 10.0);
    const double amp = std::sqrt(js_lin);

    std::vector<Symbol> out;
    out.reserve(signal.size());
    for (std::size_t n = 0; n < signal.size(); ++n) {
        const double phase = initial_phase_rad + freq_rad_per_sample * static_cast<double>(n);
        out.push_back(signal[n] + std::polar(amp, phase));
    }
    return out;
}

std::vector<FhssHop> apply_fhss_jammer(std::span<const FhssHop> hops,
                                       std::span<const std::size_t> jammed_channels,
                                       double jammer_to_signal_db,
                                       std::mt19937& rng) {
    const double js_lin = std::pow(10.0, jammer_to_signal_db / 10.0);
    const double sigma = std::sqrt(js_lin / 2.0);
    std::normal_distribution<double> dist(0.0, sigma);

    std::vector<FhssHop> out(hops.begin(), hops.end());
    for (FhssHop& hop : out) {
        const bool is_jammed = std::find(
            jammed_channels.begin(), jammed_channels.end(), hop.channel) != jammed_channels.end();
        if (!is_jammed) {
            continue;
        }
        for (Symbol& s : hop.symbols) {
            s += Symbol(dist(rng), dist(rng));
        }
    }
    return out;
}

} // namespace rflink
