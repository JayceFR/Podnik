#include "view/View.hpp"

#include <algorithm>
#include <cmath>

namespace Uprising {

namespace {

constexpr int kWidth = 400, kHeight = 225;  // the same small screen as survival, scaled up

// In the order of survival's StoneVariant
enum Stone { BL, BR, Bottom, Left, Middle, Right, TL, TR, Top, BL1, BR1, Bottom1 };
const char* const kStoneFiles[] = {"bottom-left", "bottom-right", "bottom", "left", "middle", "right",
                                   "top-left", "top-right", "top", "bottom-left-1", "bottom-right-1", "bottom-1"};

const Color kColors[kSlots] = {WHITE, {150, 215, 255, 255}, {170, 255, 170, 255}, {255, 215, 130, 255}};

Stone Edge(const Map& map, int x, int y) {
    const bool t = !map.Solid(x, y - 1), b = !map.Solid(x, y + 1);
    const bool l = !map.Solid(x - 1, y), r = !map.Solid(x + 1, y);
    if (b && l) return BL;
    if (b && r) return BR;
    if (t && l) return TL;
    if (t && r) return TR;
    if (b) return Bottom;
    if (t) return Top;
    if (l) return Left;
    if (r) return Right;
    return Middle;
}

// Walls facing you are two tiles high, so the tile above one looks different
Stone Which(const Map& map, int x, int y) {
    if (map.Solid(x, y + 1)) {
        const Stone below = Edge(map, x, y + 1);
        if (below == Bottom) return Bottom1;
        if (below == BL) return BL1;
        if (below == BR) return BR1;
    }
    return Edge(map, x, y);
}

}  // namespace

View::View(const std::string& assets) {
    screen_ = LoadRenderTexture(kWidth, kHeight);
    for (size_t i = 0; i < 4; i++) {
        const std::string file = std::to_string(i + 1) + ".png";
        dirt_[i] = LoadTexture((assets + "tiles/dirt2/" + file).c_str());
        idle_[i] = LoadTexture((assets + "entities/player/idle/" + file).c_str());
        run_[i] = LoadTexture((assets + "entities/player/run/" + file).c_str());
    }
    for (size_t i = 0; i < stone_.size(); i++)
        stone_[i] = LoadTexture((assets + "tiles/stone2/" + kStoneFiles[i] + ".png").c_str());
}

View::~View() {
    for (const auto& t : dirt_) UnloadTexture(t);
    for (const auto& t : idle_) UnloadTexture(t);
    for (const auto& t : run_) UnloadTexture(t);
    for (const auto& t : stone_) UnloadTexture(t);
    UnloadRenderTexture(screen_);
}

void View::Render(const Game& game, double now) {
    const Map* map = game.GetMap();
    BeginTextureMode(screen_);
    ClearBackground({15, 15, 25, 255});
    if (map) {
        const auto players = game.Show();
        const int mine = game.Me();
        const Shown& me = players[static_cast<size_t>(mine)];

        // Your own camera, kept inside the map and on whole pixels
        constexpr float size = kMapTiles * kTile;
        const Vector2 corner = {std::round(std::clamp(me.x + 8 - kWidth / 2.0f, 0.0f, size - kWidth)),
                                std::round(std::clamp(me.y + 11 - kHeight / 2.0f, 0.0f, size - kHeight))};
        DrawMap(*map, corner);

        Camera2D camera{};
        camera.target = corner;
        camera.zoom = 1;
        BeginMode2D(camera);
        // Whoever is lower on the screen stands in front
        std::array<int, kSlots> order = {0, 1, 2, 3};
        std::sort(order.begin(), order.end(), [&](int a, int b) {
            return players[static_cast<size_t>(a)].y < players[static_cast<size_t>(b)].y;
        });
        for (int slot : order) DrawPlayer(players[static_cast<size_t>(slot)], slot, slot == mine, now);
        EndMode2D();
    }
    EndTextureMode();
}

void View::Present() const {
    ClearBackground(BLACK);
    const float scale = std::min(static_cast<float>(GetScreenWidth()) / kWidth, static_cast<float>(GetScreenHeight()) / kHeight);
    const float w = kWidth * scale, h = kHeight * scale;
    DrawTexturePro(screen_.texture, {0, 0, kWidth, -kHeight},
                   {(static_cast<float>(GetScreenWidth()) - w) / 2, (static_cast<float>(GetScreenHeight()) - h) / 2, w, h},
                   {0, 0}, 0, WHITE);
}

void View::DrawMap(const Map& map, Vector2 corner) const {
    const int cx = static_cast<int>(corner.x), cy = static_cast<int>(corner.y);
    for (int y = cy / kTile; y <= (cy + kHeight) / kTile; y++) {
        for (int x = cx / kTile; x <= (cx + kWidth) / kTile; x++) {
            // Mixed up, but always the same for the same tile
            const uint32_t mix = (static_cast<uint32_t>(x) * 374761393u + static_cast<uint32_t>(y) * 668265263u) * 1274126177u;
            const Texture2D& t = map.Solid(x, y) ? stone_[Which(map, x, y)] : dirt_[mix >> 30];
            DrawTexture(t, x * kTile - cx, y * kTile - cy, WHITE);
        }
    }
}

void View::DrawPlayer(const Shown& p, int slot, bool me, double now) const {
    if (p.state == Player::State::Away) return;
    const bool down = p.state == Player::State::Down;
    const auto frame = static_cast<size_t>(now * 10) % 4;
    const Texture2D& t = down ? idle_[0] : p.moving ? run_[frame] : idle_[frame];
    const float w = static_cast<float>(t.width), h = static_cast<float>(t.height);

    const Rectangle from = {0, 0, p.right ? w : -w, h};
    if (down) DrawTexturePro(t, from, {p.x + 8, p.y + 11, w, h}, {w / 2, h / 2}, 90, GRAY);
    else DrawTexturePro(t, from, {p.x, p.y, w, h}, {0, 0}, 0, kColors[slot]);

    if (me) return;
    const char* name = TextFormat("P%d", slot + 1);
    DrawText(name, static_cast<int>(p.x) + 8 - MeasureText(name, 10) / 2, static_cast<int>(p.y) - 11, 10, kColors[slot]);
}

}  // namespace Uprising
