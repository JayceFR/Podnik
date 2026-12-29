#include "net/Acks.hpp"

namespace Net {

bool ReceivedHistory::OnReceived(uint16_t sequence) {
    if (!any_){
        any_ = true;
        newest_ = sequence;
        return true;
    }

    int d = SequenceDistance(sequence, newest_);

    if (d == 0 || d < -32) return false;

    if (d > 0){
        if (d < 32) {
            bits_ <<= d;
        } else {
            bits_ = 0;
        }
        if (d <= 32){
            bits_ |= 1u << (d - 1);
        }
        newest_ = sequence;
        return true;
    }

    int behind = -d;
    uint32_t mask = 1u << (behind - 1);
    if (bits_ & mask) return false;

    bits_ |= mask;

    return true;
}

// ============================================================================
// EXERCISE 5: work out what happened to what you sent
//
// OnSent: store the packet as Waiting in slot sequence % 256.
//
// OnAck:
//   1. Arrivals. `ack` itself arrived, and so did ack - 1 - n for each set bit n. If a packet is
//      Waiting, mark it Arrived and add it to the result.
//   2. Round-trip time. Take a sample (now - at) only if `ack` ITSELF just became Arrived.
//      Why not from the bits? (What if the packet that first acked it was lost?)
//      The first sample becomes rtt_ directly. After that, move 10% of the way each time:
//      rtt_ += (sample - rtt_) * 0.1. One slow packet then doesn't make the game jumpy.
//   3. Losses. Any packet still Waiting and more than 32 behind `ack` can't be acked any more.
//      Mark it Lost and count it. A lost packet stays lost, even if a late ack turns up.
//
// Watch out for:
//   - ack - 1 - n must wrap around, so cast it back to uint16_t.
//   - An ack for something you never sent (a bug, or a cheater) must do nothing.
//   - Acks arrive out of order too. An old one can still bring news.
//
// Test: ./build/uprising/net_tests 5
// ============================================================================

void SentHistory::OnSent(uint16_t sequence, double now) {
    Sent& slot = sent_[sequence % 256];
    slot.state = State::Waiting;
    slot.sequence = sequence;
    slot.at = now;
}

std::vector<uint16_t> SentHistory::OnAck(uint16_t ack, uint32_t ackBits, double now) {

    std::vector<uint16_t> arrived;

    auto markArrived = [&](uint16_t sequence) {
        Sent& slot = sent_[sequence % 256];
        if (slot.state != State::Waiting || slot.sequence != sequence) return false;
        slot.state = State::Arrived;
        arrived.push_back(sequence);
        return true;
    };

    // The newest packet they got. Only this one gives a fair round-trip time.
    if (markArrived(ack)) {
        double sample = now - sent_[ack % 256].at;
        if (rtt_ == 0) rtt_ = sample;
        else rtt_ += (sample - rtt_) * 0.1;
    }

    // The 32 before it: bit n is packet ack - 1 - n
    for (int n = 0; n < 32; n++) {
        if (ackBits & (1u << n)) markArrived(static_cast<uint16_t>(ack - 1 - n));
    }

    // Anything still waiting that has dropped off their list can't be acked any more
    for (Sent& slot : sent_) {
        if (slot.state == State::Waiting && SequenceDistance(ack, slot.sequence) > 32) {
            slot.state = State::Lost;
            lost_++;
        }
    }

    return arrived;
}

}  // namespace Net
