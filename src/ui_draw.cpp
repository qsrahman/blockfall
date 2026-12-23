#include "ui_draw.h"

#include <algorithm>
#include <array>
#include <cstdio>

namespace blockfall {
namespace ui {
namespace {

constexpr std::array<Color, 7> kPieceColors = {{
    rgb(66, 217, 232),   // I
    rgb(244, 211, 79),   // O
    rgb(181, 140, 255),  // T
    rgb(86, 139, 255),   // J
    rgb(255, 163, 77),   // L
    rgb(112, 214, 138),  // S
    rgb(255, 102, 119),  // Z
}};

Font gFont{};
bool gFontLoaded = false;

Color mixColor(Color a, Color b, float t) {
    auto mixChannel = [t](unsigned char x, unsigned char y) {
        const float value = static_cast<float>(x) +
                            (static_cast<float>(y) - static_cast<float>(x)) * t;
        return static_cast<unsigned char>(std::clamp(static_cast<int>(value), 0, 255));
    };
    return Color{mixChannel(a.r, b.r), mixChannel(a.g, b.g), mixChannel(a.b, b.b),
                 mixChannel(a.a, b.a)};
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

}  // namespace

void loadUiFont() {
    const char* fontPath = "assets/fonts/PressStart2P-Regular.ttf";
    if (FileExists(fontPath)) {
        gFont = LoadFontEx(fontPath, 64, nullptr, 0);
        gFontLoaded = gFont.texture.id != 0;
        if (gFontLoaded) {
            SetTextureFilter(gFont.texture, TEXTURE_FILTER_POINT);
        }
    }
}

void unloadUiFont() {
    if (gFontLoaded) {
        UnloadFont(gFont);
        gFontLoaded = false;
    }
}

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

void formatTime(char* out, std::size_t size, double seconds) {
    const int totalCentiseconds = static_cast<int>(seconds * 100.0);
    const int minutes = totalCentiseconds / 6000;
    const int secs = (totalCentiseconds / 100) % 60;
    const int centis = totalCentiseconds % 100;
    std::snprintf(out, size, "%02d:%02d.%02d", minutes, secs, centis);
}

void drawPanel(Rectangle bounds, Color fill) {
    DrawRectangleRec(bounds, fill);
    DrawRectangleLinesEx(bounds, 2, kBorder);
}

void drawPanelDivider(int x, int y, int width) {
    DrawRectangle(x, y, width, 1, kPanelDivider);
}

void drawButton(Rectangle rect, const char* label, bool selected, const UiViewState& ui,
                bool accent) {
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
                       Color selectedBorder) {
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

void drawCell(int x, int y, Color fill, bool ghost) {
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

}  // namespace ui
}  // namespace blockfall
