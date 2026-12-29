#include "net/Acks.hpp"

namespace Net {

// ============================================================================
// EXERCISE 4: remember what arrived
//
// newest_ is the newest sequence so far. Bit n of bits_ says whether newest_ - 1 - n arrived.
//
//   got 10, 11, 13  ->  newest_ = 13,  bits_ = ...0110
//                                                  |||+- 12: missing
//                                                  ||+-- 11: arrived
//                                                  |+--- 10: arrived
//
// Let d = SequenceDistance(sequence, newest_). There are four cases:
//   first packet ever  |  d > 0: newer  |  d == 0: duplicate  |  d < 0: older
//
// When a newer one arrives, everything shifts by d, and the OLD newest_ needs a bit as well.
//
// Watch out for:
//   - Shifting a uint32_t by 32 or more is undefined behaviour, not zero. After a Wi-Fi dropout,
//     d can be 500.
//   - d == 32 exactly: the old newest_ still just fits in the last bit.
//
// Test: ./build/uprising/net_tests 4
// ============================================================================

bool ReceivedHistory::OnReceived(uint16_t sequence) {
    (void)sequence;
    return false;  // TODO(exercise 4)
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
    (void)sequence, (void)now;  // TODO(exercise 5)
}

std::vector<uint16_t> SentHistory::OnAck(uint16_t ack, uint32_t ackBits, double now) {
    (void)ack, (void)ackBits, (void)now;
    return {};  // TODO(exercise 5)
}

}  // namespace Net
