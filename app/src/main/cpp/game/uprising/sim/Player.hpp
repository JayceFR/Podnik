#pragma once
// A player, and the rules for moving. The host and the player's own phone both run Move, and must
// get exactly the same answer, or the player would be pulled back all the time. So positions are
// whole numbers, in 1/16 pixel.

#include "sim/Map.hpp"

#include <array>
#include <cstdint>

namespace Uprising {

constexpr int kTicksPerSecond = 30;
constexpr double kTickSeconds = 1.0 / kTicksPerSecond;
constexpr int kSlots = 4;  // slot 0 is the host

constexpr int kUnit = 16;               // per pixel
constexpr int kBody = 15 * kUnit;       // players are 15x15 pixels, like in survival
constexpr int kSpeed = 10 * kUnit;      // per tick: 300 pixels a second. Must stay below a tile

// The stick, -127 to 127 each way
struct Input {
    int8_t x = 0, y = 0;
};

struct Player {
    enum class State : uint8_t { Away, Up, Down };  // Down: lost connection (D5), later also shot
    State state = State::Away;
    int32_t x = 0, y = 0;  // top left corner
    bool right = true;
    bool moving = false;
};
using Players = std::array<Player, kSlots>;

Player SpawnPlayer(const Map& map, int slot);
void Move(Player& player, Input input, const Map& map);  // one tick

}  // namespace Uprising
