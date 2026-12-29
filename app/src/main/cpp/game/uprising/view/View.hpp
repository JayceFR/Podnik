#pragma once
// Draws a Game with survival's artwork. Only looks: never changes anything in the game.

#include "game/Game.hpp"
#include "raylib.h"

#include <array>
#include <string>

namespace Uprising {

class View {
public:
    explicit View(const std::string& assets);  // folder with a / at the end. Needs an open window
    ~View();
    View(const View&) = delete;
    View& operator=(const View&) = delete;

    void Render(const Game& game, double now);  // before BeginDrawing, onto a small screen
    void Present() const;                       // after it, stretched over the window

private:
    void DrawMap(const Map& map, Vector2 corner) const;
    void DrawPlayer(const Shown& p, int slot, bool me, double now) const;

    RenderTexture2D screen_{};
    std::array<Texture2D, 4> dirt_{};
    std::array<Texture2D, 12> stone_{};
    std::array<Texture2D, 4> idle_{};
    std::array<Texture2D, 4> run_{};
};

}  // namespace Uprising
