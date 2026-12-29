#include "net/Finder.hpp"

#include "net/JoinPacket.hpp"

#include <algorithm>
#include <arpa/inet.h>
#include <cstring>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <random>

namespace Net {

constexpr double kRoundEvery = 1.5;  // seconds
constexpr double kForget = 5;
constexpr size_t kPerFrame = 32;     // not all at once, or the phone drops some

static bool IsPrivate(uint32_t ip) {
    return ip >> 24 == 10 || ip >> 20 == (172 << 4 | 1) || ip >> 16 == (192 << 8 | 168);
}

std::vector<uint32_t> LocalAddresses() {
    std::vector<uint32_t> wifi, other;
    ifaddrs* list = nullptr;
    if (getifaddrs(&list) != 0) return {};
    for (const ifaddrs* i = list; i; i = i->ifa_next) {
        if (!i->ifa_addr || i->ifa_addr->sa_family != AF_INET) continue;
        // Mobile data is a direct line to the provider, so it has no broadcast address
        if (!(i->ifa_flags & IFF_UP) || !(i->ifa_flags & IFF_BROADCAST) || (i->ifa_flags & IFF_LOOPBACK)) continue;
        if (std::strncmp(i->ifa_name, "docker", 6) == 0 || std::strncmp(i->ifa_name, "br-", 3) == 0) continue;
        sockaddr_in a{};
        std::memcpy(&a, i->ifa_addr, sizeof a);
        const uint32_t ip = ntohl(a.sin_addr.s_addr);
        if (IsPrivate(ip)) (i->ifa_name[0] == 'w' ? wifi : other).push_back(ip);
    }
    freeifaddrs(list);
    wifi.insert(wifi.end(), other.begin(), other.end());
    return wifi;
}

bool Finder::Open() {
    std::vector<uint32_t> ips;
    for (uint32_t own : LocalAddresses())
        for (uint32_t n = 1; n < 255; n++) ips.push_back((own & 0xFFFFFF00) | n);
    ips.push_back(0x7F000001);
    return Open(std::move(ips));
}

bool Finder::Open(std::vector<uint32_t> ips, uint16_t port) {
    ips_ = std::move(ips);
    port_ = port;
    salt_ = std::random_device{}();
    next_ = 0;
    roundAt_ = -1;
    games_.clear();
    return socket_.Open(0);
}

const std::vector<FoundGame>& Finder::Update(double now) {
    if (roundAt_ < 0 || (next_ >= ips_.size() && now >= roundAt_)) {
        next_ = 0;
        roundAt_ = now + kRoundEvery;
    }
    JoinPacket find;
    find.kind = JoinPacket::Find;
    find.salt = salt_;
    const auto bytes = Pack(find);
    for (size_t n = 0; n < kPerFrame && next_ < ips_.size(); n++)
        socket_.SendTo({ips_[next_++], port_}, bytes.data(), bytes.size());

    Address from;
    uint8_t buffer[kMaxPacket];
    while (auto size = socket_.ReceiveFrom(from, buffer, sizeof buffer)) {
        ByteReader reader(buffer, *size);
        JoinPacket in;
        if (!Unpack(reader, in) || in.kind != JoinPacket::Here || in.salt != salt_) continue;
        // One host can answer from two addresses, so go by its id
        auto it = std::find_if(games_.begin(), games_.end(), [&](const FoundGame& g) { return g.id == in.token; });
        if (it == games_.end()) {
            if (games_.size() >= 16) continue;
            games_.push_back({from, 0, in.token, now});
            it = games_.end() - 1;
        }
        it->players = in.slot;
        it->seen = now;
    }
    games_.erase(std::remove_if(games_.begin(), games_.end(), [&](const FoundGame& g) { return now - g.seen > kForget; }),
                 games_.end());
    return games_;
}

}  // namespace Net
