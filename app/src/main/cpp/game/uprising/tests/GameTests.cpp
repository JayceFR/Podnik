// The map, the rules, and a host and guests playing over real sockets with a made-up clock.

#include "game/ClientGame.hpp"
#include "game/HostGame.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

using namespace Uprising;

static int failures = 0;
#define CHECK(condition)                                                    \
    do {                                                                    \
        if (!(condition)) {                                                 \
            failures++;                                                     \
            std::printf("  FAIL line %d: %s\n", __LINE__, #condition);      \
        }                                                                   \
    } while (0)

constexpr uint32_t kMapOne = 0x1b8a0be2;

static uint32_t Fingerprint(const Map& map) {
    uint32_t h = 2166136261u;
    for (int y = 0; y < kMapTiles; y++)
        for (int x = 0; x < kMapTiles; x++) h = (h ^ map.Solid(x, y)) * 16777619u;
    return h;
}

static void Maps() {
    CHECK(Fingerprint(Map(1)) == Fingerprint(Map(1)) && Fingerprint(Map(1)) != Fingerprint(Map(2)));
    // If this changes, phones with the old version would build another map: change kProtocolId.
    std::printf("  map 1 is %08x\n", Fingerprint(Map(1)));
    CHECK(Fingerprint(Map(1)) == kMapOne);

    for (uint32_t seed = 0; seed < 100; seed++) {
        const Map map(seed);
        std::vector<char> seen(kMapTiles * kMapTiles, 0);
        std::vector<TilePos> todo{map.Spawn(0)};
        for (int slot = 0; slot < kSlots; slot++) CHECK(!map.Solid(map.Spawn(slot).x, map.Spawn(slot).y));
        size_t reached = 0, open = 0;
        while (!todo.empty()) {
            const TilePos t = todo.back();
            todo.pop_back();
            if (map.Solid(t.x, t.y) || seen[size_t(t.y * kMapTiles + t.x)]++) continue;
            reached++;
            for (TilePos d : {TilePos{1, 0}, {-1, 0}, {0, 1}, {0, -1}}) todo.push_back({t.x + d.x, t.y + d.y});
        }
        for (int y = 0; y < kMapTiles; y++)
            for (int x = 0; x < kMapTiles; x++) {
                open += !map.Solid(x, y);
                if (x == 0 || y == 0 || x == kMapTiles - 1 || y == kMapTiles - 1) CHECK(map.Solid(x, y));
            }
        CHECK(reached == open);  // no closed-off rooms
    }
}

static bool Free(const Player& p, const Map& map) {
    const int t = kTile * kUnit;
    return !map.Solid(p.x / t, p.y / t) && !map.Solid((p.x + kBody - 1) / t, p.y / t) &&
           !map.Solid(p.x / t, (p.y + kBody - 1) / t) && !map.Solid((p.x + kBody - 1) / t, (p.y + kBody - 1) / t);
}

// Holds a random direction for a while, like a player would
struct Wanderer {
    Random random;
    Input in{};
    int left = 0;
    Input Next() {
        if (left-- <= 0) {
            left = 5 + random.Below(40);
            in = {static_cast<int8_t>(random.Below(255) - 127), static_cast<int8_t>(random.Below(255) - 127)};
        }
        return in;
    }
};

static void Walls() {
    const Map map(3);
    for (int slot = 0; slot < kSlots; slot++) {
        Player p = SpawnPlayer(map, slot);
        Wanderer w{Random(uint32_t(slot))};
        for (int i = 0; i < 50000; i++) {
            const Player before = p;
            Move(p, w.Next(), map);
            const double step = std::hypot(p.x - before.x, p.y - before.y);
            const bool fine = Free(p, map) && step <= kSpeed + 1;
            CHECK(fine);
            if (!fine) return;
        }
    }
    Player p = SpawnPlayer(map, 0), q = p;
    Move(p, {127, 0}, map);
    Move(q, {-128, -128}, map);
    CHECK(p.x - SpawnPlayer(map, 0).x == kSpeed);
    CHECK(std::hypot(q.x - SpawnPlayer(map, 0).x, q.y - SpawnPlayer(map, 0).y) <= kSpeed);
}

struct Table {
    double now = 100;
    HostGame host{7};
    ClientGame a, b;
    Wanderer wh{Random(1)}, wa{Random(2)}, wb{Random(3)};
    bool walking = true, asleep = false;
    float biggestJump = 0;  // pixels between two frames, of anyone on a's screen
    std::array<Shown, kSlots> last{};

    explicit Table(Net::BadNetwork::Settings bad) {
        host.Simulate(bad), a.Simulate(bad), b.Simulate(bad);
        CHECK(host.Open(0));
        const Net::Address where{0x7F000001, host.Port()};
        CHECK(a.Open(where, now) && b.Open(where, now));
    }
    void Run(double seconds) {
        for (int i = 0; i < seconds * 60; i++) {
            now += 1.0 / 60;
            const Input stop{};
            host.Update(now, walking ? wh.Next() : stop);
            if (!asleep) a.Update(now, walking ? wa.Next() : stop);
            b.Update(now, walking ? wb.Next() : stop);
            if (asleep) continue;
            const auto shown = a.Show();
            for (size_t s = 0; s < kSlots; s++)
                if (last[s].state == Player::State::Up && shown[s].state == Player::State::Up)
                    biggestJump = std::max(biggestJump, std::hypot(shown[s].x - last[s].x, shown[s].y - last[s].y));
            last = shown;
        }
    }
    // Once everyone stands still, all three screens must agree exactly
    void CheckAgree() {
        walking = false;
        Run(2);
        for (const ClientGame* c : {&a, &b}) {
            const auto shown = c->Show(), real = host.Show();
            for (size_t s = 0; s < kSlots; s++)
                CHECK(shown[s].state == real[s].state && std::hypot(shown[s].x - real[s].x, shown[s].y - real[s].y) < 0.01f);
        }
        walking = true;
    }
};

static void Good() {
    Table t({});
    t.Run(1);
    CHECK(t.a.GetMap() && t.a.GetMap()->Seed() == 7 && t.a.Me() != t.b.Me());
    t.biggestJump = 0;
    t.Run(30);
    std::printf("  corrections %d, biggest step %.1f px a frame\n", t.a.Corrections() + t.b.Corrections(), t.biggestJump);
    CHECK(t.a.Corrections() == 0 && t.b.Corrections() == 0);
    CHECK(t.biggestJump < 6);  // walking is 5 px a frame
    t.CheckAgree();
}

static void Bad() {
    Table t({0.06, 0.03, 0.10, 0.05});  // ping 150-200 ms, 1 in 10 lost
    t.Run(3);
    CHECK(t.a.GetMap() && t.b.GetMap());
    t.biggestJump = 0;
    t.Run(60);
    std::printf("  corrections %d, biggest step %.1f px a frame\n", t.a.Corrections() + t.b.Corrections(), t.biggestJump);
    CHECK(t.a.Corrections() == 0 && t.b.Corrections() == 0);
    CHECK(t.biggestJump < 20);
    t.CheckAgree();
}

// Your own phone must react in the same tick, whatever the ping
static void Instant() {
    Table t({0.2, 0, 0, 0});
    t.walking = false;
    t.Run(3);
    const Player before = t.a.Predicted();
    for (int i = 0; i < 3; i++) t.a.Update(t.now += 1.0 / 60, {127, 0});
    CHECK(t.a.Predicted().x > before.x);
}

static void Dropping() {
    Table t({});
    t.Run(1);
    const auto slot = static_cast<size_t>(t.a.Me());
    t.asleep = true;
    t.Run(7);
    CHECK(t.host.Real()[slot].state == Player::State::Down);
    CHECK(t.b.Show()[slot].state == Player::State::Down);
    const int x = t.host.Real()[slot].x;
    t.asleep = false;
    t.walking = false;
    t.Run(2);
    CHECK(t.host.Real()[slot].state == Player::State::Up && t.host.Real()[slot].x == x);
    CHECK(static_cast<size_t>(t.a.Me()) == slot);
    t.walking = true;
    t.Run(5);
    t.CheckAgree();
}

static void Packets() {
    Snapshot s;
    s.tick = 123456;
    s.lastInput = 99;
    s.players[0] = {Player::State::Up, 1000, 49000, false, true};
    s.players[2] = {Player::State::Down, 5, 6, true, false};
    const Bytes bytes = Pack(s);
    const auto back = UnpackSnapshot(bytes);
    CHECK(back && back->tick == s.tick && back->lastInput == 99 && back->players[0].y == 49000 &&
          !back->players[0].right && back->players[0].moving && back->players[2].state == Player::State::Down);
    for (size_t n = 0; n < bytes.size(); n++) CHECK(!UnpackSnapshot({bytes.begin(), bytes.begin() + std::ptrdiff_t(n)}));

    const auto inputs = UnpackInputs(Pack(Inputs{5, {{-127, 3}, {4, -5}}}));
    CHECK(inputs && inputs->newest == 5 && inputs->list.size() == 2 && inputs->list[0].x == -127 && inputs->list[1].y == -5);
    CHECK(!UnpackInputs(Pack(Inputs{1, {{0, 0}, {0, 0}}})));  // more inputs than ever existed
    CHECK(!UnpackMap({2, 0, 0, 0, 0}) && UnpackMap(Pack(MapMessage{77}))->seed == 77);
}

int main() {
    struct { const char* name; void (*run)(); } tests[] = {
        {"maps", Maps}, {"walls", Walls}, {"packets", Packets}, {"three players, good connection", Good},
        {"three players, bad connection", Bad}, {"moving feels instant", Instant}, {"dropping and coming back", Dropping},
    };
    for (auto& t : tests) {
        const int before = failures;
        std::printf("%s\n", t.name);
        t.run();
        if (failures == before) std::puts("  passed");
    }
    return failures ? 1 : 0;
}
