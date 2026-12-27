#pragma once
// Mirrors every piece of text the game draws, so the PSP menus can redraw it
// with a real font. See source/psp_menu.cpp.
#include <cstdint>
#include <string>

void pspTextWord(int tiles, const std::string& text);          // word sprite contents
void pspTextWordSlow(int tiles, bool slow);                    // scrolling description
void pspTextShow(const void* sprite, int tiles);               // word sprite placed
void pspTextTile(int x, int y, uint32_t value);                // text tile layer
void pspTextSmall(const std::string& text, int x, int y, int color); // pixel text
void pspTextClearSmall();
extern int pspNameRow;                                  // letters here sit in fixed slots
void pspTextReset();                                   // a new screen starts

// Set while the pause menu or the results screen runs.
extern int pspOverlayMenu;
struct PspMenuGuard {
    PspMenuGuard() { pspOverlayMenu++; }
    ~PspMenuGuard() { pspOverlayMenu--; }
};
