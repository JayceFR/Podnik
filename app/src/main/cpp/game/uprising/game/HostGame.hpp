#pragma once
// The host's phone: runs the real game (D1) and tells everyone what happened.

#include "game/Game.hpp"
#include "game/Protocol.hpp"
#include "net/Connection.hpp"

#include <deque>

namespace Uprising {

class HostGame : public Game {
public:
    explicit HostGame(uint32_t seed);
    bool Open(uint16_t port);
    uint16_t Port() const { return host_.Port(); }

    void Update(double now, Input input) override;
    void Simulate(Net::BadNetwork::Settings bad) override { host_.Simulate(bad); }

    const Map* GetMap() const override { return &map_; }
    std::array<Shown, kSlots> Show() const override;
    int Me() const override { return 0; }
    std::string Status() const override;
    bool Over() const override { return false; }

    const Players& Real() const { return players_; }

private:
    struct Guest {
        std::deque<Input> waiting;  // arrived, not used yet
        uint32_t newest = 0;        // number of the last one in `waiting`
        int idle = 0;               // ticks without any input
        uint32_t Used() const { return newest - static_cast<uint32_t>(waiting.size()); }
    };
    void OnEvent(const Net::HostEvent& event);
    void OnInputs(Guest& guest, const Inputs& inputs);
    void Tick(double now, Input input);

    Net::Host host_;
    std::string where_;  // our address, for whoever wants to type it
    Map map_;
    Players players_{};
    Players before_{};  // one tick ago, for drawing in between
    std::array<Guest, kSlots> guests_{};
    uint32_t tick_ = 0;
    double nextTick_ = -1;
    float part_ = 0;
};

}  // namespace Uprising
