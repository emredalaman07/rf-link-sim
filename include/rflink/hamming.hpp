#pragma once

#include "rflink/bit_buffer.hpp"

#include <cstddef>

namespace rflink {

struct HammingDecodeResult {
    BitBuffer data;
    std::size_t corrected_bits = 0;
    std::size_t uncorrectable_blocks = 0;
};

BitBuffer hamming_encode(const BitBuffer& data);
HammingDecodeResult hamming_decode(const BitBuffer& encoded);

} // namespace rflink
