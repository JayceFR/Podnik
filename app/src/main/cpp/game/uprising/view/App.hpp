#pragma once
// The menus around the game. The same on a phone and on a computer.
// All need an open window of 800x450; on phones raylib stretches that to the screen.

#include <string>

namespace Uprising {

class Game;
class View;

// The whole thing: menu, hosting, finding games, playing. Returns when the app is closed.
void Run(const std::string& assets);

// Plays until the player leaves or the game ends.
void Play(Game& game, View& view);

}  // namespace Uprising
