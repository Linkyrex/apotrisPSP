#pragma once
// The PSP look: themes, block styles and the two editors' data. Kept in its own
// file so Apotris's save format is left alone.
#include <SDL2/SDL.h>
#include <cstdint>

namespace psp {

struct Rgb { Uint8 r, g, b; };

struct Theme {
    const char* name;
    Rgb background, highlight, well, line, label, value, accent;
    Rgb piece[7]; // I J L O S T Z
    Rgb garbage;
};

constexpr int kSkinSize = 12;
enum { kBackgroundStars, kBackgroundBokeh, kBackgroundWaves, kBackgroundHorizon,
       kBackgroundBlocks, kBackgroundPlain, kBackgroundCount };
enum { kFieldSolid, kFieldGlass, kField3D, kFieldNeon, kFieldOpen, kFieldCount };
enum { kColourSlots = 9 };      // seven pieces, background, playfield
enum { kMenuSlots = 4 };        // menu background, bar, accent, text
enum { kStyleGloss, kStyleFlat, kStyleBevel, kStyleOutline, kStyleDot,
       kStyleRound, kStyleFull, kStyleCustom, kStyleCount };
enum { kGhostOutline, kGhostShade, kGhostOff, kGhostCount };

struct Config {
    char magic[4];
    uint8_t theme, style, ghost, grid;
    uint8_t ownColours, ownSkin; // the player has made these
    uint8_t buttonsAdded;        // Square and L were added to an older save once
    uint8_t colours[kColourSlots][3];
    uint8_t skin[kSkinSize][kSkinSize]; // 0 empty, 1 base, 2 light, 3 shine, 4 dark, 5 edge
    // Added later: a shorter, older file leaves these zero.
    uint8_t fullSkin;    // the own skin is edge to edge, like Full
    uint8_t handPainted; // it has been painted on since it was copied
    uint8_t menuTheme;   // 0 as the game, then the presets, then own colours
    uint8_t ownMenu;     // the player has made own menu colours
    uint8_t menuColours[kMenuSlots][3];
    uint8_t background;  // what moves behind the game and the menus
    uint8_t stickOff;    // the analog stick is ignored
    uint8_t dropPulse;   // the background also answers to hard drops
    uint8_t field;       // how the playfield is drawn
};

Config& config();
void saveConfig();

int themeCount();             // presets plus "Custom", which is last
const Theme& theme();         // the chosen one
const Theme& themeAt(int i);
// Menus, settings and editors can have their own.
int menuThemeCount();
const char* menuThemeName(int i);
const Theme& menuThemeAt(int i);
const Theme& menuTheme();
const char* backgroundName(int i);
extern int lookVersion;       // bumped when textures must be rebuilt
inline void lookChanged() { lookVersion++; }

// The colour a skin value takes on a piece of the given colour.
Rgb skinColour(Rgb base, int value);

// Fills a skin with one of the built-in styles, as a starting point.
const char* styleName(int style);
void skinFromStyle(uint8_t skin[kSkinSize][kSkinSize], int style);

} // namespace psp
