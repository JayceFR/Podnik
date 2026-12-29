#include "net/Packet.hpp"

namespace Net {

int SequenceDistance(uint16_t a, uint16_t b) {
    return static_cast<int16_t>(static_cast<uint16_t>(a - b));
}

void WriteHeader(ByteWriter& writer, const PacketHeader& header) {
    writer.U32(kProtocolId);
    writer.U8(header.hasAck ? 1 : 0);
    writer.U16(header.sequence);
    writer.U16(header.ack);
    writer.U32(header.ackBits);
}

bool ReadHeader(ByteReader& reader, PacketHeader& header) {
    uint32_t id = reader.U32();
    uint8_t flags = reader.U8();
    uint16_t seq = reader.U16();
    uint16_t ack = reader.U16();
    uint32_t ack_bits = reader.U32();
    if (!reader.Ok()) return false;
    if (id != kProtocolId) return false;
    if ((flags & ~1) != 0) return false;
    header.ackBits = ack_bits;
    header.ack = ack;
    header.sequence = seq;
    header.hasAck = flags == 1;
    return true;
}

}  // namespace Net
