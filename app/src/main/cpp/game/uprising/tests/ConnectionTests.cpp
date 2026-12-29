// Real sockets on this computer, but a made-up clock, so a minute passes in no time.

#include "net/Connection.hpp"
#include "net/Finder.hpp"

#include <cstdio>

using namespace Net;

static int failures = 0;
#define CHECK(condition)                                                    \
    do {                                                                    \
        if (!(condition)) {                                                 \
            failures++;                                                     \
            std::printf("  FAIL line %d: %s\n", __LINE__, #condition);      \
        }                                                                   \
    } while (0)

using HE = HostEvent::Type;
using CE = ClientEvent::Type;

struct World {
    double now = 0;
    int ticks = 0;
    Host host;
    std::vector<HostEvent> hostEvents;
    struct Guest {
        Client client;
        std::vector<ClientEvent> events;
        bool asleep = false;
    };
    std::vector<std::unique_ptr<Guest>> guests;

    World() { CHECK(host.Open(0)); }
    Address Where() const { return {0x7F000001, host.Port()}; }

    Guest& Add(BadNetwork::Settings bad = {}) {
        guests.push_back(std::make_unique<Guest>());
        guests.back()->client.Simulate(bad);
        CHECK(guests.back()->client.Open(Where(), now));
        return *guests.back();
    }

    void Run(double seconds) {
        for (int step = static_cast<int>(seconds * 100); step > 0; step--) {
            now += 0.01;
            const bool send = ++ticks % 5 == 0;  // 20 times a second
            for (auto& e : host.Update(now)) hostEvents.push_back(std::move(e));
            for (int s = 1; send && s < kMaxPlayers; s++) host.SendPacket(s, {static_cast<uint8_t>(s)}, now);
            for (auto& g : guests) {
                if (g->asleep) continue;
                for (auto& e : g->client.Update(now)) g->events.push_back(std::move(e));
                if (send) g->client.SendPacket({9}, now);
            }
        }
    }
    int Count(HE type) const {
        int n = 0;
        for (auto& e : hostEvents) n += e.type == type;
        return n;
    }
};
static int Count(const World::Guest& g, CE type) {
    int n = 0;
    for (auto& e : g.events) n += e.type == type;
    return n;
}

static void Joining() {
    World w;
    auto& a = w.Add();
    w.Run(0.5);
    CHECK(a.client.GetState() == Client::State::Connected && a.client.Slot() == 1);
    CHECK(w.Count(HE::Joined) == 1 && w.Count(HE::Packet) > 0 && Count(a, CE::Packet) > 0);
    w.Add();
    w.Add();
    auto& tooMany = w.Add();
    w.Run(0.5);
    CHECK(w.Count(HE::Joined) == 3);
    int refused = 0;
    for (auto& g : w.guests) refused += Count(*g, CE::Ended);
    CHECK(refused == 1);
    CHECK(tooMany.client.GetState() == Client::State::Closed);

    a.client.Close();
    w.Run(0.2);
    CHECK(w.Count(HE::Left) == 1 && !w.host.Connected(1));

    w.host.Close();
    w.Run(0.2);
    CHECK(Count(*w.guests[1], CE::Ended) == 1);
}

// Every message once and in order, both ways, on a terrible connection.
static void Reliable() {
    World w;
    const BadNetwork::Settings awful{0.08, 0.10, 0.30, 0.10};
    w.host.Simulate(awful);
    auto& a = w.Add(awful);
    w.Run(3);
    CHECK(a.client.GetState() == Client::State::Connected);

    const int total = 400;
    int queuedUp = 0, queuedDown = 0;
    for (int i = 0; i < 6000 && (queuedUp < total || queuedDown < total); i++) {
        const auto message = [](int n) { return Message{uint8_t(n >> 8), uint8_t(n)}; };
        if (queuedUp < total && a.client.SendMessage(message(queuedUp))) queuedUp++;
        if (queuedDown < total && w.host.SendMessage(1, message(queuedDown))) queuedDown++;
        w.Run(0.02);
    }
    w.Run(5);

    int up = 0, down = 0;
    bool inOrder = true;
    for (auto& e : w.hostEvents)
        if (e.type == HE::Message) inOrder &= e.bytes.size() == 2 && (e.bytes[0] << 8 | e.bytes[1]) == up++;
    for (auto& e : a.events)
        if (e.type == CE::Message) inOrder &= e.bytes.size() == 2 && (e.bytes[0] << 8 | e.bytes[1]) == down++;
    CHECK(up == total && down == total && inOrder);
    CHECK(Count(a, CE::Dropped) == 0 && w.Count(HE::Dropped) == 0);
    std::printf("  ping %.0f ms, lost %d\n", a.client.GetLink().Rtt() * 1000, a.client.GetLink().Lost());
}

static void ComingBack() {
    World w;
    auto& a = w.Add();
    auto& b = w.Add();
    w.Run(0.5);
    const int slot = a.client.Slot();

    a.asleep = true;
    w.Run(6);
    CHECK(w.Count(HE::Dropped) == 1 && !w.host.Connected(slot));
    CHECK(b.client.GetState() == Client::State::Connected);
    a.asleep = false;
    w.Run(1);
    CHECK(w.Count(HE::Rejoined) == 1 && a.client.Slot() == slot && w.host.Connected(slot));
    CHECK(Count(a, CE::Dropped) == 1 && Count(a, CE::Connected) == 2);

    // Messages work again after a rejoin
    CHECK(a.client.SendMessage({1, 2, 3}) && w.host.SendMessage(slot, {4}));
    w.Run(0.5);
    CHECK(w.Count(HE::Message) == 1 && Count(a, CE::Message) == 1);

    a.asleep = true;
    w.Run(70);
    CHECK(w.Count(HE::Left) == 1);
    a.asleep = false;
    w.Run(1);
    CHECK(w.Count(HE::Joined) == 3);  // too late to get the old place, but it's free, so join anew
}

static void Strangers() {
    World w;
    auto& a = w.Add();
    w.Run(0.5);
    const size_t before = a.events.size();
    UdpSocket stranger;
    CHECK(stranger.Open(0));
    std::mt19937 random(7);
    for (int i = 0; i < 5000; i++) {
        uint8_t junk[64];
        for (uint8_t& b : junk) b = static_cast<uint8_t>(random());
        // Half of them start like our own packets
        const uint8_t ours[] = {0x50, 0x4F, static_cast<uint8_t>(i % 4 ? 0x44 : 0x4A), 0x01};
        if (i % 2) std::copy(ours, ours + 4, junk);
        if (i % 8 == 4) junk[4] = 2;
        stranger.SendTo(w.Where(), junk, random() % 65);
        if (i % 50 == 0) w.Run(0.01);
    }
    w.Run(0.5);
    CHECK(a.client.GetState() == Client::State::Connected && a.events.size() > before);
    CHECK(w.Count(HE::Message) == 0 && w.Count(HE::Dropped) == 0 && w.Count(HE::Left) == 0);

    // Broken contents must not crash or deliver anything
    ReliableReceiver receiver;
    std::vector<Message> out;
    for (int i = 0; i < 20000; i++) {
        uint8_t junk[40];
        for (uint8_t& b : junk) b = static_cast<uint8_t>(random() % 4);
        ByteReader reader(junk, random() % 41);
        const size_t had = out.size();
        if (!receiver.Read(reader, out)) CHECK(out.size() == had);
    }
}

static void NobodyHome() {
    UdpSocket silent;
    CHECK(silent.Open(0));
    Client c;
    CHECK(c.Open({0x7F000001, silent.LocalPort()}, 0));
    int ended = 0;
    for (double now = 0; now < 12; now += 0.05)
        for (auto& e : c.Update(now)) ended += e.type == CE::Ended;
    CHECK(ended == 1 && c.GetState() == Client::State::Closed);
}

static void Finding() {
    World w;
    w.Add();
    w.Run(0.5);
    // The same host at two addresses is still one game
    Finder finder;
    CHECK(finder.Open({0x7F000001, 0x7F000002, 0x7F000003}, w.host.Port()));
    std::vector<FoundGame> games;
    for (int i = 0; i < 100; i++) games = finder.Update(w.now), w.Run(0.02);
    CHECK(games.size() == 1 && games[0].players == 2 && games[0].where == w.Where());
    w.host.Close();
    for (int i = 0; i < 400; i++) games = finder.Update(w.now += 0.02);
    CHECK(games.empty());
}

int main() {
    struct { const char* name; void (*run)(); } tests[] = {
        {"joining, a full game, leaving", Joining}, {"messages on a terrible connection", Reliable},
        {"dropping and coming back", ComingBack},   {"junk from strangers", Strangers},
        {"nobody answers", NobodyHome},              {"finding games", Finding},
    };
    for (auto& t : tests) {
        const int before = failures;
        std::printf("%s\n", t.name);
        t.run();
        if (failures == before) std::puts("  passed");
    }
    return failures ? 1 : 0;
}
