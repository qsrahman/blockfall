#pragma once

#include <raylib.h>

#include <cstddef>

#include "board.h"
#include "game_types.h"
#include "piece.h"
#include "ui_layout.h"
#include "ui_state.h"

namespace blockfall {
namespace ui {

using blockfall::kVirtualHeight;
using blockfall::kVirtualWidth;
inline constexpr int kCellSize = 28;

inline constexpr Color rgb(unsigned char r, unsigned char g, unsigned char b,
                           unsigned char a = 255) {
    return Color{r, g, b, a};
}

inline constexpr Color kBackground = rgb(11, 16, 32);
inline constexpr Color kPanel = rgb(21, 29, 49);
inline constexpr Color kPanelRaised = rgb(35, 47, 74);
inline constexpr Color kBorder = rgb(53, 69, 99);
inline constexpr Color kText = rgb(237, 243, 255);
inline constexpr Color kMutedText = rgb(154, 169, 197);
inline constexpr Color kAccent = rgb(88, 216, 232);
inline constexpr Color kAccentSoft = rgb(137, 230, 198);
inline constexpr Color kWarning = rgb(255, 202, 88);
inline constexpr Color kDanger = rgb(255, 101, 122);
inline constexpr Color kOverlay = rgb(9, 13, 26, 200);
inline constexpr Color kBoardBackground = rgb(14, 20, 37);
inline constexpr Color kPanelDivider = rgb(38, 51, 77);
inline constexpr Color kGridLine = rgb(29, 41, 63);

void loadUiFont();
void unloadUiFont();

Color colorForType(PieceType type);
Color colorForCell(Board::Cell cell);

void drawText(const char* text, int x, int y, int fontSize, Color color);
int measureTextWidth(const char* text, int fontSize);
int fitFontSize(const char* text, int preferredSize, int minSize, int maxWidth);
void drawTextFit(const char* text, int x, int y, int preferredSize, int minSize, int maxWidth,
                 Color color);
void drawTextCentered(const char* text, Rectangle bounds, int fontSize, Color color);
void drawTextCenteredFit(const char* text, Rectangle bounds, int preferredSize, int minSize,
                         Color color);
void drawTextRightFit(const char* text, int rightX, int y, int preferredSize, int minSize,
                      int maxWidth, Color color);

void formatTime(char* out, std::size_t size, double seconds);

void drawPanel(Rectangle bounds, Color fill = kPanel);
void drawPanelDivider(int x, int y, int width);

void drawButton(Rectangle rect, const char* label, bool selected, const UiViewState& ui,
                bool accent = false);
void drawCompactButton(Rectangle rect, const char* label, bool selected, const UiViewState& ui,
                       Color selectedBorder = kAccent);

void drawCell(int x, int y, Color fill, bool ghost = false);
void drawPiecePreview(PieceType type, int centerX, int centerY, int cellSize, Color color);

void drawMenuModeCard(Rectangle rect, const char* title, const char* description, PieceType icon,
                      bool selected, const UiViewState& ui, Color accentColor);
void drawMenuRecordCard(Rectangle rect, const char* label, const char* value, bool muted,
                        Color accentColor);

}  // namespace ui
}  // namespace blockfall
