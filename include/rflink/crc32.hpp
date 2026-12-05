#pragma once

#include <cstdint>
#include <span>

namespace rflink {

std::uint32_t crc32(std::span<const std::uint8_t> data) noexcept;

} // namespace rflink
