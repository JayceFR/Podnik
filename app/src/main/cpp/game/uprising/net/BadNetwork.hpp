#pragma once
// Pretends to be a bad connection. Your laptop talking to itself is perfect, which hides every
// networking bug, so put packets through this first. Already done, not an exercise.

#include "net/UdpSocket.hpp"

#include <algorithm>
#include <random>
#include <vector>

namespace Net {

class BadNetwork {
public:
    struct Settings {
        double lag = 0;         // seconds added to every packet
        double jitter = 0;      // up to this much more, at random. Also reorders packets
        double loss = 0;        // 0..1
        double duplicates = 0;  // 0..1
    };

    explicit BadNetwork(Settings settings, uint32_t seed = 1) : settings_(settings), random_(seed) {}

    void Send(const Address& to, const uint8_t* data, size_t size, double now) {
        if (Chance(settings_.loss)) return;
        const int copies = Chance(settings_.duplicates) ? 2 : 1;
        for (int i = 0; i < copies; i++)
            waiting_.push_back({now + settings_.lag + settings_.jitter * Roll(), to, {data, data + size}});
    }

    // Call every frame: really sends whatever is due.
    void Update(UdpSocket& socket, double now) {
        std::stable_sort(waiting_.begin(), waiting_.end(),
                         [](const Waiting& a, const Waiting& b) { return a.due < b.due; });
        size_t sent = 0;
        while (sent < waiting_.size() && waiting_[sent].due <= now) {
            const Waiting& w = waiting_[sent++];
            socket.SendTo(w.to, w.bytes.data(), w.bytes.size());
        }
        waiting_.erase(waiting_.begin(), waiting_.begin() + static_cast<std::ptrdiff_t>(sent));
    }

private:
    struct Waiting {
        double due;
        Address to;
        std::vector<uint8_t> bytes;
    };

    double Roll() { return std::uniform_real_distribution<double>(0, 1)(random_); }
    bool Chance(double p) { return Roll() < p; }

    Settings settings_;
    std::mt19937 random_;
    std::vector<Waiting> waiting_;
};

}  // namespace Net
