#include "game/Protocol.hpp"

#include "net/Bytes.hpp"

namespace Uprising {

using Net::ByteReader;
using Net::ByteWriter;

constexpr uint8_t kMapKind = 1;
// Positions are sent in 16 bits
static_assert(kMapTiles * kTile * kUnit <= 65536, "a bigger map needs more bits per position");

Bytes Pack(const MapMessage& m) {
    Bytes bytes(5);
    ByteWriter w(bytes.data(), bytes.size());
    w.U8(kMapKind);
    w.U32(m.seed);
    return bytes;
}

std::optional<MapMessage> UnpackMap(const Bytes& bytes) {
    ByteReader r(bytes.data(), bytes.size());
    const uint8_t kind = r.U8();
    const MapMessage m{r.U32()};
    if (!r.Ok() || r.Remaining() != 0 || kind != kMapKind) return std::nullopt;
    return m;
}

Bytes Pack(const Snapshot& s) {
    Bytes bytes(8 + 5 * kSlots);
    ByteWriter w(bytes.data(), bytes.size());
    w.U32(s.tick);
    w.U32(s.lastInput);
    for (const Player& p : s.players) {
        w.U8(static_cast<uint8_t>(static_cast<int>(p.state) | (p.right ? 4 : 0) | (p.moving ? 8 : 0)));
        if (p.state == Player::State::Away) continue;
        w.U16(static_cast<uint16_t>(p.x));
        w.U16(static_cast<uint16_t>(p.y));
    }
    bytes.resize(w.Size());
    return bytes;
}

std::optional<Snapshot> UnpackSnapshot(const Bytes& bytes) {
    ByteReader r(bytes.data(), bytes.size());
    Snapshot s;
    s.tick = r.U32();
    s.lastInput = r.U32();
    for (Player& p : s.players) {
        const int bits = r.U8();
        if (bits > 15 || (bits & 3) == 3) return std::nullopt;
        p.state = static_cast<Player::State>(bits & 3);
        p.right = bits & 4;
        p.moving = bits & 8;
        if (p.state == Player::State::Away) continue;
        p.x = r.U16();
        p.y = r.U16();
    }
    if (!r.Ok() || r.Remaining() != 0) return std::nullopt;
    return s;
}

Bytes Pack(const Inputs& i) {
    Bytes bytes(5 + 2 * i.list.size());
    ByteWriter w(bytes.data(), bytes.size());
    w.U32(i.newest);
    w.U8(static_cast<uint8_t>(i.list.size()));
    for (Input in : i.list) {
        w.U8(static_cast<uint8_t>(in.x));
        w.U8(static_cast<uint8_t>(in.y));
    }
    return bytes;
}

std::optional<Inputs> UnpackInputs(const Bytes& bytes) {
    ByteReader r(bytes.data(), bytes.size());
    Inputs i;
    i.newest = r.U32();
    const size_t count = r.U8();
    if (!r.Ok() || count > kMaxInputs || count > i.newest || r.Remaining() != 2 * count) return std::nullopt;
    for (size_t n = 0; n < count; n++) {
        Input in;
        in.x = static_cast<int8_t>(r.U8());
        in.y = static_cast<int8_t>(r.U8());
        i.list.push_back(in);
    }
    return i;
}

}  // namespace Uprising
