#pragma once
// Drawing helpers shared by the in-game view, the menus and the PSP screens.
#include <SDL2/SDL.h>
#include <string>

#include "psp_config.h"

namespace psp {

enum { kCaption, kValue_, kBig, kRow, kFontCount };
enum { kCell = 13 };

void clear(Rgb color);
void fill(int x, int y, int w, int h, Rgb color, int alpha = 255);
// size is 13 (playfield), 10, 8 (previews) or 26 (big mode); piece 7 is garbage.
// Playfield blocks may be one pixel less high than wide (tall > 0 says how high).
void block(int piece, int x, int y, int alpha = 255, int size = kCell, int tall = 0);
void ghostBlock(int piece, int x, int y, int size = kCell, int tall = 0);
// The playfield behind the blocks, in the chosen style.
void field(int x, int y, int w, int h, const Theme& look);
void line(float x1, float y1, float x2, float y2, Rgb color, int alpha);
void glow(int cx, int cy, int size, Rgb color, int alpha); // a soft round light
// The chosen moving background (clears the screen) and what stirs it.
void background(const Theme& look);
void backgroundSparks(); // drawn last, over the playfield
void backgroundPulse(float amount);
void backgroundBurst(int x, int y, int width, int piece);
int textWidth(int font, const std::string& text);
int fontHeight(int font);
void drawText(int font, const std::string& text, int x, int y, Rgb color);
void centredText(int font, const std::string& text, int cx, int y, Rgb color);
// A piece in its spawn orientation, centred on (cx, cy).
void drawPiece(int piece, int cx, int cy, int size, int alpha = 255);

// Draws the menu on screen, if the current screen is one this covers.
bool renderMenu();
// The PSP's own settings and editor screens; false if none is open.
bool renderScreen();

} // namespace psp
