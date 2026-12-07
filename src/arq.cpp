#include "rflink/arq.hpp"

#include <algorithm>
#include <stdexcept>

namespace rflink {

ArqSender::ArqSender(std::size_t window_size,
                     std::uint64_t timeout_ticks,
                     std::size_t max_chunk_bytes)
    : window_size_(window_size),
      timeout_ticks_(timeout_ticks),
      max_chunk_bytes_(max_chunk_bytes) {
    if (window_size == 0 || timeout_ticks == 0) {
        throw std::invalid_argument("arq window_size and timeout_ticks must be non-zero");
    }
    if (max_chunk_bytes == 0 || max_chunk_bytes > Frame::kMaxPayloadSize) {
        throw std::invalid_argument("arq max_chunk_bytes out of valid range");
    }
}

void ArqSender::enqueue_bytes(std::span<const std::uint8_t> data) {
    std::size_t offset = 0;
    while (offset < data.size()) {
        if (slots_.size() >= 65535u) {
            throw std::overflow_error("arq sequence space exhausted");
        }
        const std::size_t chunk = std::min(max_chunk_bytes_, data.size() - offset);
        TxSlot slot;
        slot.frame.type = FrameType::Data;
        slot.frame.seq = static_cast<std::uint16_t>(slots_.size());
        slot.frame.payload.assign(data.begin() + static_cast<std::ptrdiff_t>(offset),
                                  data.begin() + static_cast<std::ptrdiff_t>(offset + chunk));
        slots_.push_back(std::move(slot));
        offset += chunk;
    }
}

std::vector<Frame> ArqSender::poll_outgoing(std::uint64_t current_tick) {
    std::vector<Frame> outgoing;
    const std::size_t limit = std::min(slots_.size(), base_ + window_size_);

    for (std::size_t i = base_; i < limit; ++i) {
        TxSlot& slot = slots_[i];
        if (slot.acked) {
            continue;
        }

        const bool timed_out = slot.sent && (current_tick - slot.last_sent_tick >= timeout_ticks_);
        if (!slot.sent || slot.nak_pending || timed_out) {
            if (slot.sent) {
                ++retransmissions_;
            }
            slot.sent = true;
            slot.nak_pending = false;
            slot.last_sent_tick = current_tick;
            ++total_tx_;
            outgoing.push_back(slot.frame);
        }
    }
    return outgoing;
}

void ArqSender::on_control_frame(const Frame& ctrl) {
    const std::size_t idx = ctrl.seq;
    if (idx >= slots_.size()) {
        return;
    }

    if (ctrl.type == FrameType::Ack) {
        slots_[idx].acked = true;
        slots_[idx].nak_pending = false;
        while (base_ < slots_.size() && slots_[base_].acked) {
            ++base_;
        }
    } else if (ctrl.type == FrameType::Nak) {
        const std::size_t limit = std::min(slots_.size(), base_ + window_size_);
        if (idx >= base_ && idx < limit && !slots_[idx].acked) {
            slots_[idx].nak_pending = true;
        }
    }
}

std::size_t ArqSender::acked_frames() const noexcept {
    std::size_t count = 0;
    for (const TxSlot& slot : slots_) {
        if (slot.acked) {
            ++count;
        }
    }
    return count;
}

ArqReceiver::ArqReceiver(std::size_t window_size) : window_size_(window_size) {
    if (window_size == 0) {
        throw std::invalid_argument("arq receiver window_size must be non-zero");
    }
}

std::vector<Frame> ArqReceiver::on_receive_bits(const BitBuffer& wire_bits) {
    return on_receive_decoded(Frame::decode(wire_bits));
}

std::vector<Frame> ArqReceiver::on_receive_decoded(const std::optional<Frame>& decoded) {
    std::vector<Frame> responses;

    if (!decoded.has_value() || decoded->type != FrameType::Data) {
        ++corrupted_frames_;
        if (naked_seqs_.insert(expected_seq_).second) {
            Frame nak;
            nak.type = FrameType::Nak;
            nak.seq = expected_seq_;
            responses.push_back(std::move(nak));
        }
        return responses;
    }

    const std::uint16_t seq = decoded->seq;
    if (seq < expected_seq_) {
        Frame ack;
        ack.type = FrameType::Ack;
        ack.seq = seq;
        responses.push_back(std::move(ack));
        return responses;
    }

    const std::size_t window_end = static_cast<std::size_t>(expected_seq_) + window_size_;
    if (seq >= window_end) {
        return responses;
    }

    Frame ack;
    ack.type = FrameType::Ack;
    ack.seq = seq;
    responses.push_back(std::move(ack));

    if (seq > expected_seq_ && naked_seqs_.insert(expected_seq_).second) {
        Frame nak;
        nak.type = FrameType::Nak;
        nak.seq = expected_seq_;
        responses.push_back(std::move(nak));
    }

    buffer_.try_emplace(seq, decoded->payload);

    while (true) {
        auto it = buffer_.find(expected_seq_);
        if (it == buffer_.end()) {
            break;
        }
        delivered_.insert(delivered_.end(), it->second.begin(), it->second.end());
        naked_seqs_.erase(expected_seq_);
        buffer_.erase(it);
        ++expected_seq_;
    }

    return responses;
}

} // namespace rflink
