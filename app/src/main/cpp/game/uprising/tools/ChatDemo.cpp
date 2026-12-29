// A chat for up to 4, to try the connection layer by hand.
//
//   ./build/uprising/chat_demo host 4000 [loss %] [lag ms]
//   ./build/uprising/chat_demo join 127.0.0.1:4000 [loss %] [lag ms]
//
// Type and press Enter. Press Ctrl+Z in a guest's terminal, wait 6 seconds, then type `fg`: it
// drops out and gets its place back. Ctrl+D leaves.

#include "net/Connection.hpp"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <poll.h>
#include <string>
#include <thread>
#include <unistd.h>

using namespace Net;

static double Now() {
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

// Collects typed lines without waiting for them. False once the input has ended.
static bool Typed(std::string& partial, std::vector<std::string>& lines) {
    pollfd p{STDIN_FILENO, POLLIN, 0};
    while (poll(&p, 1, 0) > 0) {
        char text[256];
        const ssize_t got = read(STDIN_FILENO, text, sizeof text);
        if (got <= 0) return false;
        for (ssize_t i = 0; i < got; i++) {
            if (text[i] != '\n') partial += text[i];
            else if (!partial.empty()) lines.push_back(partial.substr(0, 150)), partial.clear();
        }
    }
    return true;
}

static Message ToMessage(const std::string& s) { return {s.begin(), s.end()}; }
static void Print(const std::string& s) { std::puts(s.c_str()), std::fflush(stdout); }

int main(int argc, char** argv) {
    const std::string mode = argc > 2 ? argv[1] : "";
    const auto address = mode == "join" ? ParseAddress(argv[2]) : std::nullopt;
    const int port = mode == "host" ? std::atoi(argv[2]) : 0;
    if (!address && (port < 1 || port > 65535)) {
        std::puts("chat_demo host <port> [loss %] [lag ms]\nchat_demo join <ip:port> [loss %] [lag ms]");
        return 1;
    }
    BadNetwork::Settings bad;
    bad.loss = argc > 3 ? std::atof(argv[3]) / 100 : 0;
    bad.lag = argc > 4 ? std::atof(argv[4]) / 1000 : 0;
    bad.jitter = bad.lag / 4;

    Host host;
    Client client;
    host.Simulate(bad);
    client.Simulate(bad);
    if (address ? !client.Open(*address, Now()) : !host.Open(static_cast<uint16_t>(port)))
        return std::puts("Couldn't open the socket. Is the port taken?"), 1;
    Print(address ? "Connecting..." : "Waiting for players");

    std::string partial;
    double sendAt = 0;
    while (true) {
        const double now = Now();
        std::vector<std::string> lines;
        if (!Typed(partial, lines)) return 0;
        const bool send = now >= sendAt;
        if (send) sendAt = now + 1.0 / 20;

        if (address) {
            for (auto& e : client.Update(now)) {
                if (e.type == ClientEvent::Type::Connected) Print("You are player " + std::to_string(client.Slot()));
                if (e.type == ClientEvent::Type::Dropped) Print("Connection lost, trying to get back in...");
                if (e.type == ClientEvent::Type::Ended) return Print("The game is over"), 0;
                if (e.type == ClientEvent::Type::Message) Print({e.bytes.begin(), e.bytes.end()});
            }
            for (auto& line : lines)
                if (!client.SendMessage(ToMessage(line))) Print("(not connected, not sent)");
            if (send) client.SendPacket({}, now);
        } else {
            const auto everyone = [&](const std::string& s, int except) {
                Print(s);
                for (int slot = 1; slot < kMaxPlayers; slot++)
                    if (slot != except) host.SendMessage(slot, ToMessage(s));
            };
            for (auto& e : host.Update(now)) {
                const std::string who = "Player " + std::to_string(e.slot);
                if (e.type == HostEvent::Type::Joined) everyone(who + " joined", e.slot);
                if (e.type == HostEvent::Type::Rejoined) everyone(who + " is back", e.slot);
                if (e.type == HostEvent::Type::Dropped) everyone(who + " lost connection", e.slot);
                if (e.type == HostEvent::Type::Left) everyone(who + " left", e.slot);
                if (e.type == HostEvent::Type::Message)
                    everyone(who + ": " + std::string(e.bytes.begin(), e.bytes.end()), e.slot);
            }
            for (auto& line : lines) everyone("Host: " + line, 0);
            for (int slot = 1; send && slot < kMaxPlayers; slot++) host.SendPacket(slot, {}, now);
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
}
