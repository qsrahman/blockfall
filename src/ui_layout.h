#pragma once

namespace blockfall {

// Virtual 960x720 UI bounds shared by drawing and click hit-testing.
struct UiRect {
    float x = 0.0f;
    float y = 0.0f;
    float width = 0.0f;
    float height = 0.0f;
};

inline constexpr UiRect kMenuMarathonBounds{210.0f, 176.0f, 540.0f, 96.0f};
inline constexpr UiRect kMenuSprintBounds{210.0f, 288.0f, 540.0f, 96.0f};

inline constexpr UiRect kPausePanelBounds{300.0f, 170.0f, 360.0f, 380.0f};
inline constexpr UiRect kPauseResumeBounds{340.0f, 266.0f, 280.0f, 44.0f};
inline constexpr UiRect kPauseRestartBounds{340.0f, 320.0f, 280.0f, 44.0f};
inline constexpr UiRect kPauseSoundBounds{340.0f, 374.0f, 280.0f, 44.0f};
inline constexpr UiRect kPauseMenuBounds{340.0f, 428.0f, 280.0f, 44.0f};
inline constexpr UiRect kPauseConfirmYesBounds{340.0f, 346.0f, 120.0f, 44.0f};
inline constexpr UiRect kPauseConfirmNoBounds{500.0f, 346.0f, 120.0f, 44.0f};

inline constexpr UiRect kResultPanelBounds{260.0f, 156.0f, 440.0f, 408.0f};
inline constexpr UiRect kResultRetryBounds{300.0f, 466.0f, 170.0f, 44.0f};
inline constexpr UiRect kResultMenuBounds{490.0f, 466.0f, 170.0f, 44.0f};

inline bool uiPointInRect(int x, int y, const UiRect& rect) {
    const float fx = static_cast<float>(x);
    const float fy = static_cast<float>(y);
    return fx >= rect.x && fx < rect.x + rect.width && fy >= rect.y &&
           fy < rect.y + rect.height;
}

// UI hit targets in virtual 960x720 coordinates.
bool uiMainMenuMarathonHit(int x, int y);
bool uiMainMenuSprintHit(int x, int y);
bool uiPauseItemHit(int index, int x, int y);      // 0-3
bool uiPauseConfirmHit(int index, int x, int y);   // 0=yes,1=no
bool uiResultItemHit(int index, int x, int y);     // 0=retry,1=main menu

}  // namespace blockfall
