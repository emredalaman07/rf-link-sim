#include "rflink/arq.hpp"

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

std::vector<std::uint8_t> make_test_payload(std::size_t size) {
    std::vector<std::uint8_t> out(size);
    for (std::size_t i = 0; i < size; ++i) {
        out[i] = static_cast<std::uint8_t>((i * 37 + 11) & 0xFFu);
    }
    return out;
}

void test_clean_sliding_window_delivery() {
    const auto payload = make_test_payload(500);
    rflink::ArqSender sender(4, 3, 64);
    rflink::ArqReceiver receiver(4);

    sender.enqueue_bytes(payload);
    CHECK(sender.total_frames() == 8);

    std::uint64_t tick = 0;
    while (!sender.all_acked()) {
        const auto tx_frames = sender.poll_outgoing(tick);
        for (const auto& f : tx_frames) {
            const auto ctrls = receiver.on_receive_bits(f.encode());
            for (const auto& c : ctrls) {
                sender.on_control_frame(c);
            }
        }
        ++tick;
    }

    CHECK(sender.retransmissions() == 0);
    CHECK(receiver.corrupted_frames() == 0);
    CHECK(receiver.delivered_bytes() == payload);
}

void test_corrupted_frame_fast_nak_recovery() {
    const auto payload = make_test_payload(256);
    rflink::ArqSender sender(4, 10, 64);
    rflink::ArqReceiver receiver(4);
    sender.enqueue_bytes(payload);

    // Tick 0: send window [0, 1, 2, 3], corrupt frame 1 on the wire
    auto first_batch = sender.poll_outgoing(0);
    CHECK(first_batch.size() == 4);

    for (const auto& f : first_batch) {
        auto bits = f.encode();
        if (f.seq == 1) {
            bits.flip_bit(80);
        }
        for (const auto& ctrl : receiver.on_receive_bits(bits)) {
            sender.on_control_frame(ctrl);
        }
    }

    CHECK(!sender.all_acked());
    CHECK(receiver.corrupted_frames() == 1);
    CHECK(receiver.expected_seq() == 1);

    // Tick 1 (well before timeout=10): NAK triggers immediate retransmit of seq 1 only
    auto retry_batch = sender.poll_outgoing(1);
    CHECK(retry_batch.size() == 1);
    CHECK(retry_batch[0].seq == 1);

    for (const auto& ctrl : receiver.on_receive_bits(retry_batch[0].encode())) {
        sender.on_control_frame(ctrl);
    }

    CHECK(sender.all_acked());
    CHECK(sender.retransmissions() == 1);
    CHECK(receiver.expected_seq() == 4);
    CHECK(receiver.delivered_bytes() == payload);
}

void test_dropped_frames_and_lost_acks_timeout_recovery() {
    const auto payload = make_test_payload(700);
    rflink::ArqSender sender(4, 3, 64);
    rflink::ArqReceiver receiver(4);
    sender.enqueue_bytes(payload);

    bool dropped_seq2_once = false;
    bool dropped_ack0_once = false;

    for (std::uint64_t tick = 0; tick < 40 && !sender.all_acked(); ++tick) {
        const auto tx_frames = sender.poll_outgoing(tick);
        for (const auto& f : tx_frames) {
            if (f.seq == 2 && !dropped_seq2_once) {
                dropped_seq2_once = true;
                continue;
            }
            const auto ctrls = receiver.on_receive_bits(f.encode());
            for (const auto& c : ctrls) {
                if (c.type == rflink::FrameType::Ack && c.seq == 0 && !dropped_ack0_once) {
                    dropped_ack0_once = true;
                    continue;
                }
                sender.on_control_frame(c);
            }
        }
    }

    CHECK(sender.all_acked());
    CHECK(sender.retransmissions() >= 2);
    CHECK(receiver.delivered_bytes() == payload);
}

} // namespace

int main() {
    test_clean_sliding_window_delivery();
    test_corrupted_frame_fast_nak_recovery();
    test_dropped_frames_and_lost_acks_timeout_recovery();
    std::cout << "sliding window arq tests passed\n";
    return 0;
}
