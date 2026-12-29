#include "view/TouchStick.hpp"

#include <cmath>

namespace Uprising {

constexpr float kRadius = 60;
constexpr float kIgnore = 0.15f;  // a thumb resting on it shouldn't make you creep

Input TouchStick::Update() {
    int held = -1;
    for (int i = 0; i < GetTouchPointCount(); i++) {
        const Vector2 p = GetTouchPosition(i);
        if (GetTouchPointId(i) == finger_) held = i;
        else if (finger_ < 0 && p.x < static_cast<float>(GetScreenWidth()) / 2 && p.y > 60) {
            finger_ = GetTouchPointId(i);
            center_ = p;
            held = i;
        }
    }
    if (held < 0) {
        *this = {};
        return {};
    }

    const Vector2 p = GetTouchPosition(held);
    float x = (p.x - center_.x) / kRadius, y = (p.y - center_.y) / kRadius;
    const float length = std::hypot(x, y);
    if (length > 1) x /= length, y /= length;
    thumb_ = {center_.x + x * kRadius, center_.y + y * kRadius};
    if (length < kIgnore) return {};
    return {static_cast<int8_t>(std::lround(x * 127)), static_cast<int8_t>(std::lround(y * 127))};
}

void TouchStick::Draw() const {
    DrawCircleV(center_, kRadius, Fade(DARKGRAY, finger_ < 0 ? 0.25f : 0.5f));
    DrawCircleV(thumb_, kRadius / 2.5f, Fade(LIGHTGRAY, finger_ < 0 ? 0.4f : 0.8f));
}

}  // namespace Uprising
