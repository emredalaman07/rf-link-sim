#pragma once

#include <cstdint>

namespace rflink {

class Lfsr {
public:
    Lfsr(unsigned width = 7, std::uint32_t tap_mask = 0x60u, std::uint32_t seed = 0x7Fu);

    unsigned width() const noexcept { return width_; }
    std::uint32_t state() const noexcept { return state_; }

    void reset() noexcept { state_ = seed_; }

    bool next_bit() noexcept;
    int next_chip() noexcept { return next_bit() ? 1 : -1; }
    std::uint32_t next_uint(unsigned bits) noexcept;

private:
    unsigned width_;
    std::uint32_t mask_;
    std::uint32_t tap_mask_;
    std::uint32_t seed_;
    std::uint32_t state_;
};

} // namespace rflink
