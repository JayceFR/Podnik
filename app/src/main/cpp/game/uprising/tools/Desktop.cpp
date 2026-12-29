// The game in a window on your computer.
//
//   ./build/uprising/uprising                                      the menu, like on a phone
//   ./build/uprising/uprising host 4000
//   ./build/uprising/uprising join 127.0.0.1:4000 [loss %] [lag ms]
//
// WASD or the arrow keys to walk.

#include "game/ClientGame.hpp"
#include "game/HostGame.hpp"
#include "view/App.hpp"
#include "view/View.hpp"

#include <cstdio>
#include <cstdlib>
#include <memory>
#include <random>
#include <string>

using namespace Uprising;

// The graphics driver leaks a little on exit, which isn't ours to fix
extern "C" const char* __lsan_default_options() { return "detect_leaks=0"; }

int main(int argc, char** argv) {
    const std::string mode = argc > 2 ? argv[1] : "";
    const auto address = mode == "join" ? Net::ParseAddress(argv[2]) : std::nullopt;
    const int port = mode == "host" ? std::atoi(argv[2]) : 0;
    if (argc > 1 && !address && (port < 1 || port > 65535)) {
        std::puts("uprising\nuprising host <port> [loss %] [lag ms]\nuprising join <ip:port> [loss %] [lag ms]");
        return 1;
    }
    Net::BadNetwork::Settings bad;
    bad.loss = argc > 3 ? std::atof(argv[3]) / 100 : 0;
    bad.lag = argc > 4 ? std::atof(argv[4]) / 1000 : 0;
    bad.jitter = bad.lag / 4;

    SetTraceLogLevel(LOG_WARNING);
    SetConfigFlags(FLAG_VSYNC_HINT);
    InitWindow(800, 450, "Podnik: Uprising");
    SetTargetFPS(60);

    bool open = true;
    if (argc == 1) {
        Run(UPRISING_ASSETS);
    } else {
        std::unique_ptr<Game> game;
        if (address) {
            auto client = std::make_unique<ClientGame>();
            client->Simulate(bad);
            open = client->Open(*address, GetTime());
            game = std::move(client);
        } else {
            auto host = std::make_unique<HostGame>(std::random_device{}());
            host->Simulate(bad);
            open = host->Open(static_cast<uint16_t>(port));
            game = std::move(host);
        }
        if (open) {
            View view(UPRISING_ASSETS);
            Play(*game, view);
            if (game->Over()) std::puts("The game ended, is full, or can't be reached");
        } else {
            std::puts("Couldn't open the socket. Is the port taken?");
        }
    }
    CloseWindow();
    return open ? 0 : 1;
}
