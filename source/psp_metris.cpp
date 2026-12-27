#ifdef PSP
// Draws the running game at the PSP's own resolution instead of scaling the
// GBA picture: dark well, rounded glossy blocks, HOLD / stats left, NEXT right.

#include <SDL2/SDL.h>
#include <string>
#include <utility>
#include <vector>

#include "blockEngine.hpp"
#include "def.h"
#include "platform.hpp"
#include "psp_draw.h"
#include "psp_font.h"
#include "psp_metris.h"
#include "sceneGameplay.hpp"

bool pspGameFrame = false;
const char* pspCountdown = nullptr;

extern bool demo;
extern int goalLineHeight;
extern int clearTimer;
extern int maxClearTimer;
extern int eventPauseTimer;
extern std::list<FloatText> floatingList;

using psp::Rgb;
using psp::kBackground;
using psp::kLabel;
using psp::kValue;
using psp::fill;
using psp::textWidth;

namespace {

constexpr int kColumns = 10, kRows = 20, kCell = 13;
constexpr int kWellX = (480 - kColumns * kCell) / 2;
constexpr int kWellY = (272 - kRows * kCell) / 2;
constexpr int kLeftX = 70, kRightX = 320;

constexpr Rgb kColors[] = {
    {79, 209, 232},  // I
    {92, 140, 255},  // J
    {242, 153, 77},  // L
    {242, 201, 77},  // O
    {92, 217, 138},  // S
    {181, 125, 255}, // T
    {242, 105, 92},  // Z
    {128, 132, 146}, // garbage
};
constexpr int kGarbage = 7;
constexpr Rgb kWell{18, 20, 27}, kLine{27, 29, 36};

SDL_Renderer* out = nullptr;
SDL_Texture* blocks[3][8];
SDL_Texture* ghosts[8];
SDL_Texture* fonts[psp::kFontCount];
constexpr int kBlockSizes[3] = {kCell, 10, 8};
const PspFont* const kFonts[psp::kFontCount] = {&pspCaptionFont, &pspValueFont,
                                             &pspBigFont, &pspRowFont};
constexpr int CAPTION = psp::kCaption, VALUE = psp::kValue_, BIG = psp::kBig;

SDL_Texture* makeTexture(int w, int h, const std::vector<Uint32>& pixels) {
    SDL_Texture* t = SDL_CreateTexture(out, SDL_PIXELFORMAT_ABGR8888,
                                       SDL_TEXTUREACCESS_STATIC, w, h);
    if (!t) return nullptr;
    SDL_UpdateTexture(t, nullptr, pixels.data(), w * 4);
    SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
    return t;
}

Uint32 abgr(int r, int g, int b, int a) {
    return (Uint32)a << 24 | (Uint32)b << 16 | (Uint32)g << 8 | (Uint32)r;
}

// Drawn pixel by pixel for the PSP's screen: hard edges, a one pixel gap,
// clipped corners, a light top and a dark bottom. Nothing is half transparent
// at an edge, so nothing blurs.
SDL_Texture* makeBlock(int size, Rgb c, bool ghost) {
    std::vector<Uint32> px(size * size, 0);
    const int body = size - 1; // the last row and column are the gap
    const auto mix = [](int from, int to, int percent) {
        return from + (to - from) * percent / 100;
    };
    for (int y = 0; y < body; y++) {
        for (int x = 0; x < body; x++) {
            const bool left = x == 0, right = x == body - 1;
            const bool top = y == 0, bottom = y == body - 1;
            if ((left || right) && (top || bottom)) continue; // corner
            int to = 0, percent = 0;
            if (ghost) {
                if (!(left || right || top || bottom)) continue;
                percent = 30;
            } else if (top || (y == 1 && !left && !right)) {
                to = 255, percent = top ? 45 : 22;
            } else if (left) {
                to = 255, percent = 20;
            } else if (bottom) {
                percent = 35;
            } else if (right) {
                percent = 20;
            }
            px[y * size + x] = abgr(mix(c.r, to, percent), mix(c.g, to, percent),
                                    mix(c.b, to, percent), 255);
        }
    }
    return makeTexture(size, size, px);
}

void createTextures(SDL_Renderer* renderer) {
    out = renderer;
    for (int i = 0; i < 8; i++) {
        for (int s = 0; s < 3; s++) blocks[s][i] = makeBlock(kBlockSizes[s], kColors[i], false);
        ghosts[i] = makeBlock(kCell, kColors[i], true);
    }
    for (int f = 0; f < psp::kFontCount; f++) {
        const PspFont& font = *kFonts[f];
        std::vector<Uint32> px(512 * font.atlasHeight);
        for (size_t i = 0; i < px.size(); i++) px[i] = abgr(255, 255, 255, font.alpha[i]);
        fonts[f] = makeTexture(512, font.atlasHeight, px);
    }
}

void stamp(SDL_Texture* t, int x, int y, int size, int alpha = 255) {
    SDL_SetTextureAlphaMod(t, alpha);
    const SDL_Rect to{x, y, size, size};
    SDL_RenderCopy(out, t, nullptr, &to);
}

void centered(int f, const std::string& s, int y, Rgb c) {
    psp::drawText(f, s, 240 - textWidth(f, s) / 2, y, c);
}

// A piece in its spawn orientation, centred on (cx, cy).
void preview(int piece, int cx, int cy, int size, int rotationSystem, bool dimmed) {
    if (piece < 0 || piece > 6) return;
    uint16_t* shape = BlockEngine::getShape(piece, 0, rotationSystem);
    int x0 = 4, x1 = -1, y0 = 4, y1 = -1;
    for (int i = 0; i < 16; i++) {
        if (!shape[i]) continue;
        x0 = min(x0, i % 4), x1 = max(x1, i % 4);
        y0 = min(y0, i / 4), y1 = max(y1, i / 4);
    }
    const int cell = kBlockSizes[size];
    const int ox = cx - (x1 - x0 + 1) * cell / 2 - x0 * cell;
    const int oy = cy - (y1 - y0 + 1) * cell / 2 - y0 * cell;
    for (int i = 0; i < 16; i++) {
        if (shape[i])
            stamp(blocks[size][dimmed ? kGarbage : piece], ox + i % 4 * cell,
                  oy + i / 4 * cell, cell, dimmed ? 140 : 255);
    }
    delete[] shape;
}

using Stats = std::vector<std::pair<const char*, std::string>>;

// The same figures the original HUD shows for each mode.
Stats stats() {
    using namespace BlockEngine;
    const int gm = game->gameMode;
    Stats s;
    const auto num = [](long long n) { return std::to_string(n); };
    const int height = game->towerScrollCount + (game->lengthY - game->stackHeight);

    if (gm == ZEN && game->subMode == 2) {
        s.push_back({"HEIGHT", num(height)});
    } else if (gm == MARATHON || gm == ULTRA || gm == BLITZ || gm == CLASSIC || gm == ZEN) {
        s.push_back({"SCORE", num(game->score)});
    } else if (gm == MASTER) {
        s.push_back({"GRADE", GameInfo::masterGrades[game->grade + game->coolCount]});
    } else if (gm == DEATH) {
        s.push_back({"GRADE", GameInfo::deathGrades[game->level / 100 - game->regretCount]});
    } else if (gm == DIG && game->subMode) {
        s.push_back({"PIECES", num(game->pieceCounter)});
    }

    if (gm == BLITZ) {
        const int done = game->level > 1 ? GameInfo::blitzLevels[game->level - 2] : 0;
        const int need = game->level > 1 ? GameInfo::blitzLevels[game->level - 1] - done : 3;
        s.push_back({"LINES", num(game->linesCleared - done) + " / " + num(need)});
    } else if (gm == SPRINT && game->subMode == 1) {
        s.push_back({"ATTACK", num(game->linesSent)});
    } else if (gm == ZEN && game->subMode != 2) {
        s.push_back({"LINES", num(game->linesCleared)});
        s.push_back({"TOTAL", num(game->linesCleared + savefile->boards.zenLines)});
    } else if (gm == MARATHON && game->subMode == 2) {
        s.push_back({"HEIGHT", num(height)});
    } else if (gm == DIG) {
        s.push_back({"LINES", num(game->garbageCleared)});
    } else if (gm != ZEN && gm != MASTER && gm != DEATH) {
        s.push_back({"LINES", num(game->linesCleared)});
    }

    if (gm == MARATHON || gm == BLITZ || gm == CLASSIC || gm == MASTER || gm == DEATH)
        s.push_back({"LEVEL", num(game->level)});
    if (gm == MASTER || gm == DEATH) s.back().second += " / " + num((game->level / 100 + 1) * 100);
    if (game->trainingMode) s.push_back({"FINESSE", num(game->finesseFaults)});
    if (gm != TRAINING && gm != ZEN) s.push_back({"TIME", timeToString(gameSeconds, false)});
    return s;
}

void drawWell() {
    const int shakeX = push * savefile->settings.shake;
    const int shakeY = shake * savefile->settings.shake / 2;
    const int wx = kWellX + shakeX, wy = kWellY + shakeY;
    const int first = game->lengthY - kRows;

    fill(wx - 3, wy - 3, kColumns * kCell + 6, kRows * kCell + 6, kWell);
    for (int x = 1; x < kColumns; x++) fill(wx + x * kCell, wy, 1, kRows * kCell, kLine);
    for (int y = 1; y < kRows; y++) fill(wx, wy + y * kCell, kColumns * kCell, 1, kLine);

    // Rows above the well peek in from the top edge of the screen.
    for (int i = first - 1; i < game->lengthY; i++) {
        const bool clearing = game->clearLock && game->lineClearArray[i];
        for (int j = 0; j < kColumns; j++) {
            const int b = game->board[i][j];
            if (!b || game->disappearTimers[i][j] == 1) continue;
            const int color = (b - 1) & 0xf;
            const int alpha = clearing ? max(0, 255 - 255 * clearTimer / max(maxClearTimer, 1)) : 255;
            const int x = wx + j * kCell, y = wy + (i - first) * kCell;
            stamp(blocks[0][color > 6 ? kGarbage : color], x, y, kCell, alpha);
        }
        if (clearing)
            fill(wx, wy + (i - first) * kCell, kColumns * kCell, kCell, kValue,
                 max(0, 150 - 150 * clearTimer / max(maxClearTimer, 1)));
    }

    if (savefile->settings.goalLine && goalLineHeight > 0 && goalLineHeight < kRows)
        fill(wx, wy + goalLineHeight * kCell, kColumns * kCell, 1, kValue, 110);

    const int piece = game->activePiece;
    if (game->clearLock || eventPauseTimer || piece < 0 || piece > 6) return;

    const bool showGhost = !(game->gameMode == BlockEngine::CLASSIC ||
                             (game->gameMode == BlockEngine::MASTER && game->level >= 100));
    uint16_t* shape = BlockEngine::getShape(piece, game->pawn.rotation, game->rotationSystem);
    const int ghostY = game->lowest();
    for (int pass = showGhost ? 0 : 1; pass < 2; pass++) {
        for (int i = 0; i < 16; i++) {
            if (!shape[i]) continue;
            const int column = game->pawn.x + i % 4;
            const int row = (pass ? game->pawn.y : ghostY) + i / 4 - first;
            if (row < -1) continue;
            stamp(pass ? blocks[0][piece] : ghosts[piece], wx + column * kCell,
                  wy + row * kCell, kCell);
        }
    }
    delete[] shape;
}

void drawSides() {
    const int gm = game->gameMode;

    if (gm != BlockEngine::CLASSIC) {
        psp::drawText(CAPTION, "HOLD", kLeftX, 6, kLabel);
        preview(game->held, kLeftX + 26, 36, 1, game->rotationSystem, !game->canHold);
    }

    const Stats s = stats();
    int y = 266 - (int)s.size() * 33;
    for (const auto& [label, value] : s) {
        psp::drawText(CAPTION, label, kLeftX, y, kLabel);
        psp::drawText(VALUE, value, kLeftX, y + 11, kValue);
        y += 33;
    }

    int queue = savefile->settings.maxQueue;
    if (gm == BlockEngine::CLASSIC) queue = 1;
    else if (gm == BlockEngine::MASTER || gm == BlockEngine::DEATH) queue = min(queue, 3);
    psp::drawText(CAPTION, "NEXT", kRightX, 6, kLabel);
    int qy = 36;
    for (int i = 0; i < queue && i < game->queue.length; i++) {
        preview(game->queue.array[i], kRightX + 26, qy, i ? 2 : 1, game->rotationSystem, false);
        qy += i ? 25 : 32;
    }

    if (savefile->settings.clearText && gm != BlockEngine::CLASSIC) {
        if (game->comboCounter > 0) {
            psp::drawText(CAPTION, "COMBO", kRightX, 200, kLabel);
            psp::drawText(VALUE, "x" + std::to_string(game->comboCounter), kRightX, 211, kValue);
        }
        if (game->b2bCounter > 0) {
            psp::drawText(CAPTION, "STREAK", kRightX, 233, kLabel);
            psp::drawText(VALUE, "x" + std::to_string(game->b2bCounter), kRightX, 244, kValue);
        }
    }
}

bool covers() {
    return game && scene && dynamic_cast<GameScene*>(scene) && !game->pawn.big &&
           game->gameMode != BlockEngine::BATTLE && !game->zoneTimer &&
           game->lengthX == kColumns;
}

} // namespace

namespace psp {

void fill(int x, int y, int w, int h, Rgb c, int alpha) {
    SDL_SetRenderDrawBlendMode(out, alpha == 255 ? SDL_BLENDMODE_NONE : SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(out, c.r, c.g, c.b, alpha);
    const SDL_Rect rect{x, y, w, h};
    SDL_RenderFillRect(out, &rect);
}

int textWidth(int f, const std::string& s) {
    int w = 0;
    for (unsigned char ch : s)
        if (ch >= 32 && ch < 127) w += kFonts[f]->glyphs[ch - 32].advance;
    return w;
}

void drawText(int f, const std::string& s, int x, int y, Rgb c) {
    SDL_SetTextureColorMod(fonts[f], c.r, c.g, c.b);
    for (unsigned char ch : s) {
        if (ch < 32 || ch >= 127) continue;
        const PspGlyph& g = kFonts[f]->glyphs[ch - 32];
        const SDL_Rect from{g.x, g.y, g.w, kFonts[f]->height};
        const SDL_Rect to{x, y, g.w, kFonts[f]->height};
        SDL_RenderCopy(out, fonts[f], &from, &to);
        x += g.advance;
    }
}

void clear(Rgb c) {
    SDL_SetRenderDrawColor(out, c.r, c.g, c.b, 255);
    SDL_RenderClear(out);
}

void block(int piece, int x, int y, int alpha) { stamp(blocks[0][piece], x, y, kCell, alpha); }

int fontHeight(int font) { return kFonts[font]->height; }

} // namespace psp

bool pspMetrisRender(SDL_Renderer* renderer) {
    const bool wanted = pspGameFrame;
    pspGameFrame = false;
    if (!out) createTextures(renderer);
    if (!wanted || !covers()) return psp::renderMenu();

    psp::clear(kBackground);
    drawWell();
    drawSides();

    int y = 90;
    for (const FloatText& t : floatingList) {
        centered(VALUE, t.text, y - t.timer / 8, kValue);
        y += 20;
    }
    if (pspCountdown) centered(BIG, pspCountdown, 100, kValue);
    if (demo) psp::drawText(CAPTION, "DEMO", 8, 6, kLabel);
    return true;
}
#endif
