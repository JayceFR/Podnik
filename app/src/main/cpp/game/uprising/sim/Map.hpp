#pragma once
// The map: 3x3 sectors of 64x64 tiles, made from a seed. The same seed gives the same map on
// every phone (decision D4), so it only uses whole numbers and its own random generator:
// rand() can differ between devices.

#include <cstdint>
#include <vector>

namespace Uprising {

constexpr int kTile = 16;  // pixels
constexpr int kSector = 64;
constexpr int kSectors = 3;
constexpr int kMapTiles = kSector * kSectors;

class Random {
public:
    explicit Random(uint32_t seed) : state_(seed) {}
    uint32_t Next();                    // splitmix32
    int Below(int n) { return static_cast<int>(Next() % static_cast<uint32_t>(n)); }

private:
    uint32_t state_;
};

struct TilePos {
    int x, y;
};

class Map {
public:
    explicit Map(uint32_t seed);

    uint32_t Seed() const { return seed_; }
    bool Solid(int x, int y) const {
        if (x < 0 || y < 0 || x >= kMapTiles || y >= kMapTiles) return true;
        return solid_[static_cast<size_t>(y * kMapTiles + x)] != 0;
    }
    TilePos Spawn(int slot) const;  // everyone starts in the same room

private:
    struct Room {
        int x, y, w, h;  // in map tiles
        TilePos Center() const { return {x + w / 2, y + h / 2}; }
    };
    void Dig(int x, int y);
    void DigCorridor(TilePos a, TilePos b, Random& random);
    void RemoveThinWalls();

    uint32_t seed_;
    std::vector<uint8_t> solid_;
    TilePos start_{};
};

}  // namespace Uprising
