#include "rflink/bit_buffer.hpp"

#include <stdexcept>

namespace rflink {

BitBuffer BitBuffer::from_bytes(std::span<const std::uint8_t> data) {
    BitBuffer buf;
    buf.append_bytes(data);
    return buf;
}

void BitBuffer::reserve_bits(std::size_t bits) {
    bytes_.reserve((bits + 7) / 8);
}

void BitBuffer::clear() noexcept {
    bytes_.clear();
    bit_count_ = 0;
}

void BitBuffer::push_bit(bool bit) {
    const std::size_t byte_idx = bit_count_ >> 3;
    const std::size_t shift = 7 - (bit_count_ & 7);

    if (byte_idx == bytes_.size()) {
        bytes_.push_back(0);
    }
    if (bit) {
        bytes_[byte_idx] |= static_cast<std::uint8_t>(1u << shift);
    }
    ++bit_count_;
}

void BitBuffer::append_bits(std::uint32_t value, std::size_t count) {
    if (count > 32) {
        throw std::invalid_argument("append_bits count exceeds 32");
    }
    for (std::size_t i = count; i > 0; --i) {
        const bool bit = ((value >> (i - 1)) & 1u) != 0;
        push_bit(bit);
    }
}

void BitBuffer::append_bytes(std::span<const std::uint8_t> data) {
    if ((bit_count_ & 7) == 0) {
        bytes_.insert(bytes_.end(), data.begin(), data.end());
        bit_count_ += data.size() * 8;
        return;
    }
    for (std::uint8_t b : data) {
        append_bits(b, 8);
    }
}

bool BitBuffer::get_bit(std::size_t index) const {
    if (index >= bit_count_) {
        throw std::out_of_range("bit index out of range");
    }
    const std::size_t byte_idx = index >> 3;
    const std::size_t shift = 7 - (index & 7);
    return ((bytes_[byte_idx] >> shift) & 1u) != 0;
}

void BitBuffer::set_bit(std::size_t index, bool bit) {
    if (index >= bit_count_) {
        throw std::out_of_range("bit index out of range");
    }
    const std::size_t byte_idx = index >> 3;
    const std::size_t shift = 7 - (index & 7);
    const auto mask = static_cast<std::uint8_t>(1u << shift);

    if (bit) {
        bytes_[byte_idx] |= mask;
    } else {
        bytes_[byte_idx] &= static_cast<std::uint8_t>(~mask);
    }
}

void BitBuffer::flip_bit(std::size_t index) {
    if (index >= bit_count_) {
        throw std::out_of_range("bit index out of range");
    }
    const std::size_t byte_idx = index >> 3;
    const std::size_t shift = 7 - (index & 7);
    bytes_[byte_idx] ^= static_cast<std::uint8_t>(1u << shift);
}

std::uint32_t BitBuffer::read_bits(std::size_t offset, std::size_t count) const {
    if (count > 32) {
        throw std::invalid_argument("read_bits count exceeds 32");
    }
    if (offset > bit_count_ || count > bit_count_ - offset) {
        throw std::out_of_range("read_bits range out of bounds");
    }

    std::uint32_t result = 0;
    for (std::size_t i = 0; i < count; ++i) {
        result = (result << 1) | (get_bit(offset + i) ? 1u : 0u);
    }
    return result;
}

} // namespace rflink
