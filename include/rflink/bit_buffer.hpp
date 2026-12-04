#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace rflink {

class BitBuffer {
public:
    BitBuffer() = default;

    static BitBuffer from_bytes(std::span<const std::uint8_t> data);

    void reserve_bits(std::size_t bits);
    void clear() noexcept;

    std::size_t size() const noexcept { return bit_count_; }
    bool empty() const noexcept { return bit_count_ == 0; }

    void push_bit(bool bit);
    void append_bits(std::uint32_t value, std::size_t count);
    void append_bytes(std::span<const std::uint8_t> data);

    bool get_bit(std::size_t index) const;
    void set_bit(std::size_t index, bool bit);
    void flip_bit(std::size_t index);

    std::uint32_t read_bits(std::size_t offset, std::size_t count) const;
    std::vector<std::uint8_t> to_bytes() const { return bytes_; }

private:
    std::vector<std::uint8_t> bytes_;
    std::size_t bit_count_ = 0;
};

} // namespace rflink
