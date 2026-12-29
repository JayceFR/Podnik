#pragma once
// The host's list of who is playing. Decision D5 lives here: a player whose connection drops
// keeps their place for 60 seconds, and gets it back by showing their token.
//
// No sockets, so it can be tested with made-up addresses and times.

#include "net/UdpSocket.hpp"

#include <array>
#include <random>
#include <vector>

namespace Net {

constexpr int kMaxPlayers = 4;          // slot 0 is the host, guests get 1-3
constexpr double kSilence = 5;          // seconds without a packet until someone counts as dropped
constexpr double kRejoinSeconds = 60;   // how long their place is kept

class Players {
public:
    struct JoinResult {
        bool accepted = false;
        int slot = 0;
        uint32_t token = 0;     // proves who you are when you come back
        bool fresh = false;     // false: they only asked again because our answer got lost
        bool rejoined = false;
    };
    struct Change {
        int slot;
        bool left;  // true: gone for good. false: dropped, may come back
    };

    // `salt` is picked anew for every attempt to connect. `token` is 0 for a new player.
    JoinResult Join(const Address& from, uint32_t salt, uint32_t token, double now);

    // A packet came in. Returns the slot, or -1 if this address isn't a connected player.
    int Heard(const Address& from, double now);

    // Frees a place at once. Returns the slot, or -1 if nobody has that token.
    int Leave(uint32_t token);

    std::vector<Change> Update(double now);

    bool Connected(int slot) const { return Valid(slot) && players_[slot].state == State::Connected; }
    const Address& AddressOf(int slot) const { return players_[slot].address; }
    uint32_t TokenOf(int slot) const { return players_[slot].token; }

private:
    enum class State { Empty, Connected, Dropped };
    struct Player {
        State state = State::Empty;
        Address address;
        uint32_t salt = 0;
        uint32_t token = 0;
        double since = 0;  // Connected: last heard. Dropped: when that happened
    };
    static bool Valid(int slot) { return slot > 0 && slot < kMaxPlayers; }

    std::array<Player, kMaxPlayers> players_{};
    std::random_device random_;
};

}  // namespace Net
