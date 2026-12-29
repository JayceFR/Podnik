#include "net/JoinPacket.hpp"

namespace Net {

constexpr uint32_t kJoinId = 0x504F4A01;  // "POJ", version 1

static bool HasSalt(uint8_t kind) { return kind != JoinPacket::Leave; }
static bool HasToken(uint8_t kind) { return kind != JoinPacket::Refuse && kind != JoinPacket::Find; }
static bool HasSlot(uint8_t kind) { return kind == JoinPacket::Accept || kind == JoinPacket::Here; }

std::vector<uint8_t> Pack(const JoinPacket& p) {
    std::vector<uint8_t> bytes(16);
    ByteWriter w(bytes.data(), bytes.size());
    w.U32(kJoinId);
    w.U8(p.kind);
    if (HasSalt(p.kind)) w.U32(p.salt);
    if (HasToken(p.kind)) w.U32(p.token);
    if (HasSlot(p.kind)) w.U8(p.slot);
    bytes.resize(w.Size());
    return bytes;
}

bool IsJoinPacket(ByteReader r) { return r.U32() == kJoinId && r.Ok(); }

bool Unpack(ByteReader& r, JoinPacket& p) {
    if (r.U32() != kJoinId) return false;
    p.kind = r.U8();
    if (p.kind < JoinPacket::Ask || p.kind > JoinPacket::Here) return false;
    if (HasSalt(p.kind)) p.salt = r.U32();
    if (HasToken(p.kind)) p.token = r.U32();
    if (HasSlot(p.kind)) p.slot = r.U8();
    return r.Ok() && r.Remaining() == 0;
}

}  // namespace Net
