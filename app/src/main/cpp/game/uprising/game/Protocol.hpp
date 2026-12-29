#pragma once
// What the two sides say to each other. After changing anything here, change kProtocolId.

#include "sim/Player.hpp"

#include <optional>
#include <vector>

namespace Uprising {

using Bytes = std::vector<uint8_t>;

// Host to guest, once, as a message that must arrive
struct MapMessage {
    uint32_t seed = 0;
};
Bytes Pack(const MapMessage& m);
std::optional<MapMessage> UnpackMap(const Bytes& bytes);

// Host to guest, 20 times a second. Always the whole state, so a lost one doesn't matter.
struct Snapshot {
    uint32_t tick = 0;
    uint32_t lastInput = 0;  // newest input of yours that's already in here
    Players players{};
};
Bytes Pack(const Snapshot& s);
std::optional<Snapshot> UnpackSnapshot(const Bytes& bytes);

// Guest to host, 20 times a second: every input the host hasn't confirmed yet, so a lost packet
// doesn't lose any. `newest` is the number of the last one.
constexpr size_t kMaxInputs = 60;
struct Inputs {
    uint32_t newest = 0;
    std::vector<Input> list;  // oldest first
};
Bytes Pack(const Inputs& i);
std::optional<Inputs> UnpackInputs(const Bytes& bytes);

}  // namespace Uprising
