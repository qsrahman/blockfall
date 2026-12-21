#pragma once

#include <string>

#include "game.h"

namespace blockfall {

struct UiViewState {
    int mainMenuIndex = 0;      // 0=Marathon, 1=Sprint
    int pauseIndex = 0;         // 0=Resume,1=Restart,2=Sound,3=Main Menu
    bool pauseRestartConfirm = false;
    int pauseRestartConfirmIndex = 1;  // 0=Yes, 1=No
    int resultIndex = 0;        // 0=Retry, 1=Main Menu
    bool soundEnabled = true;
    int bestMarathonScore = 0;
    int bestSprintTimeMs = 0;
    bool hasBestSprintTime = false;
    bool newRecord = false;
    std::string statusLine;
    double statusSecondsLeft = 0.0;
    double levelUpSecondsLeft = 0.0;
    double flashSecondsLeft = 0.0;
    double flashAlpha = 0.0;

    // Pointer state in virtual 960x720 coordinates (for hover/pressed visuals).
    int pointerX = -1;
    int pointerY = -1;
    bool pointerDown = false;
};

void loadRenderer();
void drawFrame(const Game& game, const UiViewState& ui);
void unloadRenderer();

// UI hit targets in virtual 960x720 coordinates.
bool uiMainMenuMarathonHit(int x, int y);
bool uiMainMenuSprintHit(int x, int y);
bool uiPauseItemHit(int index, int x, int y);  // 0-3
bool uiPauseConfirmHit(int index, int x, int y);  // 0=yes,1=no
bool uiResultItemHit(int index, int x, int y);  // 0=retry,1=main menu

}  // namespace blockfall
