#include "rflink/frame.hpp"
#include "rflink/crc32.hpp"

#include <span>
#include <stdexcept>

namespace rflink {

namespace {

bool is_valid_frame_type(std::uint8_t raw) noexcept {
    return raw == static_cast<std::uint8_t>(FrameType::Data) ||
           raw == static_cast<std::uint8_t>(FrameType::Ack) ||
           raw == static_cast<std::uint8_t>(FrameType::Nak);
}

} // namespace

BitBuffer Frame::encode() const {
    if (payload.size() > kMaxPayloadSize) {
        throw std::invalid_argument("frame payload exceeds limit");
    }

    BitBuffer body;
    body.reserve_bits(40 + payload.size() * 8);
    body.append_bits(static_cast<std::uint8_t>(type), 8);
    body.append_bits(seq, 16);
    body.append_bits(static_cast<std::uint16_t>(payload.size()), 16);
    body.append_bytes(payload);

    const auto body_bytes = body.to_bytes();
    const std::uint32_t fcs = crc32(body_bytes);

    BitBuffer out;
    out.reserve_bits(kHeaderBits + payload.size() * 8 + kCrcBits);
    out.append_bits(kSyncWord, 32);
    out.append_bytes(body_bytes);
    out.append_bits(fcs, 32);
    return out;
}

std::optional<Frame> Frame::decode(const BitBuffer& bits) {
    if (bits.size() < kHeaderBits + kCrcBits || (bits.size() & 7) != 0) {
        return std::nullopt;
    }

    if (bits.read_bits(0, 32) != kSyncWord) {
        return std::nullopt;
    }

    const auto raw_type = static_cast<std::uint8_t>(bits.read_bits(32, 8));
    if (!is_valid_frame_type(raw_type)) {
        return std::nullopt;
    }

    const auto seq = static_cast<std::uint16_t>(bits.read_bits(40, 16));
    const auto len = static_cast<std::uint16_t>(bits.read_bits(56, 16));
    if (len > kMaxPayloadSize) {
        return std::nullopt;
    }

    const std::size_t expected_bits = kHeaderBits + static_cast<std::size_t>(len) * 8 + kCrcBits;
    if (bits.size() != expected_bits) {
        return std::nullopt;
    }

    const auto raw_bytes = bits.to_bytes();
    const std::span<const std::uint8_t> body_span(raw_bytes.data() + 4, 5 + len);
    const std::uint32_t expected_fcs = crc32(body_span);
    const std::uint32_t received_fcs = bits.read_bits(expected_bits - kCrcBits, 32);

    if (expected_fcs != received_fcs) {
        return std::nullopt;
    }

    Frame frame;
    frame.type = static_cast<FrameType>(raw_type);
    frame.seq = seq;
    frame.payload.assign(body_span.begin() + 5, body_span.end());
    return frame;
}

} // namespace rflink
