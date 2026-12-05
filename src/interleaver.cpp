#include "rflink/interleaver.hpp"

#include <stdexcept>

namespace rflink {

namespace {

void interleave_matrix(const BitBuffer& src, std::size_t offset,
                       std::size_t rows, std::size_t cols, BitBuffer& dst) {
    for (std::size_t c = 0; c < cols; ++c) {
        for (std::size_t r = 0; r < rows; ++r) {
            dst.push_bit(src.get_bit(offset + r * cols + c));
        }
    }
}

void deinterleave_matrix(const BitBuffer& src, std::size_t offset,
                         std::size_t rows, std::size_t cols, BitBuffer& dst) {
    for (std::size_t r = 0; r < rows; ++r) {
        for (std::size_t c = 0; c < cols; ++c) {
            dst.push_bit(src.get_bit(offset + c * rows + r));
        }
    }
}

} // namespace

BlockInterleaver::BlockInterleaver(std::size_t rows, std::size_t cols)
    : rows_(rows), cols_(cols) {
    if (rows == 0 || cols == 0) {
        throw std::invalid_argument("interleaver dimensions must be non-zero");
    }
}

BitBuffer BlockInterleaver::interleave(const BitBuffer& input) const {
    BitBuffer out;
    out.reserve_bits(input.size());

    const std::size_t block = rows_ * cols_;
    std::size_t offset = 0;

    while (input.size() - offset >= block) {
        interleave_matrix(input, offset, rows_, cols_, out);
        offset += block;
    }

    const std::size_t tail_rows = (input.size() - offset) / cols_;
    if (tail_rows >= 2) {
        interleave_matrix(input, offset, tail_rows, cols_, out);
        offset += tail_rows * cols_;
    }

    while (offset < input.size()) {
        out.push_bit(input.get_bit(offset));
        ++offset;
    }
    return out;
}

BitBuffer BlockInterleaver::deinterleave(const BitBuffer& input) const {
    BitBuffer out;
    out.reserve_bits(input.size());

    const std::size_t block = rows_ * cols_;
    std::size_t offset = 0;

    while (input.size() - offset >= block) {
        deinterleave_matrix(input, offset, rows_, cols_, out);
        offset += block;
    }

    const std::size_t tail_rows = (input.size() - offset) / cols_;
    if (tail_rows >= 2) {
        deinterleave_matrix(input, offset, tail_rows, cols_, out);
        offset += tail_rows * cols_;
    }

    while (offset < input.size()) {
        out.push_bit(input.get_bit(offset));
        ++offset;
    }
    return out;
}

} // namespace rflink
