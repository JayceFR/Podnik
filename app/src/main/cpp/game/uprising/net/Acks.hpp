#pragma once
// Finding out what arrived.
//
// Every packet carries acks for the last 33 packets from the other side. So each ack is repeated
// in up to 33 packets, and losing a few doesn't matter. Nothing is resent here. This only
// REPORTS what arrived; a later layer decides what is worth sending again.

#include "net/Packet.hpp"

#include <array>
#include <cstdint>
#include <vector>

namespace Net {

// Receiving side: remembers what we got, to fill in ack and ackBits.
class ReceivedHistory {
public:
    // True if the packet is new and should be used. False for a duplicate, or one more than 32
    // behind the newest, where we can no longer tell.
    bool OnReceived(uint16_t sequence);

    bool Any() const { return any_; }
    uint16_t Ack() const { return newest_; }
    uint32_t AckBits() const { return bits_; }

private:
    bool any_ = false;
    uint16_t newest_ = 0;
    uint32_t bits_ = 0;
};

// Sending side: remembers what we sent, to turn acks into arrivals, losses and round-trip time.
// `now` is in seconds, from any clock that never goes backwards.
class SentHistory {
public:
    void OnSent(uint16_t sequence, double now);

    // Returns the packets that are now known to have arrived. Reports each one only once.
    std::vector<uint16_t> OnAck(uint16_t ack, uint32_t ackBits, double now);

    double Rtt() const { return rtt_; }  // smoothed, in seconds. 0 until the first sample
    int Lost() const { return lost_; }

private:
    enum class State : uint8_t { Empty, Waiting, Arrived, Lost };
    struct Sent {
        State state = State::Empty;
        uint16_t sequence = 0;
        double at = 0;
    };

    // Packet n lives in slot n % 256. Old ones get overwritten, so always check that the slot
    // really holds the sequence you're looking for.
    std::array<Sent, 256> sent_{};
    double rtt_ = 0;
    int lost_ = 0;
};

}  // namespace Net
