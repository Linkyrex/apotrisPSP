#ifdef PSP
// Draws the running game at the PSP's own resolution instead of scaling the
// GBA picture: dark well, rounded glossy blocks, HOLD / stats left, NEXT right.

#include <SDL2/SDL.h>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

#include "blockEngine.hpp"
#include "def.h"
#include "platform.hpp"
#include "psp_config.h"
#include "psp_draw.h"
#include "psp_font.h"
#include "psp_metris.h"
#include "sceneGameplay.hpp"

bool pspGameFrame = false;
const char* pspCountdown = nullptr;

extern bool demo;
extern float fps;
extern int goalLineHeight;
extern int clearTimer;
extern int maxClearTimer;
extern int eventPauseTimer;
extern std::list<FloatText> floatingList;


using psp::block;
using psp::centredText;
using psp::drawPiece;
using psp::drawText;
using psp::fill;
using psp::kCaption;
using psp::kCell;
using psp::Rgb;
using psp::theme;

namespace {

constexpr int kRows = 20;
// The field fills the screen from top to bottom: 20 rows of 13.6 pixels.
constexpr int kWide = 14;
constexpr int kWellWidth = 10 * kWide;
constexpr int kWellHeight = 272;
constexpr int kWellX = (480 - kWellWidth) / 2;
constexpr int kLeftX = 66, kRightX = 336;

// Top of a visible row; rows are 13 or 14 pixels, big mode's 27 or 28.
int rowY(int row, int rows) {
    const int y = row * kWellHeight;
    return y >= 0 ? y / rows : -((-y + rows - 1) / rows);
}

SDL_Renderer* out = nullptr;
// Every shape a block is drawn at, so none is ever scaled.
struct Shape { int w, h; };
constexpr Shape kShapes[] = {{kCell, kCell}, {10, 10}, {8, 8}, {14, 14},
                             {14, 13}, {28, 28}, {28, 27}};
constexpr int kSizes = sizeof(kShapes) / sizeof(kShapes[0]);
SDL_Texture* blocks[kSizes][8];
SDL_Texture* ghosts[kSizes][8];
int textureVersion = 0;
SDL_Texture* fonts[psp::kFontCount];
SDL_Texture* light = nullptr; // soft disc for glows
const PspFont* const kFonts[psp::kFontCount] = {&pspCaptionFont, &pspValueFont,
                                                &pspBigFont, &pspRowFont};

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

// A 12x12 skin painted in one colour, stretched to the block size without any
// smoothing. The last row and column of a block are the gap.
SDL_Texture* makeBlock(Shape size, Rgb c, const uint8_t skin[psp::kSkinSize][psp::kSkinSize],
                       bool gap) {
    std::vector<Uint32> px(size.w * size.h, 0);
    const int w = size.w - gap, h = size.h - gap;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            const int v = skin[y * psp::kSkinSize / h][x * psp::kSkinSize / w];
            if (!v) continue;
            const Rgb p = psp::skinColour(c, v);
            px[y * size.w + x] = abgr(p.r, p.g, p.b, 255);
        }
    }
    return makeTexture(size.w, size.h, px);
}

SDL_Texture* makeGhost(Shape size, Rgb c, bool shade) {
    std::vector<Uint32> px(size.w * size.h, 0);
    const int w = size.w - 1, h = size.h - 1;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            const bool edge = !x || !y || x == w - 1 || y == h - 1;
            const bool corner = (!x || x == w - 1) && (!y || y == h - 1);
            if (corner) continue;
            const int alpha = shade ? (edge ? 110 : 70) : (edge ? 180 : 0);
            px[y * size.w + x] = abgr(c.r, c.g, c.b, alpha);
        }
    }
    return makeTexture(size.w, size.h, px);
}

void createTextures() {
    const psp::Config& config = psp::config();
    uint8_t skin[psp::kSkinSize][psp::kSkinSize];
    if (config.style == psp::kStyleCustom)
        std::memcpy(skin, config.skin, sizeof(skin));
    else
        psp::skinFromStyle(skin, config.style);
    for (int i = 0; i < 8; i++) {
        const Rgb c = i < 7 ? theme().piece[i] : theme().garbage;
        for (int k = 0; k < kSizes; k++) {
            if (blocks[k][i]) SDL_DestroyTexture(blocks[k][i]);
            blocks[k][i] = makeBlock(kShapes[k], c, skin, config.style != psp::kStyleFull &&
                                     !(config.style == psp::kStyleCustom && config.fullSkin));
            if (ghosts[k][i]) SDL_DestroyTexture(ghosts[k][i]);
            ghosts[k][i] = makeGhost(kShapes[k], c, config.ghost == psp::kGhostShade);
        }
    }
    textureVersion = psp::lookVersion;
}

void prepare(SDL_Renderer* renderer) {
    if (!out) {
        out = renderer;
        for (int f = 0; f < psp::kFontCount; f++) {
            const PspFont& font = *kFonts[f];
            std::vector<Uint32> px(512 * font.atlasHeight);
            for (size_t i = 0; i < px.size(); i++) px[i] = abgr(255, 255, 255, font.alpha[i]);
            fonts[f] = makeTexture(512, font.atlasHeight, px);
        }
        std::vector<Uint32> disc(64 * 64);
        for (int y = 0; y < 64; y++) {
            for (int x = 0; x < 64; x++) {
                const float dx = (x - 31.5f) / 32, dy = (y - 31.5f) / 32;
                const float away = dx * dx + dy * dy;
                const int a = away >= 1 ? 0 : (int)(255 * (1 - away) * (1 - away));
                disc[y * 64 + x] = abgr(255, 255, 255, a);
            }
        }
        light = makeTexture(64, 64, disc);
        SDL_SetTextureScaleMode(light, SDL_ScaleModeLinear);
    }
    if (textureVersion != psp::lookVersion) createTextures();
}

void stamp(SDL_Texture* t, int x, int y, int w, int h, int alpha = 255) {
    SDL_SetTextureAlphaMod(t, alpha);
    const SDL_Rect to{x, y, w, h};
    SDL_RenderCopy(out, t, nullptr, &to);
}

int shapeIndex(int w, int h) {
    for (int k = 0; k < kSizes; k++)
        if (kShapes[k].w == w && kShapes[k].h == h) return k;
    return 0;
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
    const psp::Theme& look = theme();
    const bool big = game->pawn.big;
    const int cell = big ? 2 * kWide : kWide;
    const int columns = game->lengthX;
    const int first = game->boardOffset;
    const int rows = game->lengthY - first;
    const int wx = kWellX + push * savefile->settings.shake;
    const int wy = shake * savefile->settings.shake / 2;

    psp::field(wx, wy, kWellWidth, kWellHeight, look);
    const auto top = [&](int row) { return wy + rowY(row, rows); };
    const auto tall = [&](int row) { return rowY(row + 1, rows) - rowY(row, rows); };
    if (psp::config().grid) {
        for (int x = 1; x < columns; x++) fill(wx + x * cell, wy, 1, kWellHeight, look.line);
        for (int y = 1; y < rows; y++) fill(wx, top(y), kWellWidth, 1, look.line);
    }

    // Rows above the well peek in from the top edge of the screen.
    for (int i = first - 1; i < game->lengthY; i++) {
        const bool clearing = game->clearLock && game->lineClearArray[i];
        for (int j = 0; j < columns; j++) {
            const int b = game->board[i][j];
            if (!b || game->disappearTimers[i][j] == 1) continue;
            const int color = (b - 1) & 0xf;
            const int alpha = clearing ? max(0, 255 - 255 * clearTimer / max(maxClearTimer, 1)) : 255;
            block(color > 6 ? 7 : color, wx + j * cell, top(i - first), alpha, cell, tall(i - first));
        }
        if (clearing)
            fill(wx, top(i - first), kWellWidth, tall(i - first), look.value,
                 max(0, 150 - 150 * clearTimer / max(maxClearTimer, 1)));
    }

    if (savefile->settings.goalLine && goalLineHeight > 0 && goalLineHeight < kRows)
        fill(wx, wy + rowY(goalLineHeight, kRows), kWellWidth, 1, look.value, 110);

    // Where the next piece will appear, once the stack gets close.
    if (savefile->settings.showSpawn && game->lengthY - game->stackHeight >= 17 / (1 + big)) {
        const auto [sx, sy] = game->getSpawnPosition();
        uint16_t* next = BlockEngine::getShape(game->queue.front(), 0, game->rotationSystem);
        for (int i = 0; i < 16; i++) {
            const int row = sy + i / 4 - first;
            if (next[i] && row >= 0)
                fill(wx + (sx + i % 4) * cell + 4, top(row) + 4, cell - 9, tall(row) - 9,
                     look.value, 90);
        }
        delete[] next;
    }

    const int piece = game->activePiece;
    if (game->clearLock || eventPauseTimer || piece < 0 || piece > 6) return;

    const bool showGhost = psp::config().ghost != psp::kGhostOff &&
                           game->gameMode != BlockEngine::CLASSIC &&
                           !(game->gameMode == BlockEngine::MASTER && game->level >= 100);
    // "Smooth falling": slide between rows while gravity moves the piece.
    int slide = 0;
    if (savefile->settings.smoothGravity && game->lockTimer == game->maxLockTimer &&
        game->speed > 0)
        slide = (int)((game->speedCounter - (int)game->speedCounter) * cell * 68 / 70);
    uint16_t* shape = BlockEngine::getShape(piece, game->pawn.rotation, game->rotationSystem);
    const int ghostY = game->lowest();
    for (int pass = showGhost ? 0 : 1; pass < 2; pass++) {
        for (int i = 0; i < 16; i++) {
            if (!shape[i]) continue;
            const int column = game->pawn.x + i % 4;
            const int row = (pass ? game->pawn.y : ghostY) + i / 4 - first;
            if (row < -1) continue;
            const int x = wx + column * cell, y = top(row);
            if (pass)
                block(piece, x, y + slide, 255, cell, tall(row));
            else
                psp::ghostBlock(piece, x, y, cell, tall(row));
        }
    }
    delete[] shape;
}

// The background answers to cleared lines, and to hard drops only if asked to.
void react() {
    static bool wasClearing = false;
    const bool clearing = game->clearLock;
    if (clearing && !wasClearing) {
        const int rows = game->lengthY - game->boardOffset;
        int lines = 0;
        for (int i = game->boardOffset; i < game->lengthY; i++) {
            if (!game->lineClearArray[i]) continue;
            lines++;
            const int b = game->board[i][0];
            psp::backgroundBurst(kWellX, rowY(i - game->boardOffset, rows) + 7,
                                 kWellWidth, b ? (b - 1) & 0xf : -1);
        }
        if (lines) psp::backgroundPulse(0.4f + lines * 0.2f);
    }
    if (psp::config().dropPulse && key_hit(savefile->settings.keys.hardDrop))
        psp::backgroundPulse(0.6f);
    wasClearing = clearing;
}

void meter(int x, int value, int full, Rgb color) {
    const int height = kWellHeight - 8;
    const int filled = max(0, min(value, full)) * height / max(full, 1);
    fill(x, 4, 6, height, theme().well);
    fill(x, 4 + height - filled, 6, filled, color);
}

// The opponent in CPU Battle, small, beside the queue.
void drawOpponent() {
    if (!botGame) return;
    constexpr int cell = 6, x0 = 402, y0 = 76;
    fill(x0 - 2, y0 - 2, 10 * cell + 4, kRows * cell + 4, theme().well);
    for (int i = 0; i < kRows; i++) {
        for (int j = 0; j < 10; j++) {
            const int b = botGame->board[botGame->boardOffset + i][j];
            if (!b) continue;
            const int color = (b - 1) & 0xf;
            fill(x0 + j * cell, y0 + i * cell, cell - 1, cell - 1,
                 color > 6 ? theme().garbage : theme().piece[color]);
        }
    }
    drawText(kCaption, "CPU", x0, y0 - 18, theme().label);
}

void drawSides() {
    const psp::Theme& look = theme();
    const int gm = game->gameMode;
    const bool zoneMode = (gm == BlockEngine::MARATHON || gm == BlockEngine::ZEN) &&
                          game->subMode == 1;

    if (gm != BlockEngine::CLASSIC && !game->zoneTimer) {
        drawText(kCaption, "HOLD", kLeftX, 6, look.label);
        if (game->held >= 0)
            drawPiece(game->canHold ? game->held : 7 + game->held, kLeftX + 26, 36, 10,
                      game->canHold ? 255 : 110);
    }

    const Stats s = stats();
    int y = 266 - (int)s.size() * 33;
    for (const auto& [label, value] : s) {
        drawText(kCaption, label, kLeftX, y, look.label);
        drawText(psp::kValue_, value, kLeftX, y + 11, look.value);
        y += 33;
    }

    if (!game->zoneTimer) {
        int queue = savefile->settings.maxQueue;
        if (gm == BlockEngine::CLASSIC) queue = 1;
        else if (gm == BlockEngine::MASTER || gm == BlockEngine::DEATH) queue = min(queue, 3);
        drawText(kCaption, "NEXT", kRightX, 6, look.label);
        int qy = 36;
        for (int i = 0; i < queue && i < game->queue.length; i++) {
            drawPiece(game->queue.array[i], kRightX + 26, qy, i ? 8 : 10);
            qy += i ? 25 : 32;
        }
    }

    if (savefile->settings.clearText && gm != BlockEngine::CLASSIC) {
        if (game->comboCounter > 0) {
            drawText(kCaption, "COMBO", kRightX, 200, look.label);
            drawText(psp::kValue_, "x" + std::to_string(game->comboCounter), kRightX, 211, look.value);
        }
        if (game->b2bCounter > 0) {
            drawText(kCaption, "STREAK", kRightX, 233, look.label);
            drawText(psp::kValue_, "x" + std::to_string(game->b2bCounter), kRightX, 244, look.value);
        }
    }

    if (zoneMode) {
        meter(kWellX - 24, game->zoneTimer ? game->zoneTimer : game->zoneCharge,
              game->zoneTimer ? 1200 : 32, look.accent);
        if (game->zoneTimer) {
            centredText(psp::kValue_, "ZONE", kLeftX + 26, 30, look.accent);
            if (game->zonedLines)
                centredText(psp::kBig, std::to_string(game->zonedLines), 240, 60, look.value);
        }
    }
    if (gm == BlockEngine::BATTLE) {
        meter(kWellX - 24, game->getIncomingGarbage(), kRows, look.piece[6]);
        drawOpponent();
    }
}

bool inGame() {
    return game && scene && dynamic_cast<GameScene*>(scene);
}

} // namespace

namespace psp {

void clear(Rgb c) {
    SDL_SetRenderDrawColor(out, c.r, c.g, c.b, 255);
    SDL_RenderClear(out);
}

void fill(int x, int y, int w, int h, Rgb c, int alpha) {
    SDL_SetRenderDrawBlendMode(out, alpha == 255 ? SDL_BLENDMODE_NONE : SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(out, c.r, c.g, c.b, alpha);
    const SDL_Rect rect{x, y, w, h};
    SDL_RenderFillRect(out, &rect);
}

void line(float x1, float y1, float x2, float y2, Rgb c, int alpha) {
    SDL_SetRenderDrawBlendMode(out, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(out, c.r, c.g, c.b, alpha);
    SDL_RenderDrawLine(out, (int)x1, (int)y1, (int)x2, (int)y2);
}

void glow(int cx, int cy, int size, Rgb c, int alpha) {
    SDL_SetTextureColorMod(light, c.r, c.g, c.b);
    SDL_SetTextureAlphaMod(light, alpha);
    const SDL_Rect to{cx - size / 2, cy - size / 2, size, size};
    SDL_RenderCopy(out, light, nullptr, &to);
}

void block(int piece, int x, int y, int alpha, int size, int tall) {
    const int h = tall ? tall : size;
    stamp(blocks[shapeIndex(size, h)][piece], x, y, size, h, alpha);
}

void ghostBlock(int piece, int x, int y, int size, int tall) {
    const int h = tall ? tall : size;
    stamp(ghosts[shapeIndex(size, h)][piece], x, y, size, h);
}

void field(int x, int y, int w, int h, const Theme& look) {
    const int style = config().field;
    if (style == kFieldSolid) {
        fill(x - 3, y - 3, w + 6, h + 6, look.well);
        return;
    }
    if (style != kFieldOpen) fill(x, y, w, h, look.well, style == kFieldGlass ? 165 : 150);
    if (style == kFieldGlass) { // a sheet of glass: thin bright rim, lit on top
        fill(x - 1, y, 1, h, look.value, 70);
        fill(x + w, y, 1, h, look.value, 70);
        for (int i = 0; i < 24; i++) fill(x, y + i, w, 1, look.value, 24 - i);
    } else if (style == kField3D) { // side walls running back towards the player
        constexpr int kDepth = 14;
        for (int d = 0; d < kDepth; d++) {
            const int alpha = 130 - d * 8;
            fill(x - 1 - d, y + d, 1, h - 2 * d, look.accent, alpha);
            fill(x + w + d, y + d, 1, h - 2 * d, look.accent, alpha);
        }
        for (const int side : {x - 1, x + w}) {
            const int dir = side < x ? -1 : 1;
            line(side, y, side + dir * (kDepth - 1), y + kDepth - 1, look.value, 110);
            line(side, y + h - 1, side + dir * (kDepth - 1), y + h - kDepth, look.value, 110);
            fill(side, y, 1, h, look.value, 110);
        }
    } else if (style == kFieldNeon) { // a glowing tube round the field
        static const int kGlow[] = {255, 150, 90, 55, 32, 18, 9};
        for (int d = 0; d < 7; d++) {
            fill(x - 1 - d, y, 1, h, look.accent, kGlow[d]);
            fill(x + w + d, y, 1, h, look.accent, kGlow[d]);
        }
        fill(x, y + h - 1, w, 1, look.accent, 200);
    } else { // open: only the two edges
        fill(x - 1, y, 1, h, look.label, 120);
        fill(x + w, y, 1, h, look.label, 120);
    }
}

int textWidth(int f, const std::string& s) {
    int w = 0;
    for (unsigned char ch : s)
        if (ch >= 32 && ch < 127) w += kFonts[f]->glyphs[ch - 32].advance;
    return w;
}

int fontHeight(int font) { return kFonts[font]->height; }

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

void centredText(int font, const std::string& s, int cx, int y, Rgb c) {
    drawText(font, s, cx - textWidth(font, s) / 2, y, c);
}

// piece 7 + n draws piece n in the garbage colour (a used-up hold).
void drawPiece(int piece, int cx, int cy, int size, int alpha) {
    if (piece < 0) return;
    const bool grey = piece > 6;
    if (grey) piece -= 7;
    if (piece > 6) return;
    uint16_t* shape = BlockEngine::getShape(piece, 0, savefile->settings.rotationSystem);
    int x0 = 4, x1 = -1, y0 = 4, y1 = -1;
    for (int i = 0; i < 16; i++) {
        if (!shape[i]) continue;
        x0 = min(x0, i % 4), x1 = max(x1, i % 4);
        y0 = min(y0, i / 4), y1 = max(y1, i / 4);
    }
    const int ox = cx - (x1 - x0 + 1) * size / 2 - x0 * size;
    const int oy = cy - (y1 - y0 + 1) * size / 2 - y0 * size;
    for (int i = 0; i < 16; i++)
        if (shape[i])
            block(grey ? 7 : piece, ox + i % 4 * size, oy + i / 4 * size, alpha, size);
    delete[] shape;
}

} // namespace psp

void pspMetrisRender(SDL_Renderer* renderer) {
    const bool wanted = pspGameFrame;
    pspGameFrame = false;
    prepare(renderer);
    if (psp::renderScreen()) return;
    // Between states (start, restart, pause, game over) the game stays up, and
    // with nothing to show the screen is plain: never the GBA picture.
    if (!(wanted && inGame()) && psp::renderMenu()) return;

    if (!inGame()) {
        psp::clear(theme().background);
        return;
    }
    react();
    psp::background(theme());
    drawWell();
    drawSides();
    psp::backgroundSparks();

    int y = 90;
    for (const FloatText& t : floatingList) {
        centredText(psp::kValue_, t.text, 240, y - t.timer / 8, theme().value);
        y += 20;
    }
    if (pspCountdown) centredText(psp::kBig, pspCountdown, 240, 100, theme().value);
    if (demo) drawText(kCaption, "DEMO", 8, 254, theme().label);
    if (handlingTest) drawText(kCaption, "START: back", 8, 254, theme().label);
    if (savefile->settings.showFPS)
        drawText(kCaption, "FPS " + std::to_string((int)(fps + 0.5f)), 438, 6, theme().label);
}
#endif
