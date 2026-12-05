#include "rflink/frame.hpp"
#include "rflink/hamming.hpp"
#include "rflink/interleaver.hpp"

#include <cstdlib>
#include <iostream>
#include <vector>

namespace {

void check(bool cond, const char* expr, int line) {
    if (!cond) {
        std::cerr << "Test failed at line " << line << ": " << expr << '\n';
        std::exit(EXIT_FAILURE);
    }
}

#define CHECK(expr) check((expr), #expr, __LINE__)

void test_hamming_single_bit_correction() {
    for (std::uint32_t nibble = 0; nibble < 16; ++nibble) {
        rflink::BitBuffer src;
        src.append_bits(nibble, 4);

        const auto clean = rflink::hamming_encode(src);
        CHECK(clean.size() == 8);

        const auto clean_dec = rflink::hamming_decode(clean);
        CHECK(clean_dec.corrected_bits == 0);
        CHECK(clean_dec.uncorrectable_blocks == 0);
        CHECK(clean_dec.data.read_bits(0, 4) == nibble);

        for (std::size_t bit = 0; bit < 8; ++bit) {
            auto noisy = clean;
            noisy.flip_bit(bit);

            const auto dec = rflink::hamming_decode(noisy);
            CHECK(dec.corrected_bits == 1);
            CHECK(dec.uncorrectable_blocks == 0);
            CHECK(dec.data.read_bits(0, 4) == nibble);
        }
    }
}

void test_hamming_double_bit_detection() {
    rflink::BitBuffer src;
    src.append_bits(0b1011u, 4);
    const auto clean = rflink::hamming_encode(src);

    for (std::size_t i = 0; i < 8; ++i) {
        for (std::size_t j = i + 1; j < 8; ++j) {
            auto corrupted = clean;
            corrupted.flip_bit(i);
            corrupted.flip_bit(j);

            const auto dec = rflink::hamming_decode(corrupted);
            CHECK(dec.corrected_bits == 0);
            CHECK(dec.uncorrectable_blocks == 1);
        }
    }
}

void test_interleaver_roundtrip() {
    rflink::BlockInterleaver interleaver(8, 8);

    for (std::size_t len : {0u, 5u, 24u, 64u, 149u}) {
        rflink::BitBuffer orig;
        for (std::size_t i = 0; i < len; ++i) {
            orig.push_bit(((i * 7 + 3) % 5) < 2);
        }

        const auto mixed = interleaver.interleave(orig);
        CHECK(mixed.size() == orig.size());

        const auto restored = interleaver.deinterleave(mixed);
        CHECK(restored.size() == orig.size());
        for (std::size_t i = 0; i < len; ++i) {
            CHECK(restored.get_bit(i) == orig.get_bit(i));
        }
    }
}

void test_burst_error_recovery_on_frame() {
    rflink::Frame tx;
    tx.type = rflink::FrameType::Data;
    tx.seq = 9;
    tx.payload = {0x48, 0x65, 0x6C, 0x6C, 0x6F, 0x21};

    const auto raw_frame = tx.encode();
    const auto fec_bits = rflink::hamming_encode(raw_frame);

    rflink::BlockInterleaver interleaver(8, 8);
    auto channel_bits = interleaver.interleave(fec_bits);

    // 8 consecutive bit flips inside a 64-bit interleaved block
    for (std::size_t i = 16; i < 24; ++i) {
        channel_bits.flip_bit(i);
    }

    const auto deinterleaved = interleaver.deinterleave(channel_bits);
    const auto fec_dec = rflink::hamming_decode(deinterleaved);
    CHECK(fec_dec.corrected_bits == 8);
    CHECK(fec_dec.uncorrectable_blocks == 0);

    const auto rx = rflink::Frame::decode(fec_dec.data);
    CHECK(rx.has_value());
    CHECK(rx->seq == tx.seq);
    CHECK(rx->payload == tx.payload);
}

} // namespace

int main() {
    test_hamming_single_bit_correction();
    test_hamming_double_bit_detection();
    test_interleaver_roundtrip();
    test_burst_error_recovery_on_frame();
    std::cout << "hamming and interleaver tests passed\n";
    return 0;
}
