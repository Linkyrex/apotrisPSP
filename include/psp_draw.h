#pragma once
// Drawing helpers shared by the in-game view and the menus.
#include <SDL2/SDL.h>
#include <string>

namespace psp {

struct Rgb { Uint8 r, g, b; };
constexpr Rgb kBackground{34, 36, 43};
constexpr Rgb kLabel{146, 148, 156}, kValue{236, 237, 240};
enum { kCaption, kValue_, kBig, kRow, kFontCount };

void clear(Rgb color);
void fill(int x, int y, int w, int h, Rgb color, int alpha = 255);
void block(int piece, int x, int y, int alpha);
int textWidth(int font, const std::string& text);
int fontHeight(int font);
void drawText(int font, const std::string& text, int x, int y, Rgb color);

// Draws the menu on screen, if the current screen is one this covers.
bool renderMenu();

} // namespace psp
