#include "sim/Player.hpp"

namespace Uprising {

namespace {

constexpr int kTileUnits = kTile * kUnit;
static_assert(kSpeed < kTileUnits, "faster than a tile per tick could jump through walls");

bool InWall(int x, int y, const Map& map) {
    if (x < 0 || y < 0) return true;
    for (int ty = y / kTileUnits; ty <= (y + kBody - 1) / kTileUnits; ty++)
        for (int tx = x / kTileUnits; tx <= (x + kBody - 1) / kTileUnits; tx++)
            if (map.Solid(tx, ty)) return true;
    return false;
}

// Where to stop when moving to `to` would hit a wall: right against it
int Against(int to, int step) {
    if (step > 0) return (to + kBody - 1) / kTileUnits * kTileUnits - kBody;
    return (to + kTileUnits) / kTileUnits * kTileUnits;
}

}  // namespace

Player SpawnPlayer(const Map& map, int slot) {
    const TilePos t = map.Spawn(slot);
    Player p;
    p.state = Player::State::Up;
    p.x = t.x * kTileUnits;
    p.y = t.y * kTileUnits;
    return p;
}

void Move(Player& p, Input input, const Map& map) {
    p.moving = false;
    if (p.state != Player::State::Up) return;

    int ix = input.x, iy = input.y;
    // Diagonals aren't faster, whatever the other side sends
    const int squared = ix * ix + iy * iy;
    if (squared > 127 * 127) {
        int length = 127;
        while (length * length < squared) length++;
        ix = ix * 127 / length;
        iy = iy * 127 / length;
    }
    const int dx = ix * kSpeed / 127, dy = iy * kSpeed / 127;
    if (dx == 0 && dy == 0) return;
    p.moving = true;
    if (dx != 0) p.right = dx > 0;

    // One direction at a time, so you slide along walls
    if (dx != 0) p.x = InWall(p.x + dx, p.y, map) ? Against(p.x + dx, dx) : p.x + dx;
    if (dy != 0) p.y = InWall(p.x, p.y + dy, map) ? Against(p.y + dy, dy) : p.y + dy;
}

}  // namespace Uprising
