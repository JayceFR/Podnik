#pragma once
// Sequence numbers, and the header at the front of every packet.

#include "net/Bytes.hpp"

#include <cstdint>

namespace Net {

// How far `a` is ahead of `b`: positive if newer, negative if older. Sequence numbers wrap from
// 65535 to 0, so 2 is 5 AHEAD of 65533.
int SequenceDistance(uint16_t a, uint16_t b);

inline bool SequenceNewer(uint16_t a, uint16_t b) { return SequenceDistance(a, b) > 0; }

// Random packets reach open ports all the time, so ours start with this. Change the last digit
// whenever the format changes: old and new versions then ignore each other instead of
// misreading each other.
constexpr uint32_t kProtocolId = 0x504F4401;  // "POD", version 1

// On the wire, in this order: protocol id (U32), flags (U8), sequence (U16), ack (U16),
// ack bits (U32). 13 bytes. Bit 0 of flags is hasAck; the other bits must be 0.
struct PacketHeader {
    uint16_t sequence = 0;  // number of this packet
    bool hasAck = false;    // false until we've received something, so ack 0 isn't misread
    uint16_t ack = 0;       // newest packet we've received from the other side
    uint32_t ackBits = 0;   // the 32 before it: bit 0 is ack-1, bit 31 is ack-32
};
constexpr size_t kHeaderSize = 13;

void WriteHeader(ByteWriter& writer, const PacketHeader& header);

// False if the packet is too short, isn't ours, or has unknown flags. `header` is then untouched.
bool ReadHeader(ByteReader& reader, PacketHeader& header);

}  // namespace Net
