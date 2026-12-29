#pragma once
// A guest's phone. Everything it knows from the host is a little old, and it hides that in two
// ways:
//
//   You (prediction, D3): your input is applied at once, without waiting. When the host's answer
//   arrives, we start from its position and apply the inputs it hadn't seen yet again. Normally
//   that ends up exactly where we already were.
//
//   Others (interpolation): drawn about 130 ms in the past, so there's nearly always a snapshot
//   from before and one from after that moment, and we can glide from one to the other.

#include "game/Game.hpp"
#include "game/Protocol.hpp"
#include "net/Connection.hpp"

#include <deque>
#include <memory>

namespace Uprising {

class ClientGame : public Game {
public:
    bool Open(const Net::Address& host, double now) { return client_.Open(host, now); }

    void Update(double now, Input input) override;
    void Simulate(Net::BadNetwork::Settings bad) override { client_.Simulate(bad); }

    const Map* GetMap() const override { return snapshots_.empty() ? nullptr : map_.get(); }
    std::array<Shown, kSlots> Show() const override;
    int Me() const override { return client_.Slot(); }
    std::string Status() const override;
    bool Over() const override { return client_.GetState() == Net::Client::State::Closed; }

    const Player& Predicted() const { return me_; }
    int Corrections() const { return corrections_; }  // how often the prediction was wrong

private:
    void OnSnapshot(const Snapshot& s, double now);
    void Tick(double now, Input input);
    void MoveViewTime(double now, double passed);

    Net::Client client_;
    std::unique_ptr<Map> map_;

    // You
    Player me_{};
    Player meBefore_{};
    std::deque<Input> unconfirmed_;
    uint32_t newestInput_ = 0;
    float errorX_ = 0, errorY_ = 0;  // pixels. A correction fades out instead of jumping
    int corrections_ = 0;

    // Others
    std::deque<Snapshot> snapshots_;
    double newestAt_ = 0;
    double viewTick_ = 0;  // the moment being drawn, in host ticks

    uint32_t tick_ = 0;
    double nextTick_ = -1;
    double last_ = -1;
    float part_ = 0;
};

}  // namespace Uprising
