#include "game/ClientGame.hpp"

#include <algorithm>
#include <cmath>

namespace Uprising {

constexpr double kViewDelay = 4;  // ticks

void ClientGame::Update(double now, Input input) {
    using Type = Net::ClientEvent::Type;
    for (const auto& event : client_.Update(now)) {
        if (event.type == Type::Connected) {
            // New connection, so the numbering starts again
            unconfirmed_.clear();
            snapshots_.clear();
            newestInput_ = 0;
        } else if (event.type == Type::Message) {
            if (const auto m = UnpackMap(event.bytes))
                if (!map_ || map_->Seed() != m->seed) map_ = std::make_unique<Map>(m->seed);
        } else if (event.type == Type::Packet && map_) {
            if (const auto s = UnpackSnapshot(event.bytes)) OnSnapshot(*s, now);
        }
    }

    const double passed = last_ < 0 ? 0 : now - last_;
    last_ = now;
    if (nextTick_ < 0 || now - nextTick_ > 0.25) nextTick_ = now;
    while (now >= nextTick_) {
        nextTick_ += kTickSeconds;
        Tick(now, input);
    }
    part_ = static_cast<float>(std::clamp(1 - (nextTick_ - now) / kTickSeconds, 0.0, 1.0));

    const float fade = static_cast<float>(std::exp(-10 * passed));
    errorX_ *= fade;
    errorY_ *= fade;
    MoveViewTime(now, passed);
}

void ClientGame::OnSnapshot(const Snapshot& s, double now) {
    if (!snapshots_.empty() && s.tick <= snapshots_.back().tick) return;  // overtaken by a newer one
    if (s.lastInput > newestInput_) return;                               // nonsense
    const bool first = snapshots_.empty();
    snapshots_.push_back(s);
    newestAt_ = now;
    if (first) viewTick_ = s.tick - kViewDelay;

    while (!unconfirmed_.empty() && newestInput_ - unconfirmed_.size() < s.lastInput) unconfirmed_.pop_front();
    Player real = s.players[static_cast<size_t>(Me())];
    for (Input in : unconfirmed_) Move(real, in, *map_);

    const int dx = real.x - me_.x, dy = real.y - me_.y;
    if (first || real.state != me_.state) {
        meBefore_ = me_ = real;
        errorX_ = errorY_ = 0;
        return;
    }
    if (dx == 0 && dy == 0) return;

    corrections_++;
    me_ = real;
    meBefore_.x += dx;
    meBefore_.y += dy;
    errorX_ -= static_cast<float>(dx) / kUnit;
    errorY_ -= static_cast<float>(dy) / kUnit;
    if (std::hypot(errorX_, errorY_) > 64) errorX_ = errorY_ = 0;  // too far to glide
}

void ClientGame::Tick(double now, Input input) {
    if (snapshots_.empty()) {
        client_.SendPacket(Pack(Inputs{}), now);  // keeps the connection going
        return;
    }
    if (client_.GetState() != Net::Client::State::Connected) {
        meBefore_ = me_;
        return;
    }
    meBefore_ = me_;
    Move(me_, input, *map_);
    unconfirmed_.push_back(input);
    if (unconfirmed_.size() > kMaxInputs) unconfirmed_.pop_front();
    newestInput_++;

    tick_++;
    if (SendsOn(tick_)) client_.SendPacket(Pack(Inputs{newestInput_, {unconfirmed_.begin(), unconfirmed_.end()}}), now);
}

// Runs at the host's speed, a little faster or slower when it drifts from where it should be.
void ClientGame::MoveViewTime(double now, double passed) {
    if (snapshots_.empty()) return;
    const double wanted = snapshots_.back().tick + (now - newestAt_) * kTicksPerSecond - kViewDelay;
    const double off = wanted - viewTick_;
    if (std::abs(off) > 15) viewTick_ = wanted;
    else viewTick_ += passed * kTicksPerSecond * (1 + std::clamp(off * 0.05, -0.1, 0.1));
    while (snapshots_.size() > 2 && snapshots_[1].tick <= viewTick_) snapshots_.pop_front();
}

std::array<Shown, kSlots> ClientGame::Show() const {
    std::array<Shown, kSlots> shown;
    if (snapshots_.empty()) return shown;

    const Snapshot& a = snapshots_.front();
    const Snapshot& b = snapshots_.size() > 1 ? snapshots_[1] : a;
    const double length = b.tick - a.tick;
    const float part = length > 0 ? static_cast<float>(std::clamp((viewTick_ - a.tick) / length, 0.0, 1.0)) : 1;
    for (size_t i = 0; i < kSlots; i++) {
        const bool appeared = a.players[i].state == Player::State::Away;
        shown[i] = Between(appeared ? b.players[i] : a.players[i], b.players[i], part);
    }

    Shown& me = shown[static_cast<size_t>(Me())];
    me = Between(meBefore_, me_, part_);
    me.x += errorX_;
    me.y += errorY_;
    return shown;
}

std::string ClientGame::Status() const {
    using State = Net::Client::State;
    if (client_.GetState() == State::Closed) return "THE GAME IS OVER";
    if (client_.GetState() == State::Connecting) return snapshots_.empty() ? "CONNECTING" : "CONNECTION LOST, RETRYING";
    return "P" + std::to_string(Me() + 1) + "  " + std::to_string(std::lround(client_.GetLink().Rtt() * 1000)) + "ms";
}

}  // namespace Uprising
