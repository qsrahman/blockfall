#pragma once

#include "game.h"

namespace blockfall {

void loadRenderer();
void drawGame(const Game& game);
void unloadRenderer();

}  // namespace blockfall
