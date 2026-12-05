#include "rflink/crc32.hpp"

#include <array>

namespace rflink {

namespace {

constexpr std::array<std::uint32_t, 256> make_crc32_table() noexcept {
    std::array<std::uint32_t, 256> table{};
    for (std::uint32_t i = 0; i < 256; ++i) {
        std::uint32_t c = i;
        for (int bit = 0; bit < 8; ++bit) {
            if ((c & 1u) != 0) {
                c = (c >> 1) ^ 0xEDB88320u;
            } else {
                c >>= 1;
            }
        }
        table[i] = c;
    }
    return table;
}

constexpr auto kCrcTable = make_crc32_table();

} // namespace

std::uint32_t crc32(std::span<const std::uint8_t> data) noexcept {
    std::uint32_t crc = 0xFFFFFFFFu;
    for (std::uint8_t byte : data) {
        const auto idx = static_cast<std::uint8_t>((crc ^ byte) & 0xFFu);
        crc = (crc >> 8) ^ kCrcTable[idx];
    }
    return crc ^ 0xFFFFFFFFu;
}

} // namespace rflink
