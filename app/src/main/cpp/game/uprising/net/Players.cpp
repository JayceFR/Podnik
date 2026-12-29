#include "net/Players.hpp"

namespace Net {

Players::JoinResult Players::Join(const Address& from, uint32_t salt, uint32_t token, double now) {
    for (int slot = 1; slot < kMaxPlayers; slot++) {
        Player& p = players_[slot];
        if (p.state == State::Connected && p.address == from && p.salt == salt) {
            p.since = now;
            return {true, slot, p.token, false, false};
        }
    }

    // Coming back. They may have noticed the drop before we did, so Connected is fine too.
    if (token != 0) {
        for (int slot = 1; slot < kMaxPlayers; slot++) {
            Player& p = players_[slot];
            if (p.state != State::Empty && p.token == token) {
                p = {State::Connected, from, salt, token, now};
                return {true, slot, token, true, true};
            }
        }
    }

    for (int slot = 1; slot < kMaxPlayers; slot++) {
        Player& p = players_[slot];
        if (p.state != State::Empty) continue;
        uint32_t fresh = 0;
        while (fresh == 0) fresh = random_();
        p = {State::Connected, from, salt, fresh, now};
        return {true, slot, fresh, true, false};
    }
    return {};
}

int Players::Heard(const Address& from, double now) {
    for (int slot = 1; slot < kMaxPlayers; slot++) {
        Player& p = players_[slot];
        if (p.state == State::Connected && p.address == from) {
            p.since = now;
            return slot;
        }
    }
    return -1;
}

int Players::Leave(uint32_t token) {
    for (int slot = 1; slot < kMaxPlayers; slot++) {
        if (players_[slot].state != State::Empty && players_[slot].token == token) {
            players_[slot] = {};
            return slot;
        }
    }
    return -1;
}

std::vector<Players::Change> Players::Update(double now) {
    std::vector<Change> changes;
    for (int slot = 1; slot < kMaxPlayers; slot++) {
        Player& p = players_[slot];
        if (p.state == State::Connected && now - p.since > kSilence) {
            p.state = State::Dropped;
            p.since = now;
            changes.push_back({slot, false});
        } else if (p.state == State::Dropped && now - p.since > kRejoinSeconds) {
            p = {};
            changes.push_back({slot, true});
        }
    }
    return changes;
}

}  // namespace Net
