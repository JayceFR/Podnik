#include "net/Packet.hpp"

namespace Net {

// ============================================================================
// EXERCISE 3: sequence numbers and the header
//
// SequenceDistance:
//   At 20 packets a second, 16 bits run out after about 55 minutes, so plain `a - b` works in
//   every test you do by hand and then breaks in someone's long match.
//   Draw the numbers as a clock face. There are two ways round from b to a: take the short one.
//   It can be one line. What does uint16_t subtraction do when it goes below zero, and what does
//   the result look like as an int16_t?
//   (`a - b` on two uint16_t is calculated as int, so you'll need a cast in the right place.)
//
// WriteHeader / ReadHeader:
//   Follow the layout in Packet.hpp exactly, using exercise 1.
//   ReadHeader handles data from strangers. Read everything, then check, and only then touch
//   `header`.
//
// Test: ./build/uprising/net_tests 3
// ============================================================================

int SequenceDistance(uint16_t a, uint16_t b) {
    (void)a, (void)b;
    return 0;  // TODO(exercise 3)
}

void WriteHeader(ByteWriter& writer, const PacketHeader& header) {
    (void)writer, (void)header;  // TODO(exercise 3)
}

bool ReadHeader(ByteReader& reader, PacketHeader& header) {
    (void)reader, (void)header;
    return false;  // TODO(exercise 3)
}

}  // namespace Net
