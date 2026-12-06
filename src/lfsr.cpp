#include "rflink/lfsr.hpp"

#include <bit>
#include <stdexcept>

namespace rflink {

Lfsr::Lfsr(unsigned width, std::uint32_t tap_mask, std::uint32_t seed)
    : width_(width),
      mask_(width == 32 ? 0xFFFFFFFFu : ((1u << width) - 1u)),
      tap_mask_(tap_mask & mask_),
      seed_(seed & mask_),
      state_(seed & mask_) {
    if (width < 2 || width > 32) {
        throw std::invalid_argument("lfsr width must be in [2, 32]");
    }
    if (seed_ == 0 || tap_mask_ == 0) {
        throw std::invalid_argument("lfsr seed and tap_mask must be non-zero");
    }
}

bool Lfsr::next_bit() noexcept {
    const bool out = ((state_ >> (width_ - 1)) & 1u) != 0;
    const std::uint32_t feedback = static_cast<std::uint32_t>(std::popcount(state_ & tap_mask_) & 1);
    state_ = ((state_ << 1) & mask_) | feedback;
    return out;
}

std::uint32_t Lfsr::next_uint(unsigned bits) noexcept {
    std::uint32_t val = 0;
    for (unsigned i = 0; i < bits; ++i) {
        val = (val << 1) | (next_bit() ? 1u : 0u);
    }
    return val;
}

} // namespace rflink
