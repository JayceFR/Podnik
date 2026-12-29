#include "game/HostGame.hpp"

#include "net/Finder.hpp"

#include <algorithm>
#include <cmath>

namespace Uprising {

HostGame::HostGame(uint32_t seed) : map_(seed) { before_[0] = players_[0] = SpawnPlayer(map_, 0); }

bool HostGame::Open(uint16_t port) {
    if (!host_.Open(port)) return false;
    const auto own = Net::LocalAddresses();
    where_ = own.empty() ? "(NO WI-FI)" : Net::ToString({own[0], host_.Port()});
    return true;
}

void HostGame::Update(double now, Input input) {
    for (const auto& event : host_.Update(now)) OnEvent(event);

    // After a long pause, carry on from here instead of racing to catch up
    if (nextTick_ < 0 || now - nextTick_ > 0.25) nextTick_ = now;
    while (now >= nextTick_) {
        nextTick_ += kTickSeconds;
        Tick(now, input);
    }
    part_ = static_cast<float>(std::clamp(1 - (nextTick_ - now) / kTickSeconds, 0.0, 1.0));
}

void HostGame::OnEvent(const Net::HostEvent& event) {
    using Type = Net::HostEvent::Type;
    const auto slot = static_cast<size_t>(event.slot);
    Player& p = players_[slot];
    switch (event.type) {
        case Type::Joined:
            before_[slot] = p = SpawnPlayer(map_, event.slot);
            guests_[slot] = {};
            host_.SendMessage(event.slot, Pack(MapMessage{map_.Seed()}));
            break;
        case Type::Rejoined:
            p.state = Player::State::Up;  // until there's reviving, coming back is enough
            guests_[slot] = {};
            host_.SendMessage(event.slot, Pack(MapMessage{map_.Seed()}));
            break;
        case Type::Dropped:
            p.state = Player::State::Down;
            p.moving = false;
            break;
        case Type::Left:
            p = {};
            break;
        case Type::Packet:
            if (const auto inputs = UnpackInputs(event.bytes)) OnInputs(guests_[slot], *inputs);
            break;
        case Type::Message:
            break;
    }
}

void HostGame::OnInputs(Guest& guest, const Inputs& inputs) {
    // Most of these came before: only the ones after `newest` are new
    if (inputs.newest <= guest.newest) return;
    const size_t fresh = std::min<size_t>(inputs.newest - guest.newest, inputs.list.size());
    guest.waiting.insert(guest.waiting.end(), inputs.list.end() - static_cast<std::ptrdiff_t>(fresh), inputs.list.end());
    while (guest.waiting.size() > kMaxInputs) guest.waiting.pop_front();
    guest.newest = inputs.newest;
}

void HostGame::Tick(double now, Input input) {
    before_ = players_;
    Move(players_[0], input, map_);

    for (size_t slot = 1; slot < kSlots; slot++) {
        Guest& g = guests_[slot];
        Player& p = players_[slot];
        if (p.state != Player::State::Up) continue;
        if (g.waiting.empty()) {
            // Their inputs are late. They'll be used when they come, so nobody gets pulled back.
            if (++g.idle > 5) p.moving = false;
            continue;
        }
        g.idle = 0;
        // Normally one per tick. If a burst came in after a hiccup, catch up gently.
        for (int n = g.waiting.size() > 6 ? 2 : 1; n > 0; n--) {
            Move(p, g.waiting.front(), map_);
            g.waiting.pop_front();
        }
    }

    tick_++;
    if (!SendsOn(tick_)) return;
    Snapshot s;
    s.tick = tick_;
    s.players = players_;
    for (int slot = 1; slot < kSlots; slot++) {
        s.lastInput = guests_[static_cast<size_t>(slot)].Used();
        host_.SendPacket(slot, Pack(s), now);
    }
}

std::array<Shown, kSlots> HostGame::Show() const {
    std::array<Shown, kSlots> shown;
    for (size_t i = 0; i < kSlots; i++) shown[i] = Between(before_[i], players_[i], part_);
    return shown;
}

std::string HostGame::Status() const {
    std::string text = "HOST " + where_;
    for (int slot = 1; slot < kSlots; slot++) {
        if (!host_.Connected(slot)) continue;
        text += "  P" + std::to_string(slot + 1) + " " + std::to_string(std::lround(host_.LinkOf(slot).Rtt() * 1000)) + "ms";
    }
    return text;
}

}  // namespace Uprising
