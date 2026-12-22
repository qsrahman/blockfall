#include "renderer.h"

#include <raylib.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdio>

namespace blockfall {
namespace {

constexpr int kVirtualWidth = 960;
constexpr int kVirtualHeight = 720;

constexpr int kCellSize = 28;
constexpr int kBoardX = 340;
constexpr int kBoardY = 88;
constexpr int kVisibleRows = 20;
constexpr int kBoardWidthPx = kCellSize * Board::width();
constexpr int kBoardHeightPx = kCellSize * kVisibleRows;

constexpr Color rgb(unsigned char r, unsigned char g, unsigned char b, unsigned char a = 255) {
    return Color{r, g, b, a};
}

constexpr Color kBackground = rgb(11, 16, 32);
constexpr Color kPanel = rgb(21, 29, 49);
constexpr Color kPanelRaised = rgb(35, 47, 74);
constexpr Color kBorder = rgb(53, 69, 99);
constexpr Color kText = rgb(237, 243, 255);
constexpr Color kMutedText = rgb(154, 169, 197);
constexpr Color kAccent = rgb(88, 216, 232);
constexpr Color kAccentSoft = rgb(137, 230, 198);
constexpr Color kWarning = rgb(255, 202, 88);
constexpr Color kDanger = rgb(255, 101, 122);
constexpr Color kOverlay = rgb(9, 13, 26, 200);
constexpr Color kBoardBackground = rgb(14, 20, 37);
constexpr Color kPanelDivider = rgb(38, 51, 77);
constexpr Color kGridLine = rgb(29, 41, 63);

constexpr std::array<Color, 7> kPieceColors = {{
    rgb(66, 217, 232),   // I
    rgb(244, 211, 79),   // O
    rgb(181, 140, 255),  // T
    rgb(86, 139, 255),   // J
    rgb(255, 163, 77),   // L
    rgb(112, 214, 138),  // S
    rgb(255, 102, 119),  // Z
}};

struct ButtonRect {
    Rectangle rect;
};

constexpr Rectangle kHoldPanelRect{112, 112, 164, 124};
constexpr Rectangle kControlsPanelRect{112, 258, 164, 232};
constexpr Rectangle kNextPanelRect{684, 112, 164, 258};
constexpr Rectangle kStatsPanelRect{684, 390, 164, 236};
constexpr Rectangle kBoardFrameRect{332, 78, 296, 580};

constexpr Rectangle kMenuMarathonRect{210, 176, 540, 96};
constexpr Rectangle kMenuSprintRect{210, 288, 540, 96};

constexpr Rectangle kPausePanelRect{300, 170, 360, 380};
constexpr Rectangle kPauseResumeRect{340, 266, 280, 44};
constexpr Rectangle kPauseRestartRect{340, 320, 280, 44};
constexpr Rectangle kPauseSoundRect{340, 374, 280, 44};
constexpr Rectangle kPauseMenuRect{340, 428, 280, 44};
constexpr Rectangle kPauseConfirmYesRect{340, 346, 120, 44};
constexpr Rectangle kPauseConfirmNoRect{500, 346, 120, 44};

constexpr Rectangle kResultPanelRect{260, 156, 440, 408};
constexpr Rectangle kResultRetryRect{300, 466, 170, 44};
constexpr Rectangle kResultMenuRect{490, 466, 170, 44};

Font gFont{};
bool gFontLoaded = false;
RenderTexture2D gVirtualTarget{};

Color colorForType(PieceType type) {
    return kPieceColors[static_cast<std::size_t>(type)];
}

Color colorForCell(Board::Cell cell) {
    return kPieceColors[static_cast<std::size_t>(cell - 1)];
}

void drawText(const char* text, int x, int y, int fontSize, Color color) {
    if (gFontLoaded) {
        DrawTextEx(gFont, text, {static_cast<float>(x), static_cast<float>(y)},
                   static_cast<float>(fontSize), 1.0f, color);
    } else {
        DrawText(text, x, y, fontSize, color);
    }
}

int measureTextWidth(const char* text, int fontSize) {
    if (gFontLoaded) {
        return static_cast<int>(MeasureTextEx(gFont, text, static_cast<float>(fontSize), 1.0f).x);
    }
    return MeasureText(text, fontSize);
}

int fitFontSize(const char* text, int preferredSize, int minSize, int maxWidth) {
    int size = preferredSize;
    while (size > minSize && measureTextWidth(text, size) > maxWidth) {
        --size;
    }
    return size;
}

void drawTextFit(const char* text, int x, int y, int preferredSize, int minSize, int maxWidth,
                 Color color) {
    const int fontSize = fitFontSize(text, preferredSize, minSize, maxWidth);
    drawText(text, x, y, fontSize, color);
}

void drawTextCentered(const char* text, Rectangle bounds, int fontSize, Color color) {
    const int width = measureTextWidth(text, fontSize);
    const int x = static_cast<int>(bounds.x + (bounds.width - static_cast<float>(width)) / 2.0f);
    const int y = static_cast<int>(bounds.y + (bounds.height - static_cast<float>(fontSize)) / 2.0f);
    drawText(text, x, y, fontSize, color);
}

void drawTextCenteredFit(const char* text, Rectangle bounds, int preferredSize, int minSize,
                         Color color) {
    const int fontSize = fitFontSize(text, preferredSize, minSize,
                                     static_cast<int>(bounds.width) - 8);
    drawTextCentered(text, bounds, fontSize, color);
}

void drawTextRightFit(const char* text, int rightX, int y, int preferredSize, int minSize,
                      int maxWidth, Color color) {
    const int fontSize = fitFontSize(text, preferredSize, minSize, maxWidth);
    drawText(text, rightX - measureTextWidth(text, fontSize), y, fontSize, color);
}

Color mixColor(Color a, Color b, float t) {
    auto mixChannel = [t](unsigned char x, unsigned char y) {
        const float value = static_cast<float>(x) +
                            (static_cast<float>(y) - static_cast<float>(x)) * t;
        return static_cast<unsigned char>(std::clamp(static_cast<int>(value), 0, 255));
    };
    return Color{mixChannel(a.r, b.r), mixChannel(a.g, b.g), mixChannel(a.b, b.b),
                 mixChannel(a.a, b.a)};
}

void drawPanel(Rectangle bounds, Color fill = kPanel) {
    DrawRectangleRec(bounds, fill);
    DrawRectangleLinesEx(bounds, 2, kBorder);
}

void drawPanelDivider(int x, int y, int width) {
    DrawRectangle(x, y, width, 1, kPanelDivider);
}

bool pointInRect(int x, int y, Rectangle rect) {
    return x >= static_cast<int>(rect.x) && x < static_cast<int>(rect.x + rect.width) &&
           y >= static_cast<int>(rect.y) && y < static_cast<int>(rect.y + rect.height);
}

struct ButtonVisualState {
    bool hovered = false;
    bool pressed = false;
};

ButtonVisualState buttonVisual(Rectangle rect, const UiViewState& ui) {
    const bool hovered = pointInRect(ui.pointerX, ui.pointerY, rect);
    return ButtonVisualState{hovered, hovered && ui.pointerDown};
}

void drawButton(Rectangle rect, const char* label, bool selected, const UiViewState& ui,
                bool accent = false) {
    const ButtonVisualState visual = buttonVisual(rect, ui);
    Color fill = kPanel;
    if (selected || visual.hovered) fill = kPanelRaised;
    if (visual.pressed) fill = rgb(48, 63, 96);
    const Color border = selected ? (accent ? kAccentSoft : kAccent)
                                  : (visual.hovered ? kMutedText : kBorder);
    DrawRectangleRec(rect, fill);
    DrawRectangleLinesEx(rect, (selected || visual.pressed) ? 3.0f : 2.0f, border);
    if (selected) {
        drawTextCentered(">", Rectangle{rect.x + 4, rect.y, 22, rect.height}, 16, kAccent);
    }
    const int textX = static_cast<int>(rect.x) + 34;
    const int maxWidth = static_cast<int>(rect.width) - 48;
    const int fontSize = fitFontSize(label, 16, 11, maxWidth);
    const int textY = static_cast<int>(rect.y + (rect.height - static_cast<float>(fontSize)) / 2.0f);
    drawText(label, textX, textY, fontSize, kText);
}

void drawCompactButton(Rectangle rect, const char* label, bool selected, const UiViewState& ui,
                       Color selectedBorder = kAccent) {
    const ButtonVisualState visual = buttonVisual(rect, ui);
    Color fill = kPanel;
    if (selected || visual.hovered) fill = kPanelRaised;
    if (visual.pressed) fill = rgb(48, 63, 96);
    const Color border = selected ? selectedBorder : (visual.hovered ? kMutedText : kBorder);
    DrawRectangleRec(rect, fill);
    DrawRectangleLinesEx(rect, (selected || visual.pressed) ? 3.0f : 2.0f, border);
    // Reserve marker space even when unselected so the label never shifts on selection.
    constexpr int kMarkerGutter = 22;
    if (selected) {
        drawTextCentered(">", Rectangle{rect.x + 4, rect.y, 18, rect.height}, 14, kAccent);
    }
    const Rectangle labelBounds{rect.x + kMarkerGutter, rect.y,
                                rect.width - kMarkerGutter - 4, rect.height};
    const int fontSize = fitFontSize(label, 15, 11, static_cast<int>(labelBounds.width) - 4);
    drawTextCentered(label, labelBounds, fontSize, kText);
}

void drawCell(int x, int y, Color fill, bool ghost = false) {
    if (ghost) {
        const Rectangle rect{static_cast<float>(x + 2), static_cast<float>(y + 2),
                             static_cast<float>(kCellSize - 4), static_cast<float>(kCellSize - 4)};
        DrawRectangleRec(rect, Fade(fill, 0.16f));
        DrawRectangleLinesEx(rect, 2.0f, Fade(fill, 0.62f));
        return;
    }

    // Pixel Gem: upper-left light facet, bright corner wedge, dark lower-right facet.
    const int inner = kCellSize - 2;
    const float left = static_cast<float>(x + 1);
    const float top = static_cast<float>(y + 1);
    const float right = left + static_cast<float>(inner);
    const float bottom = top + static_cast<float>(inner);
    const float corner = static_cast<float>(inner) * 0.62f;
    const float shade = static_cast<float>(inner) * 0.55f;

    DrawRectangle(x + 1, y + 1, inner, inner, fill);
    DrawTriangle({left, top}, {right, top}, {left, bottom},
                 mixColor(fill, WHITE, 0.20f));
    DrawTriangle({left, top}, {left + corner, top}, {left, top + corner},
                 mixColor(fill, WHITE, 0.48f));
    DrawTriangle({right, bottom}, {right - shade, bottom}, {right, bottom - shade},
                 mixColor(fill, BLACK, 0.36f));
    DrawLineEx({left, bottom}, {right, top}, 1.0f, mixColor(fill, BLACK, 0.22f));
    DrawRectangleLinesEx(Rectangle{left, top, static_cast<float>(inner),
                                   static_cast<float>(inner)},
                         1.0f, mixColor(fill, BLACK, 0.50f));
}

void drawPreviewCell(int x, int y, int size, Color fill) {
    const float left = static_cast<float>(x);
    const float top = static_cast<float>(y);
    const float right = left + static_cast<float>(size);
    const float bottom = top + static_cast<float>(size);
    const float corner = static_cast<float>(size) * 0.62f;
    const float shade = static_cast<float>(size) * 0.55f;

    DrawRectangle(x, y, size, size, fill);
    DrawTriangle({left, top}, {right, top}, {left, bottom},
                 mixColor(fill, WHITE, 0.20f));
    DrawTriangle({left, top}, {left + corner, top}, {left, top + corner},
                 mixColor(fill, WHITE, 0.48f));
    DrawTriangle({right, bottom}, {right - shade, bottom}, {right, bottom - shade},
                 mixColor(fill, BLACK, 0.36f));
    if (size >= 14) {
        DrawLineEx({left, bottom}, {right, top}, 1.0f, mixColor(fill, BLACK, 0.22f));
    }
    DrawRectangleLinesEx(
        Rectangle{left, top, static_cast<float>(size), static_cast<float>(size)},
        1.0f, mixColor(fill, BLACK, 0.50f));
}

void drawPiecePreview(PieceType type, int centerX, int centerY, int cellSize, Color color) {
    const PieceCells offsets = localCells(type, Rotation::Spawn);
    int minX = offsets[0].x;
    int maxX = offsets[0].x;
    int minY = offsets[0].y;
    int maxY = offsets[0].y;
    for (const Position& offset : offsets) {
        minX = std::min(minX, offset.x);
        maxX = std::max(maxX, offset.x);
        minY = std::min(minY, offset.y);
        maxY = std::max(maxY, offset.y);
    }
    const int originX = centerX - ((maxX - minX + 1) * cellSize) / 2;
    const int originY = centerY - ((maxY - minY + 1) * cellSize) / 2;
    for (const Position& offset : offsets) {
        const int x = originX + (offset.x - minX) * cellSize;
        const int y = originY + (offset.y - minY) * cellSize;
        drawPreviewCell(x + 1, y + 1, cellSize - 2, color);
    }
}

void drawBoardPiece(const Piece& piece, Color color, bool ghost = false) {
    const PieceCells cells = boardCells(piece);
    for (const Position& cell : cells) {
        if (cell.y < kHiddenRows) {
            continue;
        }
        const int screenX = kBoardX + cell.x * kCellSize;
        const int screenY = kBoardY + (cell.y - kHiddenRows) * kCellSize;
        drawCell(screenX, screenY, color, ghost);
    }
}

const char* modeName(GameMode mode) {
    return mode == GameMode::Marathon ? "MARATHON" : "SPRINT 40";
}

void formatTime(char* out, std::size_t size, double seconds) {
    const int totalCentiseconds = static_cast<int>(seconds * 100.0);
    const int minutes = totalCentiseconds / 6000;
    const int secs = (totalCentiseconds / 100) % 60;
    const int centis = totalCentiseconds % 100;
    std::snprintf(out, size, "%02d:%02d.%02d", minutes, secs, centis);
}

void drawBoardFrame() {
    DrawRectangleRec(kBoardFrameRect, rgb(18, 25, 44));
    DrawRectangleLinesEx(kBoardFrameRect, 2.0f, kBorder);

    const Rectangle cellsRect{static_cast<float>(kBoardX), static_cast<float>(kBoardY),
                              static_cast<float>(kBoardWidthPx),
                              static_cast<float>(kBoardHeightPx)};
    DrawRectangleRec(cellsRect, kBoardBackground);
    DrawRectangleLinesEx(cellsRect, 2.0f, rgb(45, 61, 92));

    for (int y = 0; y < kVisibleRows; ++y) {
        for (int x = 0; x < Board::width(); ++x) {
            const int px = kBoardX + x * kCellSize;
            const int py = kBoardY + y * kCellSize;
            DrawRectangleLines(px, py, kCellSize, kCellSize, kGridLine);
        }
    }

    // Small corner brackets on the outer frame.
    constexpr int kCornerLen = 16;
    constexpr int kCornerThick = 3;
    const int left = static_cast<int>(kBoardFrameRect.x);
    const int top = static_cast<int>(kBoardFrameRect.y);
    const int right = static_cast<int>(kBoardFrameRect.x + kBoardFrameRect.width) - kCornerThick;
    const int bottom = static_cast<int>(kBoardFrameRect.y + kBoardFrameRect.height) - kCornerThick;
    DrawRectangle(left, top, kCornerLen, kCornerThick, kAccent);
    DrawRectangle(left, top, kCornerThick, kCornerLen, kAccent);
    DrawRectangle(right + kCornerThick - kCornerLen, top, kCornerLen, kCornerThick, kAccent);
    DrawRectangle(right, top, kCornerThick, kCornerLen, kAccent);
    DrawRectangle(left, bottom, kCornerLen, kCornerThick, kAccent);
    DrawRectangle(left, bottom + kCornerThick - kCornerLen, kCornerThick, kCornerLen, kAccent);
    DrawRectangle(right + kCornerThick - kCornerLen, bottom, kCornerLen, kCornerThick, kAccent);
    DrawRectangle(right, bottom + kCornerThick - kCornerLen, kCornerThick, kCornerLen, kAccent);
}

void drawLockedAndActive(const Game& game) {
    for (int boardY = kHiddenRows; boardY < Board::height(); ++boardY) {
        const int screenY = kBoardY + (boardY - kHiddenRows) * kCellSize;
        for (int x = 0; x < Board::width(); ++x) {
            const Board::Cell cell = game.board().at(x, boardY);
            if (cell != Board::kEmpty) {
                drawCell(kBoardX + x * kCellSize, screenY, colorForCell(cell));
            }
        }
    }

    const Piece& active = game.activePiece();
    drawBoardPiece(game.ghostPiece(), colorForType(active.type), true);
    drawBoardPiece(active, colorForType(active.type), false);
}
void drawGameplayHud(const Game& game, const UiViewState& ui) {
    constexpr int kPanelInner = 132;

    // Header: title on the left, mode badge aligned with the right panels.
    drawTextFit("BLOCKFALL", 40, 30, 18, 12, 240, kText);
    const Rectangle modeBadge{684, 24, 164, 30};
    DrawRectangleRec(modeBadge, kPanel);
    DrawRectangleLinesEx(modeBadge, 1.0f, kBorder);
    drawTextCenteredFit(modeName(game.mode()), modeBadge, 11, 8, kAccent);

    // Hold panel.
    drawPanel(kHoldPanelRect);
    drawTextFit("HOLD", 128, 126, 12, 8, kPanelInner, kMutedText);
    drawPanelDivider(128, 148, kPanelInner);
    const auto held = game.heldPiece();
    if (!held) {
        drawTextCenteredFit("EMPTY", Rectangle{112, 158, 164, 54}, 10, 8, kMutedText);
    } else {
        const Color heldColor =
            game.holdAvailable() ? colorForType(*held) : Fade(colorForType(*held), 0.35f);
        drawPiecePreview(*held, 194, 190, 20, heldColor);
    }
    if (!game.holdAvailable()) {
        drawTextCenteredFit("USED", Rectangle{112, 212, 164, 16}, 8, 6, kDanger);
    }

    // Controls panel: two aligned columns (action / keys).
    drawPanel(kControlsPanelRect);
    drawTextFit("CONTROLS", 128, 272, 12, 8, kPanelInner, kMutedText);
    drawPanelDivider(128, 294, kPanelInner);
    struct ControlHint {
        const char* label;
        const char* keys;
    };
    constexpr ControlHint kHints[] = {
        {"MOVE", "A/D"},      {"ROTATE", "Z/X"}, {"SOFT DROP", "S"},
        {"HARD DROP", "SPC"}, {"HOLD", "C"},     {"PAUSE", "P/ESC"},
    };
    int hintY = 308;
    for (const ControlHint& hint : kHints) {
        drawTextFit(hint.label, 128, hintY, 9, 6, 72, kMutedText);
        drawTextRightFit(hint.keys, 260, hintY, 9, 6, 56, kAccent);
        hintY += 26;
    }

    // Next queue panel.
    drawPanel(kNextPanelRect);
    drawTextFit("NEXT", 700, 126, 12, 8, kPanelInner, kMutedText);
    drawPanelDivider(700, 148, kPanelInner);
    const auto preview = game.queue().preview();
    for (std::size_t i = 0; i < preview.size(); ++i) {
        const int cellSize = (i == 0) ? 17 : 15;
        const int centerY = 176 + static_cast<int>(i) * 42;
        drawPiecePreview(preview[i], 766, centerY, cellSize, colorForType(preview[i]));
        if (i + 1 < preview.size()) {
            DrawRectangle(712, centerY + 20, 108, 1, kPanelDivider);
        }
    }

    // Statistics panel.
    drawPanel(kStatsPanelRect);
    const GameStats& stats = game.stats();
    char line[64] = {};
    auto drawStatLabel = [](const char* label, int y) {
        drawTextFit(label, 700, y, 9, 7, kPanelInner, kMutedText);
    };
    if (game.mode() == GameMode::Sprint) {
        char timeBuf[32] = {};
        formatTime(timeBuf, sizeof(timeBuf), game.elapsedSeconds());
        drawStatLabel("TIME", 404);
        drawTextFit(timeBuf, 700, 420, 16, 8, kPanelInner, kText);
        drawPanelDivider(700, 450, kPanelInner);

        drawStatLabel("LINES", 460);
        std::snprintf(line, sizeof(line), "%d / %d", game.displayLines(), kSprintLineGoal);
        drawTextFit(line, 700, 476, 12, 8, kPanelInner, kText);
        const float progress = static_cast<float>(game.displayLines()) /
                               static_cast<float>(kSprintLineGoal);
        DrawRectangle(700, 498, kPanelInner, 8, rgb(40, 53, 82));
        DrawRectangle(700, 498, static_cast<int>(kPanelInner * progress), 8, kAccentSoft);
        DrawRectangleLines(700, 498, kPanelInner, 8, kBorder);

        drawStatLabel("SCORE", 516);
        std::snprintf(line, sizeof(line), "%d", stats.score);
        drawTextFit(line, 700, 530, 10, 7, kPanelInner, kText);

        drawStatLabel("BEST", 552);
        if (ui.hasBestSprintTime) {
            formatTime(timeBuf, sizeof(timeBuf),
                       static_cast<double>(ui.bestSprintTimeMs) / 1000.0);
            drawTextFit(timeBuf, 700, 566, 10, 7, kPanelInner, kMutedText);
        } else {
            drawTextFit("--:--.--", 700, 566, 10, 7, kPanelInner, kMutedText);
        }
        if (stats.combo > 0) {
            std::snprintf(line, sizeof(line), "COMBO x%d", stats.combo);
            drawTextFit(line, 700, 592, 8, 6, kPanelInner, kAccentSoft);
        }
    } else {
        drawStatLabel("SCORE", 404);
        std::snprintf(line, sizeof(line), "%d", stats.score);
        drawTextFit(line, 700, 420, 18, 8, kPanelInner, kText);
        drawPanelDivider(700, 452, kPanelInner);

        drawStatLabel("LEVEL", 462);
        std::snprintf(line, sizeof(line), "%d", stats.level);
        drawTextFit(line, 700, 476, 12, 8, kPanelInner, kText);

        drawStatLabel("LINES", 500);
        std::snprintf(line, sizeof(line), "%d", stats.lines);
        drawTextFit(line, 700, 514, 12, 8, kPanelInner, kText);

        drawStatLabel("BEST", 540);
        std::snprintf(line, sizeof(line), "%d", ui.bestMarathonScore);
        drawTextFit(line, 700, 554, 10, 7, kPanelInner, kMutedText);
        if (stats.combo > 0) {
            std::snprintf(line, sizeof(line), "COMBO x%d", stats.combo);
            drawTextFit(line, 700, 584, 8, 6, kPanelInner, kAccentSoft);
        }
    }

    // Footer hints.
    const char* hint = "P / ESC  PAUSE";
    if (game.state() == GameState::Paused) {
        hint = "P / ESC  RESUME";
    } else if (game.state() == GameState::GameOver || game.state() == GameState::Completed) {
        hint = "ENTER SELECT   ESC MENU";
    }
    drawTextFit(hint, 40, 676, 11, 8, 480, kMutedText);
    char soundHint[32] = {};
    std::snprintf(soundHint, sizeof(soundHint), "M  SOUND: %s", ui.soundEnabled ? "ON" : "OFF");
    drawTextRightFit(soundHint, 920, 676, 11, 8, 240,
                     ui.soundEnabled ? kAccentSoft : kDanger);

    if (ui.levelUpSecondsLeft > 0.0) {
        constexpr int kPopupFont = 20;
        const int textWidth = measureTextWidth("LEVEL UP", kPopupFont);
        const int boxWidth = textWidth + 56;
        const int boxHeight = 56;
        const int x = kBoardX + (kBoardWidthPx - boxWidth) / 2;
        const int y = kBoardY + (kBoardHeightPx - boxHeight) / 2;
        DrawRectangle(x, y, boxWidth, boxHeight, Fade(kBackground, 0.9f));
        DrawRectangleLinesEx(
            Rectangle{static_cast<float>(x), static_cast<float>(y), static_cast<float>(boxWidth),
                      static_cast<float>(boxHeight)},
            2.0f, kWarning);
        drawTextCentered("LEVEL UP", Rectangle{static_cast<float>(x), static_cast<float>(y),
                                               static_cast<float>(boxWidth),
                                               static_cast<float>(boxHeight)},
                         kPopupFont, kWarning);
    }

    if (ui.statusSecondsLeft > 0.0 && !ui.statusLine.empty()) {
        const int maxTextWidth = 360;
        const int fontSize = fitFontSize(ui.statusLine.c_str(), 14, 8, maxTextWidth);
        const int width = measureTextWidth(ui.statusLine.c_str(), fontSize);
        const int boxWidth = width + 28;
        const int boxHeight = fontSize + 18;
        const int x = kBoardX + (kBoardWidthPx - boxWidth) / 2;
        const int y = kBoardY + 12;
        DrawRectangle(x, y, boxWidth, boxHeight, Fade(rgb(10, 16, 30), 0.85f));
        DrawRectangleLinesEx(
            Rectangle{static_cast<float>(x), static_cast<float>(y), static_cast<float>(boxWidth),
                      static_cast<float>(boxHeight)},
            1.0f, Fade(kAccentSoft, 0.75f));
        drawText(ui.statusLine.c_str(), x + 14, y + 9, fontSize, kAccentSoft);
    }
    if (ui.flashSecondsLeft > 0.0 && ui.flashAlpha > 0.0) {
        DrawRectangle(kBoardX, kBoardY, kBoardWidthPx, kBoardHeightPx,
                      Fade(RAYWHITE, static_cast<float>(ui.flashAlpha)));
    }
}

void drawMenuModeCard(Rectangle rect, const char* title, const char* description, PieceType icon,
                      bool selected, const UiViewState& ui, Color accentColor) {
    const ButtonVisualState visual = buttonVisual(rect, ui);
    Color fill = kPanel;
    if (selected || visual.hovered) fill = kPanelRaised;
    if (visual.pressed) fill = rgb(48, 63, 96);
    const Color border = selected ? accentColor : (visual.hovered ? kMutedText : kBorder);
    DrawRectangleRec(rect, fill);
    DrawRectangleLinesEx(rect, (selected || visual.pressed) ? 3.0f : 2.0f, border);

    if (selected) {
        DrawRectangle(static_cast<int>(rect.x), static_cast<int>(rect.y), 6,
                      static_cast<int>(rect.height), accentColor);
        drawTextCentered(">", Rectangle{rect.x + 12, rect.y + 18, 20, 28}, 20, accentColor);
    }

    const int textX = static_cast<int>(rect.x) + 42;
    const int maxWidth = static_cast<int>(rect.width) - 140;
    drawTextFit(title, textX, static_cast<int>(rect.y) + 20, 20, 12, maxWidth,
                selected ? kText : kMutedText);
    drawTextFit(description, textX, static_cast<int>(rect.y) + 56, 11, 8, maxWidth, kMutedText);

    const Color iconColor = selected || visual.hovered
                                ? colorForType(icon)
                                : Fade(colorForType(icon), 0.35f);
    drawPiecePreview(icon, static_cast<int>(rect.x + rect.width) - 58,
                     static_cast<int>(rect.y + rect.height / 2), 12, iconColor);
}

void drawMenuRecordCard(Rectangle rect, const char* label, const char* value, bool muted,
                        Color accentColor) {
    drawPanel(rect);
    DrawRectangle(static_cast<int>(rect.x), static_cast<int>(rect.y), static_cast<int>(rect.width),
                  3, Fade(accentColor, 0.8f));
    drawTextFit(label, static_cast<int>(rect.x) + 18, static_cast<int>(rect.y) + 20, 9, 6,
                static_cast<int>(rect.width) - 36, kMutedText);
    drawTextFit(value, static_cast<int>(rect.x) + 18, static_cast<int>(rect.y) + 52, 20, 10,
                static_cast<int>(rect.width) - 36, muted ? kMutedText : kText);
}

void drawMainMenu(const Game& /*game*/, const UiViewState& ui) {
    // Subtle decorative backdrop accents.
    DrawRectangle(0, 0, kVirtualWidth, 6, rgb(21, 29, 49));
    DrawRectangle(0, kVirtualHeight - 6, kVirtualWidth, 6, rgb(21, 29, 49));

    // Title block with shadow + accent rule.
    const int titleSize = 42;
    const int titleWidth = measureTextWidth("BLOCKFALL", titleSize);
    const int titleX = (kVirtualWidth - titleWidth) / 2;
    drawText("BLOCKFALL", titleX + 3, 49, titleSize, rgb(35, 47, 74));
    drawText("BLOCKFALL", titleX, 46, titleSize, kText);
    drawTextCentered("RETRO BLOCK PUZZLE", Rectangle{0, 116, kVirtualWidth, 22}, 10,
                     kMutedText);
    DrawRectangle(kVirtualWidth / 2 - 70, 148, 140, 3, kAccent);

    // Mode cards.
    drawMenuModeCard(kMenuMarathonRect, "MARATHON",
                     "Endless play. Chase your high score.", PieceType::T,
                     ui.mainMenuIndex == 0, ui, kAccent);
    drawMenuModeCard(kMenuSprintRect, "SPRINT",
                     "Clear 40 lines as fast as possible.", PieceType::I,
                     ui.mainMenuIndex == 1, ui, kAccentSoft);

    // Record cards.
    char marathonBuf[64] = {};
    std::snprintf(marathonBuf, sizeof(marathonBuf), "%09d", ui.bestMarathonScore);
    drawMenuRecordCard(Rectangle{228, 418, 244, 86}, "MARATHON BEST", marathonBuf, false,
                       kAccent);

    char sprintBuf[32] = {};
    if (ui.hasBestSprintTime) {
        formatTime(sprintBuf, sizeof(sprintBuf),
                   static_cast<double>(ui.bestSprintTimeMs) / 1000.0);
    } else {
        std::snprintf(sprintBuf, sizeof(sprintBuf), "--:--.--");
    }
    drawMenuRecordCard(Rectangle{488, 418, 244, 86}, "SPRINT BEST", sprintBuf,
                       !ui.hasBestSprintTime, kAccentSoft);

    // Footer hints.
    drawPanelDivider(300, 548, 360);
    drawTextCentered("UP / DOWN  SELECT     ENTER  START",
                     Rectangle{0, 562, kVirtualWidth, 24}, 10, kText);
    char sound[64] = {};
    std::snprintf(sound, sizeof(sound), "M  SOUND: %s", ui.soundEnabled ? "ON" : "OFF");
    drawTextCentered(sound, Rectangle{0, 594, kVirtualWidth, 24}, 10,
                     ui.soundEnabled ? kAccentSoft : kDanger);
    drawTextCentered("ESC / Q  QUIT", Rectangle{0, 626, kVirtualWidth, 24}, 9, kMutedText);
}

void drawPauseOverlay(const UiViewState& ui) {
    DrawRectangle(0, 0, kVirtualWidth, kVirtualHeight, kOverlay);
    drawPanel(kPausePanelRect, rgb(24, 33, 56, 250));
    DrawRectangle(static_cast<int>(kPausePanelRect.x), static_cast<int>(kPausePanelRect.y),
                  static_cast<int>(kPausePanelRect.width), 4, kAccent);
    drawTextCentered("PAUSED", Rectangle{kPausePanelRect.x, kPausePanelRect.y + 20,
                                          kPausePanelRect.width, 34},
                     22, kAccent);
    drawPanelDivider(static_cast<int>(kPausePanelRect.x) + 30,
                     static_cast<int>(kPausePanelRect.y) + 68,
                     static_cast<int>(kPausePanelRect.width) - 60);

    if (!ui.pauseRestartConfirm) {
        drawButton(kPauseResumeRect, "RESUME", ui.pauseIndex == 0, ui);
        drawButton(kPauseRestartRect, "RESTART", ui.pauseIndex == 1, ui);
        char soundLabel[32] = {};
        std::snprintf(soundLabel, sizeof(soundLabel), "SOUND: %s", ui.soundEnabled ? "ON" : "OFF");
        drawButton(kPauseSoundRect, soundLabel, ui.pauseIndex == 2, ui);
        drawButton(kPauseMenuRect, "MAIN MENU", ui.pauseIndex == 3, ui);
        drawTextCenteredFit("UP/DOWN SELECT   ENTER ACTIVATE   ESC RESUME",
                            Rectangle{kPausePanelRect.x, 502, kPausePanelRect.width, 20}, 9, 7,
                            kMutedText);
    } else {
        drawTextCenteredFit("RESTART RUN?",
                            Rectangle{kPausePanelRect.x, kPausePanelRect.y + 92,
                                      kPausePanelRect.width, 30},
                            16, 11, kText);
        drawTextCenteredFit("Current run will be lost.",
                            Rectangle{kPausePanelRect.x, kPausePanelRect.y + 130,
                                      kPausePanelRect.width, 20},
                            9, 7, kMutedText);
        drawCompactButton(kPauseConfirmYesRect, "YES", ui.pauseRestartConfirmIndex == 0, ui, kDanger);
        drawCompactButton(kPauseConfirmNoRect, "NO", ui.pauseRestartConfirmIndex == 1, ui, kAccent);
        drawTextCenteredFit("LEFT/RIGHT SELECT   ENTER CONFIRM   ESC CANCEL",
                            Rectangle{kPausePanelRect.x, 502, kPausePanelRect.width, 20}, 9, 7,
                            kMutedText);
    }
}

void drawResultOverlay(const Game& game, const UiViewState& ui) {
    DrawRectangle(0, 0, kVirtualWidth, kVirtualHeight, kOverlay);
    drawPanel(kResultPanelRect, rgb(24, 33, 56, 250));

    const bool sprint = game.mode() == GameMode::Sprint;
    const bool success = game.state() == GameState::Completed;
    const char* title = success ? "SPRINT COMPLETE" : "GAME OVER";
    const Color titleColor = success ? kAccentSoft : kDanger;
    DrawRectangle(static_cast<int>(kResultPanelRect.x), static_cast<int>(kResultPanelRect.y),
                  static_cast<int>(kResultPanelRect.width), 4, titleColor);
    drawTextCenteredFit(title,
                        Rectangle{kResultPanelRect.x, kResultPanelRect.y + 24,
                                  kResultPanelRect.width, 34},
                        20, 11, titleColor);
    drawPanelDivider(static_cast<int>(kResultPanelRect.x) + 40,
                     static_cast<int>(kResultPanelRect.y) + 74,
                     static_cast<int>(kResultPanelRect.width) - 80);

    if (ui.newRecord) {
        const Rectangle badge{kResultPanelRect.x + kResultPanelRect.width - 132,
                              kResultPanelRect.y - 14, 116, 26};
        DrawRectangleRec(badge, kWarning);
        DrawRectangleLinesEx(badge, 2.0f, kBackground);
        drawTextCentered("NEW RECORD", badge, 8, kBackground);
    }

    int y = static_cast<int>(kResultPanelRect.y) + 96;
    auto drawRow = [&y](const char* label, const char* value, bool primary, bool muted) {
        const int labelSize = primary ? 10 : 9;
        drawTextFit(label, 304, y + (primary ? 5 : 2), labelSize, 7, 150, kMutedText);
        drawTextRightFit(value, 656, y, primary ? 16 : 12, 8, 320, muted ? kMutedText : kText);
        y += primary ? 54 : 42;
    };

    char line[96] = {};
    if (!sprint) {
        std::snprintf(line, sizeof(line), "%d", game.stats().score);
        drawRow("SCORE", line, true, false);
        std::snprintf(line, sizeof(line), "%d", game.stats().level);
        drawRow("LEVEL", line, false, false);
        std::snprintf(line, sizeof(line), "%d", game.stats().lines);
        drawRow("LINES", line, false, false);
        std::snprintf(line, sizeof(line), "%d", ui.bestMarathonScore);
        drawRow("BEST", line, false, true);
    } else if (success) {
        char timeBuf[32] = {};
        formatTime(timeBuf, sizeof(timeBuf), game.elapsedSeconds());
        drawRow("TIME", timeBuf, true, false);
        drawRow("LINES", "40 / 40", false, false);
        std::snprintf(line, sizeof(line), "%d", game.stats().score);
        drawRow("SCORE", line, false, false);
        if (ui.hasBestSprintTime) {
            formatTime(timeBuf, sizeof(timeBuf),
                       static_cast<double>(ui.bestSprintTimeMs) / 1000.0);
            drawRow("BEST", timeBuf, false, true);
        } else {
            drawRow("BEST", "--:--.--", false, true);
        }
    } else {
        std::snprintf(line, sizeof(line), "%d / 40", game.displayLines());
        drawRow("LINES", line, true, false);
        char timeBuf[32] = {};
        formatTime(timeBuf, sizeof(timeBuf), game.elapsedSeconds());
        drawRow("TIME", timeBuf, false, false);
        std::snprintf(line, sizeof(line), "%d", game.stats().score);
        drawRow("SCORE", line, false, false);
    }

    drawCompactButton(kResultRetryRect, "RETRY", ui.resultIndex == 0, ui, kAccent);
    drawCompactButton(kResultMenuRect, "MAIN MENU", ui.resultIndex == 1, ui, kAccent);
    drawTextCenteredFit("UP/DOWN SELECT   ENTER ACTIVATE   ESC MENU",
                        Rectangle{kResultPanelRect.x, kResultPanelRect.y + 368,
                                  kResultPanelRect.width, 20},
                        9, 7, kMutedText);
}

}  // namespace

bool uiMainMenuMarathonHit(int x, int y) { return pointInRect(x, y, kMenuMarathonRect); }
bool uiMainMenuSprintHit(int x, int y) { return pointInRect(x, y, kMenuSprintRect); }
bool uiPauseItemHit(int index, int x, int y) {
    switch (index) {
        case 0: return pointInRect(x, y, kPauseResumeRect);
        case 1: return pointInRect(x, y, kPauseRestartRect);
        case 2: return pointInRect(x, y, kPauseSoundRect);
        case 3: return pointInRect(x, y, kPauseMenuRect);
        default: return false;
    }
}
bool uiPauseConfirmHit(int index, int x, int y) {
    if (index == 0) return pointInRect(x, y, kPauseConfirmYesRect);
    if (index == 1) return pointInRect(x, y, kPauseConfirmNoRect);
    return false;
}
bool uiResultItemHit(int index, int x, int y) {
    if (index == 0) return pointInRect(x, y, kResultRetryRect);
    if (index == 1) return pointInRect(x, y, kResultMenuRect);
    return false;
}

void loadRenderer() {
    if (gVirtualTarget.texture.id == 0) {
        gVirtualTarget = LoadRenderTexture(kVirtualWidth, kVirtualHeight);
        SetTextureFilter(gVirtualTarget.texture, TEXTURE_FILTER_POINT);
    }
    const char* fontPath = "assets/fonts/PressStart2P-Regular.ttf";
    if (FileExists(fontPath)) {
        gFont = LoadFontEx(fontPath, 64, nullptr, 0);
        gFontLoaded = gFont.texture.id != 0;
        if (gFontLoaded) {
            SetTextureFilter(gFont.texture, TEXTURE_FILTER_POINT);
        }
    }
}

void drawFrame(const Game& game, const UiViewState& ui) {
    const int screenWidth = GetScreenWidth();
    const int screenHeight = GetScreenHeight();
    const float scale = std::min(static_cast<float>(screenWidth) / static_cast<float>(kVirtualWidth),
                                 static_cast<float>(screenHeight) / static_cast<float>(kVirtualHeight));
    const float viewportWidth = static_cast<float>(kVirtualWidth) * scale;
    const float viewportHeight = static_cast<float>(kVirtualHeight) * scale;
    const float offsetX = (static_cast<float>(screenWidth) - viewportWidth) * 0.5f;
    const float offsetY = (static_cast<float>(screenHeight) - viewportHeight) * 0.5f;

    BeginTextureMode(gVirtualTarget);
    ClearBackground(kBackground);

    if (game.state() == GameState::MainMenu) {
        drawMainMenu(game, ui);
    } else {
        drawBoardFrame();
        drawLockedAndActive(game);
        drawGameplayHud(game, ui);

        if (game.state() == GameState::Paused) {
            drawPauseOverlay(ui);
        } else if (game.state() == GameState::GameOver || game.state() == GameState::Completed) {
            drawResultOverlay(game, ui);
        }
    }

    EndTextureMode();

    BeginDrawing();
    ClearBackground(BLACK);
    DrawTexturePro(gVirtualTarget.texture,
                   Rectangle{0.0f, 0.0f, static_cast<float>(gVirtualTarget.texture.width),
                             -static_cast<float>(gVirtualTarget.texture.height)},
                   Rectangle{offsetX, offsetY, viewportWidth, viewportHeight},
                   Vector2{0.0f, 0.0f}, 0.0f, WHITE);
    EndDrawing();
}

void unloadRenderer() {
    if (gFontLoaded) {
        UnloadFont(gFont);
        gFontLoaded = false;
    }
    if (gVirtualTarget.texture.id != 0) {
        UnloadRenderTexture(gVirtualTarget);
        gVirtualTarget = {};
    }
}

}  // namespace blockfall
