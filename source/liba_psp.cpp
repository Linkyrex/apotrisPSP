#ifdef PSP

#include "psp_config.h"
#include "platform.hpp"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <list>
#include <sys/stat.h>

#include <SDL2/SDL.h>
#include <pspctrl.h>
#include <pspkernel.h>

#include "def.h"
#include "psp_metris.h"
#include "scenario.hpp"
#include "psp_music_table.h"

PSP_MODULE_INFO("Apotris PSP", PSP_MODULE_USER, 1, 0);
PSP_MAIN_THREAD_ATTR(PSP_THREAD_ATTR_USER | PSP_THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(-1024);

namespace {
constexpr int kTargetFps = 60;
constexpr const char* kSaveDirectory = "ms0:/PSP/SAVEDATA/APOTRIS";
constexpr const char* kSavePath = "ms0:/PSP/SAVEDATA/APOTRIS/Apotris.sav";

SDL_Window* window = nullptr;
SDL_Renderer* renderer = nullptr;
SDL_Texture* texture = nullptr;
uint32_t currentKeys = 0;
uint32_t previousKeys = 0;
uint32_t frameStart = 0;
bool running = true;
bool renderEnabled = true;

// UNBOUND is stored as -2, which has almost every bit set: it matches nothing.
static uint32_t buttonsOf(uint32_t key) {
    return key == (uint32_t)UNBOUND ? 0 : key;
}

uint32_t translateButtons(uint32_t buttons) {
    uint32_t result = 0;
    if (buttons & PSP_CTRL_CROSS) result |= KEY_A;
    if (buttons & PSP_CTRL_CIRCLE) result |= KEY_B;
    if (buttons & PSP_CTRL_SQUARE) result |= KEY_SQUARE;
    if (buttons & PSP_CTRL_TRIANGLE) result |= KEY_TRIANGLE;
    if (buttons & PSP_CTRL_LTRIGGER) result |= KEY_L;
    if (buttons & PSP_CTRL_RTRIGGER) result |= KEY_R;
    if (buttons & PSP_CTRL_UP) result |= KEY_UP;
    if (buttons & PSP_CTRL_DOWN) result |= KEY_DOWN;
    if (buttons & PSP_CTRL_LEFT) result |= KEY_LEFT;
    if (buttons & PSP_CTRL_RIGHT) result |= KEY_RIGHT;
    if (buttons & PSP_CTRL_SELECT) result |= KEY_SELECT;
    if (buttons & PSP_CTRL_START) result |= KEY_START;
    return result;
}

int exitCallback(int, int, void*) {
    running = false;
    return 0;
}

int callbackThread(SceSize, void*) {
    const int callback = sceKernelCreateCallback("Apotris exit", exitCallback, nullptr);
    sceKernelRegisterExitCallback(callback);
    sceKernelSleepThreadCB();
    return 0;
}

void installExitCallback() {
    const int thread = sceKernelCreateThread("Apotris callbacks", callbackThread,
                                             0x11, 0x1000, 0, nullptr);
    if (thread >= 0) sceKernelStartThread(thread, 0, nullptr);
}
} // namespace

Songs songs;
int rowStart = 0;
int rowEnd = 180;
float fps = 0.0f;

void windowInit() {
    installExitCallback();
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);

    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) != 0) {
        running = false;
        return;
    }

    window = SDL_CreateWindow("Apotris PSP", SDL_WINDOWPOS_UNDEFINED,
                              SDL_WINDOWPOS_UNDEFINED, 480, 272, SDL_WINDOW_SHOWN);
    renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
    if (!renderer) renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ABGR8888,
                                SDL_TEXTUREACCESS_STREAMING, 480, 320);
    if (!window || !renderer || !texture) running = false;


    pspAudioInit();

    // Song ids index the linked-in module table; the split matches the
    // desktop backend's (menu files first sorted, then the rest).
    songs.menu = PSP_MUSIC_MENU_LIST;
    songs.game = PSP_MUSIC_GAME_LIST;
    frameStart = SDL_GetTicks();
}

void key_poll() {
    previousKeys = currentKeys;
    SceCtrlData pad{};
    sceCtrlPeekBufferPositive(&pad, 1);
    currentKeys = translateButtons(pad.Buttons);
    // The analog stick presses the D-pad directions, unless switched off.
    if (!psp::config().stickOff) {
        if (pad.Lx < 128 - 80) currentKeys |= KEY_LEFT;
        if (pad.Lx > 128 + 80) currentKeys |= KEY_RIGHT;
        if (pad.Ly < 128 - 96) currentKeys |= KEY_UP;
        if (pad.Ly > 128 + 80) currentKeys |= KEY_DOWN;
    }

    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        if (event.type == SDL_QUIT) running = false;
    }
}

// As on the GBA, a mask with several buttons means any of them.
bool pspRestartCombo() {
    if (!key_is_down(KEY_L) || !key_is_down(KEY_R)) return false;
    const int* keys = reinterpret_cast<const int*>(&savefile->settings.keys);
    for (int i = 0; i < 9; i++) {
        const uint32_t mask = buttonsOf(keys[i]);
        if (!(mask & KEY_L) != !(mask & KEY_R)) return false;
    }
    return true;
}

uint32_t key_is_down(uint32_t key) {
    return (currentKeys & buttonsOf(key)) != 0;
}

uint32_t key_hit(uint32_t key) {
    if (key == KEY_FULL) return previousKeys == 0 && currentKeys != 0;
    return (currentKeys & ~previousKeys & buttonsOf(key)) != 0;
}

uint32_t key_released(uint32_t key) {
    if (key == KEY_FULL) return previousKeys != 0 && currentKeys == 0;
    return (previousKeys & ~currentKeys & buttonsOf(key)) != 0;
}

uint32_t key_first() {
    const uint32_t pressed = currentKeys & ~previousKeys;
    if (!pressed) return KEY_FULL - 1;
    for (uint32_t bit = 1; bit; bit <<= 1) {
        if (pressed & bit) return bit;
    }
    return KEY_FULL - 1;
}

uint32_t keys_raw() {
    return currentKeys ? (KEY_FULL ^ currentKeys) : KEY_FULL - 1;
}

void updateWindow(uint8_t*) {
    if (!running || !renderEnabled || !texture || !renderer) return;

    // Everything on screen is drawn for the PSP; Apotris's own GBA-sized
    // picture (the argument) is never shown.
    pspMetrisRender(renderer);
    SDL_RenderPresent(renderer);
}

void refreshWindowSize() {}

bool closed() {
    const uint32_t now = SDL_GetTicks();
    const uint32_t elapsed = now - frameStart;
    const uint32_t frameMs = 1000 / kTargetFps;
    if (elapsed < frameMs) SDL_Delay(frameMs - elapsed);
    const uint32_t end = SDL_GetTicks();
    const uint32_t actual = end - frameStart;
    fps = actual ? 1000.0f / actual : 60.0f;
    frameStart = end;
    return running;
}

void toggleRendering(bool enabled) { renderEnabled = enabled; }
void initRumble() {}
void rumbleStart(int) {}
void rumbleStop() {}
void rumbleOutput(uint16_t) {}

std::string getSongName(int song) {
    static const char* const names[] = PSP_MUSIC_NAMES;
    if (song < 0 || song >= PSP_MUSIC_COUNT) return "Unknown";
    return names[song];
}

void loadSavefile() {
    if (!savefile) savefile = new Save();
    std::ifstream input(kSavePath, std::ios::binary | std::ios::in);
    if (input) input.read(reinterpret_cast<char*>(savefile), sizeof(Save));

    // One-time changes to older saves, to today's defaults where the player had
    // the old ones. Rebinding afterwards sticks.
    if (psp::config().buttonsAdded < 3) {
        GameKeys& k = savefile->settings.keys;
        int* all = reinterpret_cast<int*>(&k);
        const auto bound = [all] {
            uint32_t mask = 0;
            for (int i = 0; i < 9; i++) mask |= buttonsOf(all[i]);
            return mask;
        };
        // Square and Triangle turn left; Cross and Circle turn right.
        const uint32_t ccw = buttonsOf(k.rotateCCW);
        if (ccw == KEY_B || ccw == (KEY_B | KEY_SQUARE) || ccw == KEY_SQUARE) {
            k.rotateCCW = KEY_SQUARE;
            if (!(bound() & KEY_TRIANGLE)) k.rotateCCW |= KEY_TRIANGLE;
        }
        if (k.rotateCW == KEY_A && !(bound() & KEY_B)) k.rotateCW |= KEY_B;
        if (k.hold == KEY_R && !(bound() & KEY_L)) k.hold |= KEY_L;
        savefile->settings.abHold = false;
        psp::config().buttonsAdded = 3;
        psp::saveConfig();
    }
}

void saveSavefile() {
    if (scenarioSuppressSave()) return;

    mkdir(kSaveDirectory, 0777);
    std::ofstream output(kSavePath, std::ios::binary | std::ios::out | std::ios::trunc);
    if (!output || !savefile) return;

    constexpr int saveSize = 1 << 15;
    char buffer[saveSize];
    std::memset(buffer, 0, sizeof(buffer));
    std::memcpy(buffer, savefile, std::min(sizeof(buffer), sizeof(Save)));
    output.write(buffer, sizeof(buffer));
}

void quit() {
    pspAudioShutdown();
    running = false;
}

std::map<int, std::string> keyToString = {
    {KEY_A, "Cross"}, {KEY_B, "Circle"}, {KEY_L, "L"},
    {KEY_R, "R"}, {KEY_SELECT, "Select"}, {KEY_START, "Start"},
    {KEY_LEFT, "Left"}, {KEY_UP, "Up"}, {KEY_RIGHT, "Right"},
    {KEY_DOWN, "Down"}, {KEY_SQUARE, "Square"}, {KEY_TRIANGLE, "Triangle"},
};

#endif
