#include "rflink/hamming.hpp"

#include <bit>
#include <cstdint>
#include <stdexcept>

namespace rflink {

namespace {

std::uint8_t encode_nibble(std::uint8_t nibble) noexcept {
    const std::uint8_t d1 = (nibble >> 3) & 1u;
    const std::uint8_t d2 = (nibble >> 2) & 1u;
    const std::uint8_t d3 = (nibble >> 1) & 1u;
    const std::uint8_t d4 = nibble & 1u;

    const std::uint8_t p1 = d1 ^ d2 ^ d4;
    const std::uint8_t p2 = d1 ^ d3 ^ d4;
    const std::uint8_t p4 = d2 ^ d3 ^ d4;

    const std::uint8_t body = static_cast<std::uint8_t>(
        (p1 << 7) | (p2 << 6) | (d1 << 5) | (p4 << 4) |
        (d2 << 3) | (d3 << 2) | (d4 << 1));

    const std::uint8_t p0 = static_cast<std::uint8_t>(std::popcount(body) & 1);
    return static_cast<std::uint8_t>(body | p0);
}

} // namespace

BitBuffer hamming_encode(const BitBuffer& data) {
    if ((data.size() & 3u) != 0) {
        throw std::invalid_argument("hamming_encode requires bit count divisible by 4");
    }

    BitBuffer out;
    out.reserve_bits(data.size() * 2);

    for (std::size_t offset = 0; offset < data.size(); offset += 4) {
        const auto nibble = static_cast<std::uint8_t>(data.read_bits(offset, 4));
        out.append_bits(encode_nibble(nibble), 8);
    }
    return out;
}

HammingDecodeResult hamming_decode(const BitBuffer& encoded) {
    if ((encoded.size() & 7u) != 0) {
        throw std::invalid_argument("hamming_decode requires bit count divisible by 8");
    }

    HammingDecodeResult result;
    result.data.reserve_bits(encoded.size() / 2);

    const auto bytes = encoded.to_bytes();
    for (std::uint8_t cw : bytes) {
        const auto b = [cw](int pos) noexcept -> std::uint8_t {
            return static_cast<std::uint8_t>((cw >> (8 - pos)) & 1u);
        };

        const std::uint8_t s1 = b(1) ^ b(3) ^ b(5) ^ b(7);
        const std::uint8_t s2 = b(2) ^ b(3) ^ b(6) ^ b(7);
        const std::uint8_t s4 = b(4) ^ b(5) ^ b(6) ^ b(7);
        const auto syndrome = static_cast<unsigned>(s1 | (s2 << 1) | (s4 << 2));
        const auto overall = static_cast<unsigned>(std::popcount(cw) & 1);

        if (overall == 1u) {
            if (syndrome != 0u) {
                cw ^= static_cast<std::uint8_t>(1u << (8u - syndrome));
            }
            ++result.corrected_bits;
        } else if (syndrome != 0u) {
            ++result.uncorrectable_blocks;
        }

        const std::uint8_t nibble = static_cast<std::uint8_t>(
            (((cw >> 5) & 1u) << 3) |
            (((cw >> 3) & 1u) << 2) |
            (((cw >> 2) & 1u) << 1) |
            ((cw >> 1) & 1u));
        result.data.append_bits(nibble, 4);
    }

    return result;
}

} // namespace rflink
