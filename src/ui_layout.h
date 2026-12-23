#pragma once

#include <algorithm>

namespace blockfall {

inline constexpr int kVirtualWidth = 960;
inline constexpr int kVirtualHeight = 720;

// Letterboxed placement of the virtual surface inside a window.
struct Viewport {
    float scale = 1.0f;
    float offsetX = 0.0f;
    float offsetY = 0.0f;
    float width = 0.0f;
    float height = 0.0f;
};

inline Viewport computeViewport(int screenWidth, int screenHeight) {
    Viewport v;
    v.scale = std::min(static_cast<float>(screenWidth) / static_cast<float>(kVirtualWidth),
                       static_cast<float>(screenHeight) / static_cast<float>(kVirtualHeight));
    v.width = static_cast<float>(kVirtualWidth) * v.scale;
    v.height = static_cast<float>(kVirtualHeight) * v.scale;
    v.offsetX = (static_cast<float>(screenWidth) - v.width) * 0.5f;
    v.offsetY = (static_cast<float>(screenHeight) - v.height) * 0.5f;
    return v;
}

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
inline constexpr int kPauseItemCount = 5;  // Resume, Restart, Sound, Music, Main Menu
inline constexpr UiRect kPauseResumeBounds{340.0f, 266.0f, 280.0f, 40.0f};
inline constexpr UiRect kPauseRestartBounds{340.0f, 314.0f, 280.0f, 40.0f};
inline constexpr UiRect kPauseSoundBounds{340.0f, 362.0f, 280.0f, 40.0f};
inline constexpr UiRect kPauseMusicBounds{340.0f, 410.0f, 280.0f, 40.0f};
inline constexpr UiRect kPauseMenuBounds{340.0f, 458.0f, 280.0f, 40.0f};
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
bool uiPauseItemHit(int index, int x, int y);      // 0 to kPauseItemCount - 1
bool uiPauseConfirmHit(int index, int x, int y);   // 0=yes,1=no
bool uiResultItemHit(int index, int x, int y);     // 0=retry,1=main menu

}  // namespace blockfall
