#include "ui_layout.h"

namespace blockfall {

bool uiMainMenuMarathonHit(int x, int y) { return uiPointInRect(x, y, kMenuMarathonBounds); }
bool uiMainMenuSprintHit(int x, int y) { return uiPointInRect(x, y, kMenuSprintBounds); }

bool uiPauseItemHit(int index, int x, int y) {
    switch (index) {
        case 0: return uiPointInRect(x, y, kPauseResumeBounds);
        case 1: return uiPointInRect(x, y, kPauseRestartBounds);
        case 2: return uiPointInRect(x, y, kPauseSoundBounds);
        case 3: return uiPointInRect(x, y, kPauseMusicBounds);
        case 4: return uiPointInRect(x, y, kPauseMenuBounds);
        default: return false;
    }
}

bool uiPauseConfirmHit(int index, int x, int y) {
    if (index == 0) return uiPointInRect(x, y, kPauseConfirmYesBounds);
    if (index == 1) return uiPointInRect(x, y, kPauseConfirmNoBounds);
    return false;
}

bool uiResultItemHit(int index, int x, int y) {
    if (index == 0) return uiPointInRect(x, y, kResultRetryBounds);
    if (index == 1) return uiPointInRect(x, y, kResultMenuBounds);
    return false;
}

}  // namespace blockfall
