#include "view/App.hpp"

#include "game/ClientGame.hpp"
#include "game/HostGame.hpp"
#include "net/Finder.hpp"
#include "view/TouchStick.hpp"
#include "view/View.hpp"

#include <algorithm>
#include <random>

namespace Uprising {

namespace {

const Color kNight = {15, 15, 25, 255};

void Centered(const char* text, int y, int size, Color color) {
    DrawText(text, (GetScreenWidth() - MeasureText(text, size)) / 2, y, size, color);
}

bool Button(Rectangle r, const char* text, Color color) {
    const bool over = CheckCollisionPointRec(GetMousePosition(), r);
    DrawRectangleRec(r, over ? ColorBrightness(color, 0.2f) : color);
    DrawRectangleLinesEx(r, 3, RAYWHITE);
    DrawText(text, static_cast<int>(r.x + (r.width - static_cast<float>(MeasureText(text, 24))) / 2),
             static_cast<int>(r.y + r.height / 2 - 12), 24, WHITE);
    return over && IsMouseButtonPressed(MOUSE_LEFT_BUTTON);
}

Input Keys() {
    const auto held = [](int a, int b) { return IsKeyDown(a) || IsKeyDown(b) ? 127 : 0; };
    return {static_cast<int8_t>(held(KEY_D, KEY_RIGHT) - held(KEY_A, KEY_LEFT)),
            static_cast<int8_t>(held(KEY_S, KEY_DOWN) - held(KEY_W, KEY_UP))};
}

// The game picked, or empty to go back
std::optional<Net::Address> ChooseGame() {
    Net::Finder finder;
    const bool open = finder.Open();
    while (!WindowShouldClose() && !IsKeyPressed(KEY_BACK)) {
        std::vector<Net::FoundGame> games;
        if (open) games = finder.Update(GetTime());

        std::optional<Net::Address> chosen;
        BeginDrawing();
        ClearBackground(kNight);
        Centered("JOIN A GAME", 40, 40, RAYWHITE);
        if (games.empty()) {
            Centered(open ? "Looking for games on this Wi-Fi..." : "Couldn't use the network", 190, 20, SKYBLUE);
            Centered("Everyone must be on the same Wi-Fi", 225, 16, GRAY);
        }
        for (size_t i = 0; i < std::min<size_t>(games.size(), 4); i++) {
            const std::string text = Net::ToString(games[i].where) + "    " + std::to_string(games[i].players) + "/" +
                                     std::to_string(kSlots);
            if (Button({150, 105 + 62 * static_cast<float>(i), 500, 52}, text.c_str(), {30, 100, 60, 255}))
                chosen = games[i].where;
        }
        const bool back = Button({300, 375, 200, 50}, "BACK", {70, 70, 90, 255});
        EndDrawing();
        if (chosen) return chosen;
        if (back) break;
    }
    return std::nullopt;
}

void ShowMessage(const char* text) {
    while (!WindowShouldClose()) {
        BeginDrawing();
        ClearBackground(kNight);
        Centered(text, 170, 24, RAYWHITE);
        const bool ok = Button({300, 260, 200, 60}, "OK", {70, 70, 90, 255});
        EndDrawing();
        if (ok || IsKeyPressed(KEY_BACK)) return;
    }
}

}  // namespace

void Play(Game& game, View& view) {
    TouchStick stick;
    while (!WindowShouldClose() && !game.Over()) {
        const Input keys = Keys(), touch = stick.Update();
        game.Update(GetTime(), keys.x || keys.y ? keys : touch);

        view.Render(game, GetTime());
        BeginDrawing();
        view.Present();
        DrawText(game.Status().c_str(), 14, 12, 20, RAYWHITE);
#if defined(__ANDROID__)
        stick.Draw();
#endif
        const bool leave = Button({742, 12, 46, 46}, "X", {140, 40, 50, 255});
        EndDrawing();
        if (leave || IsKeyPressed(KEY_BACK)) return;
    }
}

void Run(const std::string& assets) {
    View view(assets);
    while (!WindowShouldClose()) {
        BeginDrawing();
        ClearBackground(kNight);
        Centered("UPRISING", 60, 60, RAYWHITE);
        Centered("2-4 players on the same Wi-Fi", 130, 20, SKYBLUE);
        const bool host = Button({250, 190, 300, 80}, "HOST A GAME", {100, 30, 80, 255});
        const bool join = Button({250, 290, 300, 80}, "JOIN A GAME", {30, 100, 60, 255});
        EndDrawing();

        if (host) {
            HostGame game(std::random_device{}());
            if (game.Open(Net::kGamePort)) Play(game, view);
            else ShowMessage("Couldn't start: is another game open?");
        } else if (join) {
            const auto where = ChooseGame();
            if (!where) continue;
            ClientGame game;
            if (game.Open(*where, GetTime())) Play(game, view);
            if (game.Over()) ShowMessage("The game ended, is full, or can't be reached");
        }
    }
}

}  // namespace Uprising
