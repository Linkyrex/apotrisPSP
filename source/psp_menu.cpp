#ifdef PSP
// Menus, pause and results drawn at 480x272 with a real font: the game still
// runs its own menu logic, and this redraws what it writes.

#include "version.h"
#include <SDL2/SDL.h>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "Tilengine.h"
#include "def.h"
#include "platform.hpp"
#include "psp_draw.h"
#include "psp_text.h"
#include "scene.hpp"
#include "sceneModes.hpp"
#include "text.h"

int pspOverlayMenu = 0;

namespace {

std::map<int, std::string> words;      // by first tile of the word sprite
std::map<int, bool> slowWords;
std::map<const OBJ_ATTR*, int> placed; // sprite -> first tile
uint32_t grid[32][32];
struct Small { std::string text; int x, y, color; };
std::vector<Small> smallText;

} // namespace

void pspTextWord(int tiles, const std::string& text) { words[tiles] = text; }
void pspTextWordSlow(int tiles, bool slow) { slowWords[tiles] = slow; }
void pspTextShow(const void* sprite, int tiles) {
    placed[static_cast<const OBJ_ATTR*>(sprite)] = tiles;
}
void pspTextTile(int x, int y, uint32_t value) {
    if (x >= 0 && x < 32 && y >= 0 && y < 32) grid[y][x] = value;
}
void pspTextSmall(const std::string& text, int x, int y, int color) {
    for (Small& s : smallText) {
        if (s.x == x && s.y == y) {
            s = {text, x, y, color};
            return;
        }
    }
    smallText.push_back({text, x, y, color});
}
void pspTextClearSmall() { smallText.clear(); }
int pspNameRow = -1;

void pspTextReset() {
    pspNameRow = -1;
    words.clear();
    slowWords.clear();
    placed.clear();
    smallText.clear();
    std::memset(grid, 0, sizeof(grid));
}

namespace psp {

namespace {

// GBA 240x160 -> PSP 480x272.
int sx(int x) { return x * 2; }
int sy(int y) { return y * 17 / 10; }

Rgb shade(int palette) {
    const Theme& look = menuTheme();
    if (palette >= 15) return look.value;
    if (palette == 14) return look.label;
    const auto mid = [](int a, int b) { return (Uint8)((a + b) / 2); };
    return {mid(look.label.r, look.background.r), mid(look.label.g, look.background.g),
            mid(look.label.b, look.background.b)};
}

// Keeps the original alignment although the new font has other widths.
void place(int font, const std::string& text, int x, int y, int gbaWidth, Rgb color) {
    const int centre = x + gbaWidth / 2;
    const int width = textWidth(font, text);
    int px = sx(x);
    if (centre > 112 && centre < 128) px = 240 - width / 2;
    else if (x + gbaWidth >= 190) px = sx(x + gbaWidth) - width;
    px = max(2, min(px, 478 - width));
    drawText(font, text, px, sy(y) + sy(4) - fontHeight(font) / 2, color);
}

void backdrop() {
    clear(menuTheme().background);
    static int frame = 0;
    frame++;
    static const int kShapes[7][4][2] = {
        {{0, 0}, {1, 0}, {2, 0}, {3, 0}}, {{0, 0}, {0, 1}, {1, 1}, {2, 1}},
        {{2, 0}, {0, 1}, {1, 1}, {2, 1}}, {{0, 0}, {1, 0}, {0, 1}, {1, 1}},
        {{1, 0}, {2, 0}, {0, 1}, {1, 1}}, {{1, 0}, {0, 1}, {1, 1}, {2, 1}},
        {{0, 0}, {1, 0}, {1, 1}, {2, 1}}};
    for (int i = 0; i < 10; i++) {
        const int piece = (i * 3) % 7;
        const int x = (i * 137 + 23) % 450;
        const int y = (i * 89 + frame * (2 + i % 3) / 6) % 330 - 40;
        for (const auto& c : kShapes[piece])
            block(piece, x + c[0] * 13, y + c[1] * 13, 34);
    }
}

// The word sprites that are on screen right now.
struct Word { std::string text; int x, y, palette; bool slow; };

std::vector<Word> visibleWords() {
    std::vector<Word> out;
    for (const auto& [sprite, tiles] : placed) {
        if (!sprite->enabled || sprite->tile_start < tiles ||
            sprite->tile_start > tiles + 24)
            continue;
        const auto word = words.find(tiles);
        if (word == words.end() || word->second.empty()) continue;
        out.push_back({word->second, sprite->x, sprite->y, sprite->palette,
                       slowWords[tiles]});
    }
    return out;
}

void wrapped(const std::string& text, int y) {
    std::vector<std::string> lines{""};
    size_t from = 0;
    while (from < text.size()) {
        size_t to = text.find(' ', from);
        if (to == std::string::npos) to = text.size();
        const std::string word = text.substr(from, to - from);
        std::string& line = lines.back();
        if (!line.empty() && textWidth(kCaption, line + " " + word) > 440)
            lines.push_back(word);
        else
            line += (line.empty() ? "" : " ") + word;
        from = to + 1;
    }
    y -= (int)(lines.size() - 1) * 13;
    for (const std::string& line : lines) {
        drawText(kCaption, line, 240 - textWidth(kCaption, line) / 2, y, menuTheme().label);
        y += 13;
    }
}

// Highlight bar behind the row that the original cursor sprites mark.
void cursor() {
    const OBJ_ATTR* left = &obj_buffer[1];
    if (!left->enabled || left->tile_start != 7 * 16) return;
    const int y = sy(left->y + 9);
    fill(36, y - 12, 408, 24, menuTheme().highlight);
    fill(36, y - 12, 4, 24, menuTheme().accent);
}

void tileText() {
    for (int row = 0; row < 32; row++) {
        std::string run;
        int start = 0, palette = 15;
        for (int col = 0; col <= 32; col++) {
            int c = 0;
            if (col < 30) {
                Tile tile;
                tile.value = grid[row][col];
                // Indices below 95 are the font; 0 is the space.
                if (tile.index > 0 && tile.index < 95) {
                    c = tile.index + 32;
                    palette = tile.palette;
                }
            }
            if (row == pspNameRow) {
                // The name field: one slot per tile, so the cursor lines up.
                if (c) {
                    const std::string letter(1, (char)c);
                    drawText(kRow, letter, sx(col * 8) + 8 - textWidth(kRow, letter) / 2,
                             sy(row * 8) + sy(4) - fontHeight(kRow) / 2, shade(palette));
                }
                continue;
            }
            if (c) {
                if (run.empty()) start = col;
                else run.resize(col - start, ' ');
                run += (char)c;
            } else if (!run.empty() && col - start > (int)run.size()) {
                // Two blank cells end a phrase.
                place(kRow, run, start * 8, row * 8, run.size() * 8, shade(palette));
                run.clear();
            }
        }
        if (!run.empty())
            place(kRow, run, start * 8, row * 8, run.size() * 8, shade(palette));
    }
}

// The title, built from the same blocks as the game.
void logo(int y) {
    static const char* const kLetters[7][5] = {
        {" ## ", "#  #", "####", "#  #", "#  #"}, {"### ", "#  #", "### ", "#   ", "#   "},
        {" ## ", "#  #", "#  #", "#  #", " ## "}, {"###", " # ", " # ", " # ", " # "},
        {"### ", "#  #", "### ", "# # ", "#  #"}, {"###", " # ", " # ", " # ", "###"},
        {" ###", "#   ", " ## ", "   #", "### "}};
    static const int kColour[7] = {6, 2, 3, 4, 0, 1, 5};
    const int cell = 13;
    int x = 240 - 32 * cell / 2;
    for (int letter = 0; letter < 7; letter++) {
        const int width = (int)strlen(kLetters[letter][0]);
        for (int row = 0; row < 5; row++)
            for (int col = 0; col < width; col++)
                if (kLetters[letter][row][col] == '#')
                    block(kColour[letter], x + col * cell, y + row * cell, 255);
        x += (width + 1) * cell;
    }
}

// Every screen but the game itself, which only counts while a menu is over it.
bool covers() {
    if (!scene) return false;
    return !dynamic_cast<GameScene*>(scene) || pspOverlayMenu > 0;
}

} // namespace

// The start screen, all our own: nothing of the original one is mirrored.
void titleScreen() {
    static int frame = 0;
    frame++;
    const Theme& look = menuTheme();
    backdrop();
    logo(52);
    const std::string edition = "P S P   E D I T I O N";
    const int width = textWidth(kValue_, edition);
    centredText(kValue_, edition, 240, 130, look.value);
    fill(240 - width / 2 - 62, 140, 48, 2, look.accent);
    fill(240 + width / 2 + 14, 140, 48, 2, look.accent);
    if (frame % 60 < 42) {
        fill(170, 184, 140, 28, look.highlight);
        fill(170, 210, 140, 2, look.accent);
        centredText(kValue_, "PRESS START", 240, 186, look.value);
    }
    drawText(kCaption, "v" APOTRIS_VERSION, 8, 254, look.label);
    const std::string by = "original game by akouzoukos";
    drawText(kCaption, by, 472 - textWidth(kCaption, by), 254, look.label);
}

bool renderMenu() {
    if (!covers()) return false;
    if (dynamic_cast<TitleScene*>(scene)) {
        titleScreen();
        return true;
    }
    backdrop();
    cursor();

    std::vector<Word> shown = visibleWords();

    for (const Word& w : shown) {
        if (w.slow) {
            wrapped(w.text, 255);
            continue;
        }
        // Option values carry a space where their cursor bracket would be.
        std::string text = w.text;
        place(kValue_, text, w.x, w.y, getVariableWidth(text), shade(w.palette));
    }
    tileText();
    for (const Small& s : smallText)
        drawText(kCaption, s.text, sx(s.x), sy(s.y), s.color == 1 ? shade(13) : menuTheme().value);
    return true;
}

} // namespace psp
#endif
