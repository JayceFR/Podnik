#pragma once
// The joystick for walking. It appears wherever your left thumb lands, so you never have to look
// for it.

#include "raylib.h"
#include "sim/Player.hpp"

namespace Uprising {

class TouchStick {
public:
    Input Update();
    void Draw() const;

private:
    int finger_ = -1;  // id of the finger holding it
    Vector2 center_{100, 350};
    Vector2 thumb_{100, 350};
};

}  // namespace Uprising
