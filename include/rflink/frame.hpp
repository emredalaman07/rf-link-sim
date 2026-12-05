#pragma once

#include "rflink/bit_buffer.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

namespace rflink {

enum class FrameType : std::uint8_t {
    Data = 0x01,
    Ack  = 0x02,
    Nak  = 0x03,
};

struct Frame {
    static constexpr std::uint32_t kSyncWord = 0xD391A72Eu;
    static constexpr std::size_t kMaxPayloadSize = 1024;
    static constexpr std::size_t kHeaderBits = 72;
    static constexpr std::size_t kCrcBits = 32;

    FrameType type = FrameType::Data;
    std::uint16_t seq = 0;
    std::vector<std::uint8_t> payload;

    BitBuffer encode() const;
    static std::optional<Frame> decode(const BitBuffer& bits);
};

} // namespace rflink
