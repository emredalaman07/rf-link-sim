#include "rflink/bit_buffer.hpp"

#include <array>
#include <cstdlib>
#include <iostream>
#include <stdexcept>

namespace {

void check(bool cond, const char* expr, int line) {
    if (!cond) {
        std::cerr << "Test failed at line " << line << ": " << expr << '\n';
        std::exit(EXIT_FAILURE);
    }
}

#define CHECK(expr) check((expr), #expr, __LINE__)

void test_push_and_read() {
    rflink::BitBuffer buf;
    CHECK(buf.empty());

    buf.append_bits(0b10110u, 5);
    buf.append_bits(0xABu, 8);
    CHECK(buf.size() == 13);
    CHECK(buf.read_bits(0, 5) == 0b10110u);
    CHECK(buf.read_bits(5, 8) == 0xABu);

    const auto bytes = buf.to_bytes();
    CHECK(bytes.size() == 2);
    // 10110_101 01011_000 -> 0xB5, 0x58
    CHECK(bytes[0] == 0xB5u);
    CHECK(bytes[1] == 0x58u);
}

void test_byte_roundtrip_and_unaligned_append() {
    const std::array<std::uint8_t, 3> raw{0xDE, 0xAD, 0x42};
    auto aligned = rflink::BitBuffer::from_bytes(raw);
    CHECK(aligned.size() == 24);
    CHECK(aligned.read_bits(0, 24) == 0xDEAD42u);

    rflink::BitBuffer unaligned;
    unaligned.push_bit(true);
    unaligned.append_bytes(raw);
    CHECK(unaligned.size() == 25);
    CHECK(unaligned.get_bit(0) == true);
    CHECK(unaligned.read_bits(1, 24) == 0xDEAD42u);
}

void test_set_and_flip() {
    rflink::BitBuffer buf;
    buf.append_bits(0xFFu, 8);

    buf.set_bit(0, false);
    buf.flip_bit(7);
    CHECK(buf.read_bits(0, 8) == 0x7Eu);

    buf.flip_bit(7);
    CHECK(buf.read_bits(0, 8) == 0x7Fu);
}

void test_bounds_checking() {
    rflink::BitBuffer buf;
    buf.append_bits(0x0Fu, 4);

    bool threw = false;
    try {
        (void)buf.get_bit(4);
    } catch (const std::out_of_range&) {
        threw = true;
    }
    CHECK(threw);

    threw = false;
    try {
        (void)buf.read_bits(2, 3);
    } catch (const std::out_of_range&) {
        threw = true;
    }
    CHECK(threw);
}

} // namespace

int main() {
    test_push_and_read();
    test_byte_roundtrip_and_unaligned_append();
    test_set_and_flip();
    test_bounds_checking();
    std::cout << "bit_buffer tests passed\n";
    return 0;
}
