#pragma once

#include "rflink/frame.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <set>
#include <span>
#include <vector>

namespace rflink {

class ArqSender {
public:
    ArqSender(std::size_t window_size = 4,
              std::uint64_t timeout_ticks = 3,
              std::size_t max_chunk_bytes = 256);

    void enqueue_bytes(std::span<const std::uint8_t> data);

    std::vector<Frame> poll_outgoing(std::uint64_t current_tick);
    void on_control_frame(const Frame& ctrl);

    bool all_acked() const noexcept { return base_ == slots_.size(); }
    std::size_t total_frames() const noexcept { return slots_.size(); }
    std::size_t acked_frames() const noexcept;
    std::size_t total_transmissions() const noexcept { return total_tx_; }
    std::size_t retransmissions() const noexcept { return retransmissions_; }

private:
    struct TxSlot {
        Frame frame;
        bool sent = false;
        bool acked = false;
        bool nak_pending = false;
        std::uint64_t last_sent_tick = 0;
    };

    std::size_t window_size_;
    std::uint64_t timeout_ticks_;
    std::size_t max_chunk_bytes_;
    std::vector<TxSlot> slots_;
    std::size_t base_ = 0;
    std::size_t total_tx_ = 0;
    std::size_t retransmissions_ = 0;
};

class ArqReceiver {
public:
    explicit ArqReceiver(std::size_t window_size = 4);

    std::vector<Frame> on_receive_bits(const BitBuffer& wire_bits);
    std::vector<Frame> on_receive_decoded(const std::optional<Frame>& decoded);

    std::uint16_t expected_seq() const noexcept { return expected_seq_; }
    std::size_t corrupted_frames() const noexcept { return corrupted_frames_; }
    const std::vector<std::uint8_t>& delivered_bytes() const noexcept { return delivered_; }

private:
    std::size_t window_size_;
    std::uint16_t expected_seq_ = 0;
    std::map<std::uint16_t, std::vector<std::uint8_t>> buffer_;
    std::set<std::uint16_t> naked_seqs_;
    std::vector<std::uint8_t> delivered_;
    std::size_t corrupted_frames_ = 0;
};

} // namespace rflink
