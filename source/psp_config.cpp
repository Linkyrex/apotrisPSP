#ifdef PSP
#include "psp_config.h"

#include <cstddef>
#include <cstdio>
#include <cstring>
#include <sys/stat.h>

namespace psp {

int lookVersion = 1;

namespace {

constexpr const char* kDirectory = "ms0:/PSP/SAVEDATA/APOTRIS";
constexpr const char* kPath = "ms0:/PSP/SAVEDATA/APOTRIS/psp.cfg";

const Theme kPresets[] = {
    {"Metris", {34, 36, 43}, {62, 66, 82}, {18, 20, 27}, {27, 29, 36},
     {146, 148, 156}, {236, 237, 240}, {181, 125, 255},
     {{79, 209, 232}, {92, 140, 255}, {242, 153, 77}, {242, 201, 77},
      {92, 217, 138}, {181, 125, 255}, {242, 105, 92}}, {128, 132, 146}},
    {"Midnight", {14, 18, 38}, {36, 45, 86}, {6, 9, 22}, {18, 24, 48},
     {128, 142, 190}, {226, 232, 255}, {110, 160, 255},
     {{130, 214, 255}, {112, 128, 255}, {255, 178, 128}, {255, 222, 140},
      {130, 232, 190}, {196, 150, 255}, {255, 130, 160}}, {96, 106, 150}},
    {"Neon", {0, 0, 0}, {40, 40, 40}, {8, 8, 12}, {22, 22, 26},
     {156, 156, 158}, {240, 240, 244}, {200, 40, 255},
     {{0, 255, 255}, {40, 90, 255}, {255, 140, 0}, {255, 245, 0},
      {40, 255, 80}, {200, 40, 255}, {255, 30, 80}}, {110, 110, 130}},
    {"Paper", {238, 234, 224}, {214, 207, 192}, {250, 248, 242}, {228, 223, 212},
     {120, 113, 100}, {44, 40, 34}, {200, 90, 60},
     {{46, 150, 170}, {60, 96, 180}, {214, 122, 50}, {208, 164, 30},
      {70, 150, 90}, {132, 88, 170}, {196, 72, 62}}, {150, 144, 132}},
    {"Sunset", {48, 24, 44}, {96, 44, 70}, {28, 12, 30}, {46, 24, 46},
     {214, 150, 150}, {255, 236, 220}, {255, 138, 90},
     {{120, 200, 200}, {120, 120, 220}, {255, 138, 90}, {255, 200, 90},
      {160, 200, 110}, {210, 110, 180}, {240, 80, 100}}, {140, 100, 120}},
    {"Mono", {24, 24, 26}, {56, 56, 60}, {12, 12, 13}, {26, 26, 28},
     {140, 140, 144}, {240, 240, 242}, {255, 196, 0},
     {{235, 235, 238}, {130, 130, 136}, {190, 190, 195}, {255, 196, 0},
      {210, 210, 214}, {165, 165, 170}, {110, 110, 118}}, {80, 80, 86}},
    // Apotris's own piece colours.
    {"Apotris", {20, 20, 22}, {70, 30, 90}, {10, 10, 12}, {28, 28, 32},
     {170, 150, 190}, {255, 255, 255}, {190, 60, 220},
     {{50, 200, 255}, {50, 70, 237}, {249, 146, 2}, {249, 221, 2},
      {70, 216, 2}, {170, 50, 250}, {211, 0, 0}}, {130, 130, 130}},
};
constexpr int kNeon = 2; // the default
constexpr int kPresetCount = sizeof(kPresets) / sizeof(kPresets[0]);

Config current;
bool loaded = false;
Theme custom;

void defaults() {
    std::memset(&current, 0, sizeof(current));
    std::memcpy(current.magic, "APS3", 4);
    current.theme = kNeon;
    current.grid = 1;
    const Theme& base = kPresets[0];
    Rgb slots[kColourSlots];
    for (int i = 0; i < 7; i++) slots[i] = base.piece[i];
    slots[7] = base.background;
    slots[8] = base.well;
    for (int i = 0; i < kColourSlots; i++) {
        current.colours[i][0] = slots[i].r;
        current.colours[i][1] = slots[i].g;
        current.colours[i][2] = slots[i].b;
    }
    skinFromStyle(current.skin, kStyleGloss);
}

Rgb slot(int i) { return {current.colours[i][0], current.colours[i][1], current.colours[i][2]}; }

Rgb toward(Rgb from, int to, int percent) {
    const auto mix = [&](int v) { return (Uint8)(v + (to - v) * percent / 100); };
    return {mix(from.r), mix(from.g), mix(from.b)};
}

} // namespace

Rgb skinColour(Rgb c, int value) {
    static const int kTo[] = {0, 0, 255, 255, 0, 0};
    static const int kPercent[] = {0, 0, 22, 48, 28, 55};
    if (value < 0 || value > 5) value = 1;
    return toward(c, kTo[value], kPercent[value]);
}

const char* styleName(int style) {
    static const char* const kNames[] = {"Gloss", "Flat",  "Bevel", "Outline",
                                         "Dot",   "Round", "Full",  "Custom"};
    return kNames[style];
}

void skinFromStyle(uint8_t skin[kSkinSize][kSkinSize], int style) {
    for (int y = 0; y < kSkinSize; y++) {
        for (int x = 0; x < kSkinSize; x++) {
            const int last = kSkinSize - 1;
            const bool left = x == 0, right = x == last, top = y == 0, bottom = y == last;
            const bool edge = left || right || top || bottom;
            const bool corner = (left || right) && (top || bottom);
            uint8_t v = 1;
            switch (style) {
            case kStyleFlat:
                break;
            case kStyleBevel:
                if (top || (y == 1 && x < last)) v = 3;
                else if (left || x == 1) v = 2;
                else if (bottom || right) v = 5;
                else if (y == last - 1 || x == last - 1) v = 4;
                break;
            case kStyleOutline:
                v = edge || x == 1 || y == 1 || x == last - 1 || y == last - 1 ? 1 : 0;
                if (corner) v = 0;
                break;
            case kStyleDot: {
                const int dx = 2 * x - last, dy = 2 * y - last;
                v = dx * dx + dy * dy <= 132 ? 1 : 0;
                if (v && x >= 3 && x <= 4 && y >= 2 && y <= 3) v = 3;
                break;
            }
            case kStyleRound: {
                // A square with well rounded corners, lit from above.
                const auto inside = [](int px, int py) {
                    const int dx = (2 * px - 11 < 0 ? 11 - 2 * px : 2 * px - 11) - 5;
                    const int dy = (2 * py - 11 < 0 ? 11 - 2 * py : 2 * py - 11) - 5;
                    const int ox = dx > 0 ? dx : 0, oy = dy > 0 ? dy : 0;
                    return px >= 0 && py >= 0 && px <= 11 && py <= 11 && ox * ox + oy * oy <= 48;
                };
                v = !inside(x, y) ? 0 : !inside(x, y - 1) ? 3 : !inside(x, y + 1) ? 4 : 1;
                break;
            }
            case kStyleFull: // square and edge to edge: no gap between blocks
                v = top || left ? 2 : bottom || right ? 4 : 1;
                break;
            default: // gloss
                if (corner) v = 0;
                else if (top) v = 3;
                else if (y == 1 && !left && !right) v = 2;
                else if (left) v = 2;
                else if (bottom) v = 4;
                else if (right) v = 4;
                break;
            }
            skin[y][x] = v;
        }
    }
}

Config& config() {
    if (loaded) return current;
    loaded = true;
    defaults();
    if (std::FILE* f = std::fopen(kPath, "rb")) {
        Config read;
        std::memset(&read, 0, sizeof(read));
        if (std::fread(&read, 1, sizeof(read), f) >= offsetof(Config, fullSkin) &&
            !std::memcmp(read.magic, "APS", 3)) {
            const int version = read.magic[3] - '0';
            // Metris was the default in version 1; Custom was style 5 before 3.
            if (version == 1 && read.theme == 0) read.theme = kNeon;
            if (version < 3 && read.style == 5) read.style = kStyleCustom;
            read.magic[3] = '3';
            if (version >= 1 && version <= 3 && read.theme < themeCount() &&
                read.style < kStyleCount && read.ghost < kGhostCount &&
                read.menuTheme <= themeCount() && read.background < kBackgroundCount && read.field < kFieldCount)
                current = read;
        }
        std::fclose(f);
    }
    return current;
}

void saveConfig() {
    mkdir(kDirectory, 0777);
    if (std::FILE* f = std::fopen(kPath, "wb")) {
        std::fwrite(&config(), sizeof(Config), 1, f);
        std::fclose(f);
    }
}

int themeCount() { return kPresetCount + 1; }

const Theme& themeAt(int i) {
    if (i < kPresetCount) return kPresets[i];
    // Custom: chosen pieces and backgrounds, text picked to stay readable.
    custom = kPresets[0];
    custom.name = "Custom";
    for (int p = 0; p < 7; p++) custom.piece[p] = slot(p);
    custom.background = slot(7);
    custom.well = slot(8);
    const Rgb bg = custom.background;
    const bool light = bg.r * 3 + bg.g * 6 + bg.b > 1280;
    custom.value = light ? Rgb{30, 30, 34} : Rgb{240, 240, 244};
    custom.label = toward(custom.value, light ? 255 : 0, 35);
    custom.highlight = toward(bg, light ? 0 : 255, 16);
    custom.line = toward(custom.well, light ? 0 : 255, 6);
    custom.accent = custom.piece[5];
    return custom;
}

const Theme& theme() { return themeAt(config().theme); }

int menuThemeCount() { return themeCount() + 1; }

const char* menuThemeName(int i) {
    if (i == 0) return "Same as game";
    return i == themeCount() ? "Custom" : kPresets[i - 1].name;
}

const Theme& menuThemeAt(int i) {
    if (i == 0) return theme();
    if (i < themeCount()) return kPresets[i - 1];
    static Theme own;
    own = theme();
    const auto of = [](int slot) {
        const uint8_t* v = config().menuColours[slot];
        return Rgb{v[0], v[1], v[2]};
    };
    own.background = of(0);
    own.highlight = of(1);
    own.accent = of(2);
    own.value = of(3);
    const Rgb bg = own.background;
    const bool light = bg.r * 3 + bg.g * 6 + bg.b > 1280;
    own.label = toward(own.value, light ? 255 : 0, 35);
    own.well = toward(bg, light ? 255 : 0, 40);
    return own;
}

const Theme& menuTheme() { return menuThemeAt(config().menuTheme); }

} // namespace psp
#endif
