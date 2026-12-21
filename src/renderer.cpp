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
constexpr Color kGrid = rgb(38, 51, 77);
constexpr Color kText = rgb(237, 243, 255);
constexpr Color kMutedText = rgb(154, 169, 197);
constexpr Color kAccent = rgb(88, 216, 232);
constexpr Color kAccentSoft = rgb(137, 230, 198);
constexpr Color kDanger = rgb(255, 101, 122);
constexpr Color kOverlay = rgb(9, 13, 26, 210);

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

constexpr Rectangle kMenuMarathonRect{220, 250, 520, 84};
constexpr Rectangle kMenuSprintRect{220, 348, 520, 84};

constexpr Rectangle kPausePanelRect{300, 180, 360, 360};
constexpr Rectangle kPauseResumeRect{340, 260, 280, 38};
constexpr Rectangle kPauseRestartRect{340, 306, 280, 38};
constexpr Rectangle kPauseSoundRect{340, 352, 280, 38};
constexpr Rectangle kPauseMenuRect{340, 398, 280, 38};
constexpr Rectangle kPauseConfirmYesRect{340, 320, 120, 36};
constexpr Rectangle kPauseConfirmNoRect{500, 320, 120, 36};

constexpr Rectangle kResultPanelRect{260, 170, 440, 360};
constexpr Rectangle kResultRetryRect{340, 430, 120, 40};
constexpr Rectangle kResultMenuRect{500, 430, 120, 40};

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

void drawTextCentered(const char* text, Rectangle bounds, int fontSize, Color color) {
    const int width = measureTextWidth(text, fontSize);
    const int x = static_cast<int>(bounds.x + (bounds.width - static_cast<float>(width)) / 2.0f);
    const int y = static_cast<int>(bounds.y + (bounds.height - static_cast<float>(fontSize)) / 2.0f);
    drawText(text, x, y, fontSize, color);
}

void drawPanel(Rectangle bounds, Color fill = kPanel) {
    DrawRectangleRec(bounds, fill);
    DrawRectangleLinesEx(bounds, 2, kBorder);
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
        drawText(">", static_cast<int>(rect.x) + 10, static_cast<int>(rect.y) + 10, 18, kAccent);
    }
    const int textX = static_cast<int>(rect.x) + 34;
    const int maxWidth = static_cast<int>(rect.width) - 48;
    const int fontSize = fitFontSize(label, 18, 12, maxWidth);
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
    if (selected) {
        drawText(">", static_cast<int>(rect.x) + 8, static_cast<int>(rect.y) + 11, 16, kAccent);
    }
    const int maxWidth = static_cast<int>(rect.width) - (selected ? 34 : 20);
    const int fontSize = fitFontSize(label, 16, 12, maxWidth);
    drawTextCentered(label, Rectangle{rect.x + (selected ? 8.0f : 0.0f), rect.y,
                                      rect.width - (selected ? 8.0f : 0.0f), rect.height},
                     fontSize, kText);
}

void drawCell(int x, int y, Color fill, bool ghost = false) {
    DrawRectangle(x + 1, y + 1, kCellSize - 2, kCellSize - 2, fill);
    if (!ghost) {
        DrawRectangle(x + 3, y + 3, kCellSize - 6, 4, Fade(RAYWHITE, 0.18f));
    }
    DrawRectangleLines(x + 1, y + 1, kCellSize - 2, kCellSize - 2,
                       ghost ? Fade(kMutedText, 0.45f) : kBorder);
}

void drawPiecePreview(PieceType type, int centerX, int centerY, int cellSize, Color color) {
    const PieceCells offsets = localCells(type, Rotation::Spawn);
    for (const Position& offset : offsets) {
        const int x = centerX + (offset.x - 2) * cellSize;
        const int y = centerY + (offset.y - 1) * cellSize;
        DrawRectangle(x + 1, y + 1, cellSize - 2, cellSize - 2, color);
        DrawRectangleLines(x + 1, y + 1, cellSize - 2, cellSize - 2, kBorder);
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
    DrawRectangle(kBoardX - 2, kBoardY - 2, kBoardWidthPx + 4, kBoardHeightPx + 4, kPanel);
    DrawRectangleLinesEx(
        Rectangle{static_cast<float>(kBoardX - 2), static_cast<float>(kBoardY - 2),
                  static_cast<float>(kBoardWidthPx + 4), static_cast<float>(kBoardHeightPx + 4)},
        2, kBorder);

    for (int y = 0; y < kVisibleRows; ++y) {
        for (int x = 0; x < Board::width(); ++x) {
            const int px = kBoardX + x * kCellSize;
            const int py = kBoardY + y * kCellSize;
            DrawRectangleLines(px, py, kCellSize, kCellSize, kGrid);
        }
    }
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
    drawBoardPiece(game.ghostPiece(), Fade(colorForType(active.type), 0.28f), true);
    drawBoardPiece(active, colorForType(active.type), false);
}
void drawGameplayHud(const Game& game, const UiViewState& ui) {
    drawText("BLOCKFALL", 40, 26, 28, kText);
    drawText(modeName(game.mode()), 410, 32, 20, kAccent);

    // Hold panel
    drawPanel(Rectangle{112, 112, 164, 128});
    drawText("HOLD", 128, 124, 18, kMutedText);
    const auto held = game.heldPiece();
    if (!held) {
        drawText("EMPTY", 160, 176, 16, kMutedText);
    } else {
        const Color heldColor =
            game.holdAvailable() ? colorForType(*held) : Fade(colorForType(*held), 0.35f);
        drawPiecePreview(*held, 194, 186, 18, heldColor);
    }
    if (!game.holdAvailable()) {
        drawText("USED", 170, 214, 14, kDanger);
    }

    // Controls panel
    drawPanel(Rectangle{112, 264, 164, 220});
    drawText("CONTROLS", 128, 276, 18, kMutedText);
    drawText("MOVE  A/D", 128, 308, 14, kText);
    drawText("ROT   Z/X", 128, 330, 14, kText);
    drawText("DROP  S/SPC", 128, 352, 14, kText);
    drawText("HOLD  C", 128, 374, 14, kText);
    drawText("PAUSE P/ESC", 128, 396, 14, kText);
    drawText("SOUND M", 128, 418, 14, kText);
    drawText(ui.soundEnabled ? "ON" : "OFF", 128, 448, 16,
             ui.soundEnabled ? kAccentSoft : kDanger);

    // Next panel
    drawPanel(Rectangle{684, 112, 164, 258});
    drawText("NEXT", 700, 124, 18, kMutedText);
    const auto preview = game.queue().preview();
    for (std::size_t i = 0; i < preview.size(); ++i) {
        drawPiecePreview(preview[i], 766, 176 + static_cast<int>(i) * 42, 16,
                         colorForType(preview[i]));
    }

    // Stats panel
    drawPanel(Rectangle{684, 390, 164, 236});
    const GameStats& stats = game.stats();
    char line[64] = {};
    if (game.mode() == GameMode::Sprint) {
        char timeBuf[32] = {};
        formatTime(timeBuf, sizeof(timeBuf), game.elapsedSeconds());
        std::snprintf(line, sizeof(line), "TIME %s", timeBuf);
        drawText(line, 700, 410, 20, kText);

        std::snprintf(line, sizeof(line), "LINES %d/%d", game.displayLines(), kSprintLineGoal);
        drawText(line, 700, 446, 16, kText);
        const float progress = static_cast<float>(game.displayLines()) /
                               static_cast<float>(kSprintLineGoal);
        DrawRectangle(700, 466, 132, 8, rgb(40, 53, 82));
        DrawRectangle(700, 466, static_cast<int>(132.0f * progress), 8, kAccentSoft);
        DrawRectangleLines(700, 466, 132, 8, kBorder);

        std::snprintf(line, sizeof(line), "SCORE %d", stats.score);
        drawText(line, 700, 488, 16, kMutedText);
        std::snprintf(line, sizeof(line), "LEVEL %d", stats.level);
        drawText(line, 700, 510, 14, kMutedText);
        if (ui.hasBestSprintTime) {
            formatTime(timeBuf, sizeof(timeBuf), static_cast<double>(ui.bestSprintTimeMs) / 1000.0);
            std::snprintf(line, sizeof(line), "BEST %s", timeBuf);
            drawText(line, 700, 536, 14, kMutedText);
        } else {
            drawText("BEST --:--.--", 700, 536, 14, kMutedText);
        }
        if (stats.combo > 0) {
            std::snprintf(line, sizeof(line), "COMBO x%d", stats.combo);
            drawText(line, 700, 560, 14, kAccentSoft);
        }
    } else {
        std::snprintf(line, sizeof(line), "SCORE %d", stats.score);
        drawText(line, 700, 410, 20, kText);
        std::snprintf(line, sizeof(line), "LEVEL %d", stats.level);
        drawText(line, 700, 446, 18, kText);
        std::snprintf(line, sizeof(line), "LINES %d", stats.lines);
        drawText(line, 700, 482, 18, kText);
        std::snprintf(line, sizeof(line), "BEST %d", ui.bestMarathonScore);
        drawText(line, 700, 518, 16, kMutedText);
        if (stats.combo > 0) {
            std::snprintf(line, sizeof(line), "COMBO x%d", stats.combo);
            drawText(line, 700, 548, 14, kAccentSoft);
        }
    }

    if (game.state() == GameState::Paused) {
        drawText("P / ESC RESUME", 40, 676, 16, kMutedText);
    } else if (game.state() == GameState::GameOver || game.state() == GameState::Completed) {
        drawText("ENTER SELECT  ESC MENU", 40, 676, 16, kMutedText);
    } else {
        drawText("P / ESC PAUSE", 40, 676, 16, kMutedText);
    }

    if (ui.statusSecondsLeft > 0.0 && !ui.statusLine.empty()) {
        const int fontSize = 18;
        const int width = measureTextWidth(ui.statusLine.c_str(), fontSize);
        const int x = kBoardX + (kBoardWidthPx - width) / 2;
        const int y = kBoardY + 18;
        DrawRectangle(x - 10, y - 6, width + 20, 30, Fade(rgb(10, 16, 30), 0.72f));
        drawText(ui.statusLine.c_str(), x, y, fontSize, kAccentSoft);
    }
    if (ui.levelUpSecondsLeft > 0.0) {
        drawText("LEVEL UP", 700, 584, 14, kAccentSoft);
    }
    if (ui.flashSecondsLeft > 0.0 && ui.flashAlpha > 0.0) {
        DrawRectangle(kBoardX, kBoardY, kBoardWidthPx, kBoardHeightPx,
                      Fade(RAYWHITE, static_cast<float>(ui.flashAlpha)));
    }
}

void drawMainMenu(const Game& /*game*/, const UiViewState& ui) {
    drawTextCentered("B L O C K F A L L", Rectangle{0, 70, kVirtualWidth, 50}, 44, kText);
    drawTextCentered("RETRO BLOCK PUZZLE / ARCADE", Rectangle{0, 126, kVirtualWidth, 24}, 16,
                     kMutedText);

    drawButton(kMenuMarathonRect, "MARATHON - Endless play, chase high score",
               ui.mainMenuIndex == 0, ui);
    drawButton(kMenuSprintRect, "SPRINT - Clear 40 lines as fast as possible",
               ui.mainMenuIndex == 1, ui);

    // Records
    drawPanel(Rectangle{260, 470, 190, 70});
    drawText("MARATHON BEST", 276, 480, 14, kMutedText);
    char buf[64] = {};
    std::snprintf(buf, sizeof(buf), "%09d", ui.bestMarathonScore);
    drawText(buf, 292, 504, 22, kText);

    drawPanel(Rectangle{510, 470, 190, 70});
    drawText("SPRINT BEST", 526, 480, 14, kMutedText);
    if (ui.hasBestSprintTime) {
        char timeBuf[32] = {};
        formatTime(timeBuf, sizeof(timeBuf), static_cast<double>(ui.bestSprintTimeMs) / 1000.0);
        drawText(timeBuf, 548, 504, 22, kText);
    } else {
        drawText("--:--.--", 562, 504, 22, kMutedText);
    }

    char sound[64] = {};
    std::snprintf(sound, sizeof(sound), "M SOUND: %s", ui.soundEnabled ? "ON" : "OFF");
    drawTextCentered("UP/DOWN SELECT    ENTER START", Rectangle{0, 590, kVirtualWidth, 20}, 16,
                     kMutedText);
    drawTextCentered(sound, Rectangle{0, 618, kVirtualWidth, 20}, 14,
                     ui.soundEnabled ? kAccentSoft : kDanger);
    drawTextCentered("ESC / Q QUIT", Rectangle{0, 644, kVirtualWidth, 20}, 14, kMutedText);
}

void drawPauseOverlay(const UiViewState& ui) {
    DrawRectangle(0, 0, kVirtualWidth, kVirtualHeight, kOverlay);
    drawPanel(kPausePanelRect, rgb(24, 33, 56, 245));
    drawTextCentered("PAUSED", Rectangle{kPausePanelRect.x, kPausePanelRect.y + 18,
                                          kPausePanelRect.width, 40},
                     34, kAccent);

    if (!ui.pauseRestartConfirm) {
        drawButton(kPauseResumeRect, "RESUME", ui.pauseIndex == 0, ui);
        drawButton(kPauseRestartRect, "RESTART", ui.pauseIndex == 1, ui);
        char soundLabel[32] = {};
        std::snprintf(soundLabel, sizeof(soundLabel), "SOUND: %s", ui.soundEnabled ? "ON" : "OFF");
        drawButton(kPauseSoundRect, soundLabel, ui.pauseIndex == 2, ui);
        drawButton(kPauseMenuRect, "MAIN MENU", ui.pauseIndex == 3, ui);
        drawTextCentered("ENTER SELECT   ESC BACK", Rectangle{kPausePanelRect.x, 490, kPausePanelRect.width, 20},
                         14, kMutedText);
    } else {
        drawTextCentered("RESTART CURRENT RUN?", Rectangle{kPausePanelRect.x, 270, kPausePanelRect.width, 24},
                         20, kText);
        drawTextCentered("This discards the current run.", Rectangle{kPausePanelRect.x, 296, kPausePanelRect.width, 20},
                         14, kMutedText);
        drawCompactButton(kPauseConfirmYesRect, "YES", ui.pauseRestartConfirmIndex == 0, ui, kDanger);
        drawCompactButton(kPauseConfirmNoRect, "NO", ui.pauseRestartConfirmIndex == 1, ui, kAccent);
        drawTextCentered("ENTER CONFIRM   ESC CANCEL", Rectangle{kPausePanelRect.x, 490, kPausePanelRect.width, 20},
                         14, kMutedText);
    }
}

void drawResultOverlay(const Game& game, const UiViewState& ui) {
    DrawRectangle(kBoardX, kBoardY, kBoardWidthPx, kBoardHeightPx, Fade(kBackground, 0.70f));
    drawPanel(kResultPanelRect, rgb(24, 33, 56, 245));

    const bool sprint = game.mode() == GameMode::Sprint;
    const bool success = game.state() == GameState::Completed;
    const char* title = success ? "SPRINT COMPLETE" : "GAME OVER";
    const Color titleColor = success ? kAccentSoft : kDanger;
    drawTextCentered(title, Rectangle{kResultPanelRect.x, kResultPanelRect.y + 20, kResultPanelRect.width, 38},
                     34, titleColor);

    char line[96] = {};
    int y = 250;
    if (!sprint) {
        std::snprintf(line, sizeof(line), "SCORE      %d", game.stats().score);
        drawText(line, 320, y, 20, kText); y += 34;
        std::snprintf(line, sizeof(line), "LEVEL      %d", game.stats().level);
        drawText(line, 320, y, 20, kText); y += 34;
        std::snprintf(line, sizeof(line), "LINES      %d", game.stats().lines);
        drawText(line, 320, y, 20, kText); y += 34;
        std::snprintf(line, sizeof(line), "BEST       %d", ui.bestMarathonScore);
        drawText(line, 320, y, 20, kMutedText); y += 34;
    } else if (success) {
        char timeBuf[32] = {};
        formatTime(timeBuf, sizeof(timeBuf), game.elapsedSeconds());
        std::snprintf(line, sizeof(line), "TIME       %s", timeBuf);
        drawText(line, 320, y, 22, kText); y += 36;
        drawText("LINES      40 / 40", 320, y, 20, kText); y += 34;
        std::snprintf(line, sizeof(line), "SCORE      %d", game.stats().score);
        drawText(line, 320, y, 18, kMutedText); y += 30;
        if (ui.hasBestSprintTime) {
            formatTime(timeBuf, sizeof(timeBuf), static_cast<double>(ui.bestSprintTimeMs) / 1000.0);
            std::snprintf(line, sizeof(line), "BEST       %s", timeBuf);
        } else {
            std::snprintf(line, sizeof(line), "BEST       --:--.-");
        }
        drawText(line, 320, y, 18, kMutedText); y += 30;
    } else {
        std::snprintf(line, sizeof(line), "LINES      %d / 40", game.displayLines());
        drawText(line, 320, y, 20, kText); y += 34;
        char timeBuf[32] = {};
        formatTime(timeBuf, sizeof(timeBuf), game.elapsedSeconds());
        std::snprintf(line, sizeof(line), "TIME       %s", timeBuf);
        drawText(line, 320, y, 20, kText); y += 34;
        std::snprintf(line, sizeof(line), "SCORE      %d", game.stats().score);
        drawText(line, 320, y, 20, kMutedText); y += 34;
    }

    if (ui.newRecord) {
        drawText("NEW RECORD!", 560, 250, 20, kAccentSoft);
    }

    drawCompactButton(kResultRetryRect, "RETRY", ui.resultIndex == 0, ui, kAccent);
    drawCompactButton(kResultMenuRect, "MAIN MENU", ui.resultIndex == 1, ui, kAccent);

    drawTextCentered("ENTER SELECT   ESC MENU", Rectangle{kResultPanelRect.x, 486, kResultPanelRect.width, 20},
                     14, kMutedText);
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
    const char* fontPath = "assets/fonts/KenneyPixel.ttf";
    if (FileExists(fontPath)) {
        gFont = LoadFont(fontPath);
        gFontLoaded = gFont.texture.id != 0;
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
            // Keep board visible but dimmed behind pause panel.
            DrawRectangle(kBoardX, kBoardY, kBoardWidthPx, kBoardHeightPx, Fade(kBackground, 0.35f));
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
