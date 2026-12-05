#include "rflink/crc32.hpp"
#include "rflink/frame.hpp"

#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace {

void check(bool cond, const char* expr, int line) {
    if (!cond) {
        std::cerr << "Test failed at line " << line << ": " << expr << '\n';
        std::exit(EXIT_FAILURE);
    }
}

#define CHECK(expr) check((expr), #expr, __LINE__)

void test_crc32_vectors() {
    const std::vector<std::uint8_t> empty;
    CHECK(rflink::crc32(empty) == 0x00000000u);

    constexpr std::string_view probe = "123456789";
    const std::span<const std::uint8_t> bytes(
        reinterpret_cast<const std::uint8_t*>(probe.data()), probe.size());
    CHECK(rflink::crc32(bytes) == 0xCBF43926u);
}

void test_frame_roundtrip() {
    rflink::Frame tx;
    tx.type = rflink::FrameType::Data;
    tx.seq = 42;
    tx.payload = {0x10, 0x20, 0x30, 0x40, 0x55};

    const auto wire = tx.encode();
    CHECK(wire.size() == rflink::Frame::kHeaderBits + 5 * 8 + rflink::Frame::kCrcBits);

    const auto rx = rflink::Frame::decode(wire);
    CHECK(rx.has_value());
    CHECK(rx->type == rflink::FrameType::Data);
    CHECK(rx->seq == 42);
    CHECK(rx->payload == tx.payload);

    rflink::Frame ack;
    ack.type = rflink::FrameType::Ack;
    ack.seq = 7;
    const auto ack_rx = rflink::Frame::decode(ack.encode());
    CHECK(ack_rx.has_value());
    CHECK(ack_rx->type == rflink::FrameType::Ack);
    CHECK(ack_rx->seq == 7);
    CHECK(ack_rx->payload.empty());
}

void test_frame_corruption_rejected() {
    rflink::Frame tx;
    tx.type = rflink::FrameType::Data;
    tx.seq = 101;
    tx.payload = {0xAA, 0xBB, 0xCC, 0xDD};

    const auto clean = tx.encode();

    auto bad_sync = clean;
    bad_sync.flip_bit(3);
    CHECK(!rflink::Frame::decode(bad_sync).has_value());

    auto bad_header = clean;
    bad_header.flip_bit(45);
    CHECK(!rflink::Frame::decode(bad_header).has_value());

    auto bad_payload = clean;
    bad_payload.flip_bit(80);
    CHECK(!rflink::Frame::decode(bad_payload).has_value());

    auto bad_crc = clean;
    bad_crc.flip_bit(clean.size() - 1);
    CHECK(!rflink::Frame::decode(bad_crc).has_value());

    rflink::Frame oversized;
    oversized.payload.resize(rflink::Frame::kMaxPayloadSize + 1, 0x00);
    bool threw = false;
    try {
        (void)oversized.encode();
    } catch (const std::invalid_argument&) {
        threw = true;
    }
    CHECK(threw);
}

} // namespace

int main() {
    test_crc32_vectors();
    test_frame_roundtrip();
    test_frame_corruption_rejected();
    std::cout << "frame and crc32 tests passed\n";
    return 0;
}
