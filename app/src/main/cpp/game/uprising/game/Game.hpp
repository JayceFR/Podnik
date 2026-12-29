#pragma once
// What the window needs to know, whichever side we're on.

#include "net/BadNetwork.hpp"
#include "sim/Player.hpp"

#include <array>
#include <string>

namespace Uprising {

// A player as it should be drawn right now, between ticks. In pixels.
struct Shown {
    Player::State state = Player::State::Away;
    float x = 0, y = 0;
    bool right = true;
    bool moving = false;
};

inline Shown Between(const Player& a, const Player& b, float part) {
    const auto mix = [part](int from, int to) {
        return (static_cast<float>(from) + static_cast<float>(to - from) * part) / kUnit;
    };
    return {b.state, mix(a.x, b.x), mix(a.y, b.y), b.right, b.moving};
}

// 20 of the 30 ticks each second send something (D2)
inline bool SendsOn(uint32_t tick) { return tick % 3 != 2; }

class Game {
public:
    virtual ~Game() = default;

    virtual void Update(double now, Input input) = 0;  // every frame
    virtual void Simulate(Net::BadNetwork::Settings bad) = 0;

    virtual const Map* GetMap() const = 0;  // null until we have it
    virtual std::array<Shown, kSlots> Show() const = 0;
    virtual int Me() const = 0;
    virtual std::string Status() const = 0;  // for the corner of the screen
    virtual bool Over() const = 0;
};

}  // namespace Uprising
