#pragma once
// Packets sent outside a connection: finding, joining and leaving. They have their own id, and
// no sequence numbers or acks. Used by Connection.cpp and Finder.cpp only.
//
// Layout: id (U32), kind (U8), then
//   Ask     salt (U32), token (U32, 0 if new)
//   Accept  salt (U32), token (U32), slot (U8)
//   Refuse  salt (U32)
//   Leave   token (U32)
//   Find    salt (U32)
//   Here    salt (U32), token (U32, tells hosts apart), slot (U8, number of players)

#include "net/Bytes.hpp"

#include <vector>

namespace Net {

struct JoinPacket {
    enum Kind : uint8_t { Ask = 1, Accept, Refuse, Leave, Find, Here };
    uint8_t kind = 0;
    uint32_t salt = 0;
    uint32_t token = 0;
    uint8_t slot = 0;
};

std::vector<uint8_t> Pack(const JoinPacket& packet);
bool IsJoinPacket(ByteReader reader);  // looks at a copy, so yours doesn't move
bool Unpack(ByteReader& reader, JoinPacket& packet);

}  // namespace Net
