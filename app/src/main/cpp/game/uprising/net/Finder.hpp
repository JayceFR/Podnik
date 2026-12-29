#pragma once
// Finds games on the same Wi-Fi, so nobody has to type an address.
//
// It asks every address on the network "are you hosting?". A broadcast would be one packet
// instead of 254, but some phones and routers drop broadcasts to save power.

#include "net/UdpSocket.hpp"

#include <vector>

namespace Net {

constexpr uint16_t kGamePort = 4000;

// Our own addresses on Wi-Fi or a cable, not on mobile data. Best one first.
std::vector<uint32_t> LocalAddresses();

struct FoundGame {
    Address where;
    int players = 0;
    uint32_t id = 0;
    double seen = 0;
};

class Finder {
public:
    bool Open();  // asks the whole network, and this device itself
    bool Open(std::vector<uint32_t> ips, uint16_t port = kGamePort);
    void Close() { socket_.Close(); }

    // Call every frame. The games that answered in the last few seconds.
    const std::vector<FoundGame>& Update(double now);

private:
    UdpSocket socket_;
    std::vector<uint32_t> ips_;
    uint16_t port_ = kGamePort;
    uint32_t salt_ = 0;
    size_t next_ = 0;
    double roundAt_ = -1;
    std::vector<FoundGame> games_;
};

}  // namespace Net
