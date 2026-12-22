#pragma once

#include "game.h"
#include "ui_state.h"

namespace blockfall {

void loadRenderer();
void drawFrame(const Game& game, const UiViewState& ui);
void unloadRenderer();

}  // namespace blockfall
