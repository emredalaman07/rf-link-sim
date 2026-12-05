#pragma once

#include "rflink/bit_buffer.hpp"

#include <cstddef>

namespace rflink {

class BlockInterleaver {
public:
    BlockInterleaver(std::size_t rows, std::size_t cols);

    std::size_t rows() const noexcept { return rows_; }
    std::size_t cols() const noexcept { return cols_; }

    BitBuffer interleave(const BitBuffer& input) const;
    BitBuffer deinterleave(const BitBuffer& input) const;

private:
    std::size_t rows_;
    std::size_t cols_;
};

} // namespace rflink
