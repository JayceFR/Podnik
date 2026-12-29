#include "sim/Map.hpp"

#include <algorithm>

namespace Uprising {

uint32_t Random::Next() {
    uint32_t z = (state_ += 0x9E3779B9u);
    z = (z ^ (z >> 16)) * 0x21F0AAADu;
    z = (z ^ (z >> 15)) * 0x735A2D97u;
    return z ^ (z >> 15);
}

// Same idea as survival's map.c: rooms joined by corridors three tiles wide, then neighbouring
// sectors joined twice.
Map::Map(uint32_t seed) : seed_(seed), solid_(static_cast<size_t>(kMapTiles * kMapTiles), 1) {
    constexpr int kRooms = 8;
    Random random(seed);
    std::vector<Room> rooms[kSectors][kSectors];

    for (int sy = 0; sy < kSectors; sy++) {
        for (int sx = 0; sx < kSectors; sx++) {
            auto& list = rooms[sy][sx];
            for (int i = 0; i < kRooms; i++) {
                Room r;
                r.w = 6 + random.Below(6);
                r.h = 6 + random.Below(6);
                r.x = sx * kSector + 2 + random.Below(kSector - r.w - 2);
                r.y = sy * kSector + 2 + random.Below(kSector - r.h - 2);
                for (int y = r.y; y < r.y + r.h; y++)
                    for (int x = r.x; x < r.x + r.w; x++) Dig(x, y);
                list.push_back(r);
                if (i == 0) continue;
                DigCorridor(list[static_cast<size_t>(i - 1)].Center(), r.Center(), random);
                if (random.Below(3) == 0)
                    DigCorridor(r.Center(), list[static_cast<size_t>(random.Below(i))].Center(), random);
            }
        }
    }

    const auto any = [&](const std::vector<Room>& list) { return list[static_cast<size_t>(random.Below(kRooms))].Center(); };
    const auto byX = [](const Room& a, const Room& b) { return a.x < b.x; };
    const auto byY = [](const Room& a, const Room& b) { return a.y < b.y; };
    for (int sy = 0; sy < kSectors; sy++) {
        for (int sx = 0; sx < kSectors; sx++) {
            const auto& here = rooms[sy][sx];
            if (sx + 1 < kSectors) {
                const auto& right = rooms[sy][sx + 1];
                DigCorridor(std::max_element(here.begin(), here.end(), byX)->Center(),
                            std::min_element(right.begin(), right.end(), byX)->Center(), random);
                const TilePos from = any(here), to = any(right);  // in this order on every compiler
                DigCorridor(from, to, random);
            }
            if (sy + 1 < kSectors) {
                const auto& below = rooms[sy + 1][sx];
                DigCorridor(std::max_element(here.begin(), here.end(), byY)->Center(),
                            std::min_element(below.begin(), below.end(), byY)->Center(), random);
                const TilePos from = any(here), to = any(below);
                DigCorridor(from, to, random);
            }
        }
    }
    RemoveThinWalls();
    start_ = rooms[0][0][0].Center();
}

void Map::Dig(int x, int y) {
    if (x < 1 || y < 1 || x >= kMapTiles - 1 || y >= kMapTiles - 1) return;
    solid_[static_cast<size_t>(y * kMapTiles + x)] = 0;
}

void Map::DigCorridor(TilePos a, TilePos b, Random& random) {
    const TilePos corner = random.Below(2) ? TilePos{b.x, a.y} : TilePos{a.x, b.y};
    const auto line = [&](TilePos p, TilePos q) {
        for (int y = std::min(p.y, q.y) - 1; y <= std::max(p.y, q.y) + 1; y++)
            for (int x = std::min(p.x, q.x) - 1; x <= std::max(p.x, q.x) + 1; x++) Dig(x, y);
    };
    line(a, corner);
    line(corner, b);
}

// There's no artwork for a wall one tile thick
void Map::RemoveThinWalls() {
    for (bool changed = true; changed;) {
        changed = false;
        for (int y = 1; y < kMapTiles - 1; y++) {
            for (int x = 1; x < kMapTiles - 1; x++) {
                if (!Solid(x, y)) continue;
                if ((!Solid(x - 1, y) && !Solid(x + 1, y)) || (!Solid(x, y - 1) && !Solid(x, y + 1))) {
                    Dig(x, y);
                    changed = true;
                }
            }
        }
    }
}

TilePos Map::Spawn(int slot) const {
    return {start_.x + (slot % 2 ? 1 : -1), start_.y + (slot / 2 ? 1 : -1)};
}

}  // namespace Uprising
