#ifdef PSP
// Settings and editors made for the PSP. The settings rows drive Apotris's own
// option objects, so what a setting does is unchanged; only the screen, the
// wording and the explanations are new.

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "blockEngine.hpp"
#include "def.h"
#include "platform.hpp"
#include "psp_draw.h"
#include "psp_ui.h"
#include "sceneAudio.hpp"
#include "sceneControls.hpp"
#include "sceneGameplay.hpp"
#include "sceneGraphics.hpp"
#include "sceneHandling.hpp"
#include "sceneModes.hpp"
#include "sceneWindow.hpp"

using psp::kCaption;
using psp::kRow;
using psp::menuTheme;
using psp::theme;

void PspScreen::init() {
    clearSprites(128);
    showSprites(128);
    clearText();
}

void PspScreen::update() {
    canDraw = true;
    key_poll();
    control();
}

bool PspScreen::control() {
    int direction = 0;
    for (int key : {KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT})
        if (key_is_down(key)) direction |= key;
    held = direction ? held + 1 : 0;
    const bool repeat = held > 16 && held % 4 == 0;
    up = key_hit(KEY_UP) || (repeat && (direction & KEY_UP));
    down = key_hit(KEY_DOWN) || (repeat && (direction & KEY_DOWN));
    left = key_hit(KEY_LEFT) || (repeat && (direction & KEY_LEFT));
    right = key_hit(KEY_RIGHT) || (repeat && (direction & KEY_RIGHT));
    input();
    return false;
}

std::function<Scene*()> PspScreen::previousScene() {
    return [] { return new MainMenuScene(); };
}

namespace {

void header(const std::string& title) {
    psp::clear(menuTheme().background);
    psp::drawText(psp::kValue_, title, 16, 4, menuTheme().value);
}

void footer(const std::string& hint) {
    psp::centredText(kCaption, hint, 240, 255, menuTheme().label);
}

// The playfield corner shown next to the look settings and in the editors.
void preview(int x, int y) {
    static const char* const kRows[] = {"........", "........", "...5....", "..555...",
                                        "........", "........", "...g....", "..ggg...",
                                        "66...3..", "066..333", "04400011", "44220001"};
    psp::field(x, y, 8 * 13, 12 * 13, theme());
    if (psp::config().grid) {
        for (int i = 1; i < 8; i++) psp::fill(x + i * 13, y, 1, 12 * 13, theme().line);
        for (int i = 1; i < 12; i++) psp::fill(x, y + i * 13, 8 * 13, 1, theme().line);
    }
    for (int row = 0; row < 12; row++) {
        for (int col = 0; col < 8; col++) {
            const char c = kRows[row][col];
            if (c >= '0' && c <= '6')
                psp::block(c - '0', x + col * 13, y + row * 13);
            else if (c == 'g' && psp::config().ghost != psp::kGhostOff)
                psp::ghostBlock(5, x + col * 13, y + row * 13);
        }
    }
}

// "V.FAST" -> "Very fast", "ON" -> "On".
std::string pretty(std::string s) {
    static const std::pair<const char*, const char*> kNames[] = {
        {"V.FAST", "Very fast"}, {"FAST", "Fast"},     {"MID", "Medium"},
        {"SLOW", "Slow"},        {"INSTANT", "Instant"}, {"ON", "On"},
        {"OFF", "Off"},          {"SOFT", "Soft"},     {"STRICT", "Strict"},
        {"TYPE A", "Type A"},    {"TYPE B", "Type B"}, {"DOTTED", "Dotted"},
        {"SOLID", "Solid"},      {"RANDOM", "Random"}, {"7-BAG", "7-bag"}, {"35-BAG", "35-bag"}, {"LOOP", "Repeat one"},
        {"CYCLE", "In order"},   {"SHUFFLE", "Shuffle"}, {"INITIAL", "First step"},
        {"ALL", "Every step"},   {"HOLD", "Hold button"}, {"PRESS", "One press"},
        {"_", ""}};
    for (const auto& [from, to] : kNames)
        if (s == from) return to;
    if (!s.empty() && s.back() == 'f') s = s.substr(0, s.size() - 1) + " frames";
    return s;
}

struct Row {
    std::string label, help;
    std::function<std::string()> value;
    std::function<void(int)> change; // left / right
    std::function<void()> activate;  // cross
};

Row element(const char* label, const char* help, Element* e) {
    std::shared_ptr<Element> owned(e);
    return {label, help, [owned] { return pretty(owned->getCurrentOption()); },
            [owned](int dir) { owned->action(dir); }, [owned] { owned->action(1); }};
}

Row button(const char* label, const char* help, std::function<void()> run) {
    return {label, help, [] { return std::string(">"); }, nullptr, std::move(run)};
}

// A setting kept in the PSP's own file.
Row look(const char* label, const char* help, uint8_t& value, int count,
         std::function<std::string(int)> name) {
    const auto step = [&value, count](int dir) {
        value = (value + dir + count) % count;
        psp::lookChanged();
        sfx(SFX_MENUMOVE);
    };
    return {label, help, [&value, name] { return name(value); }, step, [step] { step(1); }};
}

enum { kGame, kHandling, kLook, kSound, kControls, kTabs };
const char* const kTabNames[kTabs] = {"Game", "Handling", "Look", "Sound", "Controls"};

struct Action { const char* label; const char* help; };
const Action kActions[] = {
    {"Move left", "Shift the piece one column left."},
    {"Move right", "Shift the piece one column right."},
    {"Turn left", "Rotate counter-clockwise."},
    {"Turn right", "Rotate clockwise."},
    {"Turn 180", "Flip the piece upside down in one press."},
    {"Soft drop", "Fall faster while held."},
    {"Hard drop", "Drop to the bottom at once."},
    {"Hold", "Put the piece aside and take the stored one."},
    {"Zone", "Start Zone, in Marathon and Zen with type Zone."}};

constexpr int kActionCount = sizeof(kActions) / sizeof(kActions[0]);

std::string buttonNames(int mask) {
    if (mask == 0 || mask == UNBOUND) return "-";
    std::string out;
    for (const auto& [bit, name] : keyToString)
        if (mask & bit) out += (out.empty() ? "" : " / ") + name;
    return out.empty() ? "-" : out;
}

class SettingsScreen : public PspScreen {
public:
    explicit SettingsScreen(int tab) : tab(tab) {}

    void init() override {
        PspScreen::init();
        menuKeys = savefile->settings.menuKeys;
        build();
    }

    std::function<Scene*()> previousScene() override {
        return [] { return new MainMenuScene(); };
    }

    void render() override;

protected:
    void input() override;

private:
    int tab;
    int selection = 0;
    int first = 0;
    int waiting = -1;    // action waiting for a new button
    bool adding = false; // as well as the ones it has
    bool armed = false;  // every button released since then
    std::vector<Row> rows;

    void build();
    void leave() {
        saveSavefile();
        psp::saveConfig();
    }
    void open(std::function<Scene*()> next) {
        leave();
        sfx(SFX_MENUCONFIRM);
        changeScene(next, Transitions::FADE);
    }
};

void SettingsScreen::build() {
    psp::Config& c = psp::config();
    rows.clear();
    switch (tab) {
    case kGame:
        rows = {
            element("Next pieces shown", "How many upcoming pieces are listed.", new PreviewsElement()),
            element("Rotation rules", "How pieces turn and kick off walls. SRS is the modern standard.", new RotationSystemElement()),
            element("Piece order", "7-bag deals all seven before repeating. Random has no such promise.", new RandomizerElement()),
            element("Big mode", "A 5 by 10 field with blocks twice the size.", new BigModeElement()),
            element("Goal line", "Marks where you finish in modes with a line goal.", new GoalLineElement()),
            element("Countdown after pause", "Count down before the game resumes.", new PauseCountdownElement()),
            element("Skip countdown by turning", "A rotate button ends the countdown early.", new InterruptCountdownElement()),
            element("Reset game rules", "Put this page back to the defaults.", new ResetGameplayElement()),
        };
        rows.back().activate = [] { setDefaultGameplay(savefile); sfx(SFX_MENUCONFIRM); };
        rows.back().change = nullptr;
        break;
    case kHandling:
        rows = {
            element("Move delay (DAS)", "How long a direction is held before the piece starts to slide.", new DASElement()),
            element("Move speed (ARR)", "How fast it slides after that.", new ARRElement()),
            element("Soft drop speed", "How fast the piece falls while soft dropping.", new SDFElement()),
            element("Soft drop delay", "Wait a moment before soft drop starts.", new DelaySoftDropElement()),
            element("Sonic drop", "On: hard drop lands the piece but does not lock it.", new SonicDropElement()),
            element("Double-drop guard", "Ignore a second hard drop right after a piece lands.", new DropProtectionElement()),
            element("Delay on turning back", "Restart the move delay when you change direction.", new DirectionalDelayElement()),
            element("Block diagonals", "Stop a sloppy D-pad from doing two things at once.", new DisableDiagonalsElement()),
            element("Hold before spawn", "Keep hold pressed to store the next piece as it appears.", new IHSElement()),
            element("Turn before spawn", "Keep rotate pressed to turn the next piece as it appears.", new IRSElement()),
            element("Early input style", "Type A: hold the button. Type B: press it in advance.", new InitialSystemElement()),
            element("Reset handling", "Put this page back to the defaults.", new ResetHandlingElement()),
        };
        rows.back().activate = [] { setDefaultHandling(savefile); sfx(SFX_MENUCONFIRM); };
        rows.back().change = nullptr;
        break;
    case kLook: {
        rows = {
            look("Color theme", "Colors of the whole game. Custom is your own; Apotris has the original ones.", c.theme, psp::themeCount(),
                 [](int i) { return std::string(psp::themeAt(i).name); }),
            look("Menu theme", "Colors of menus and settings only. Custom is made in the color editor.",
                 c.menuTheme, psp::menuThemeCount(),
                 [](int i) { return std::string(psp::menuThemeName(i)); }),
            look("Background", "What moves behind the game and menus. Plain is still.",
                 c.background, psp::kBackgroundCount,
                 [](int i) { return std::string(psp::backgroundName(i)); }),
            look("React to drops", "The background also jumps on a hard drop. Line clears always do.",
                 c.dropPulse, 2, [](int i) { return std::string(i ? "On" : "Off"); }),
            look("Playfield", "Solid, or see-through styles that let the background show.",
                 c.field, psp::kFieldCount,
                 [](int i) {
                     static const char* const n[] = {"Solid", "Glass", "3D", "Neon", "Open"};
                     return std::string(n[i]);
                 }),
            look("Skin", "Shape of the blocks. Custom is your own, made in the skin editor.", c.style, psp::kStyleCount,
                 [](int i) { return std::string(psp::styleName(i)); }),
            look("Ghost piece", "The shadow that shows where the piece will land.", c.ghost, psp::kGhostCount,
                 [](int i) {
                     static const char* const n[] = {"Outline", "Shaded", "Off"};
                     return std::string(n[i]);
                 }),
            look("Grid", "Faint lines in the playfield.", c.grid, 2,
                 [](int i) { return std::string(i ? "On" : "Off"); }),
            element("Drop shake", "How far the field bounces on a hard drop.", new ScreenShakeElement()),
            element("Smooth falling", "Pieces glide down instead of jumping row by row.", new SmoothGravityElement()),
            element("Spawn marker", "Show where the next piece appears when the stack is high.", new SpawnElement()),
            element("Clear messages", "Words such as double or combo after clearing lines.", new ClearTextElement()),
            element("Show FPS", "Frames per second in the corner.", new FPSElement()),
            button("Edit colors", "Mix your own piece and background colors.", [this] { open([]() -> Scene* { return pspColourScreen(true); }); }),
            button("Edit skin", "Make your own skin: copy one and paint on it.", [this] { open([]() -> Scene* { return pspSkinScreen(true); }); }),
        };
        break;
    }
    case kSound:
        rows = {
            element("Music volume", "0 turns the music off.", new MusicVolumeElement()),
            element("Effects volume", "Moves, drops and line clears.", new SFXVolumeElement()),
            element("Announcer voice", "Spoken Ready, Go and results.", new AnnouncerElement()),
            element("Music order", "What plays when a track ends.", new PlaybackElement()),
            element("Movement sound", "Click when a piece moves sideways.", new MoveSfxElement()),
            button("Choose tracks", "Switch single music tracks on or off.", [this] {
                open([]() -> Scene* { return new TrackListScene(); });
            }),
        };
        break;
    default: {
        int* keys = reinterpret_cast<int*>(&savefile->settings.keys);
        int index = 0;
        for (const Action& a : kActions) {
            rows.push_back({a.label, a.help, [keys, index] { return buttonNames(keys[index]); }, nullptr,
                            [this, index] { waiting = index; adding = false; armed = false; sfx(SFX_MENUCONFIRM); }});
            index++;
        }
        rows.push_back(look("Analog stick", "Like D-pad: the stick presses the same four directions.", psp::config().stickOff, 2,
                            [](int i) { return std::string(i ? "Off" : "Like D-pad"); }));
        rows.push_back(element("Cross + Circle hold", "Pressing Cross and Circle together also holds.", new ABHoldElement()));
        rows.push_back(element("Quick restart", "L + R restarts, while both are used for the same thing.", new QuickResetElement()));
        rows.push_back(button("Reset controls", "Put all buttons back to the defaults.", [] {
            setDefaultKeys();
            savefile->settings.menuKeys = menuKeys;
            sfx(SFX_MENUCONFIRM);
        }));
        break;
    }
    }
}

void SettingsScreen::input() {
    int* keys = reinterpret_cast<int*>(&savefile->settings.keys);
    if (waiting >= 0) {
        if (!armed) {
            armed = !key_is_down(KEY_FULL);
            return;
        }
        uint32_t key = 0;
        for (uint32_t bit = 1; bit && !key; bit <<= 1)
            if ((bit & KEY_BINDABLE) && key_hit(bit)) key = bit;
        if (!key && !key_hit(KEY_START)) return;
        if (key) {
            // A button does one thing: take it away from the others.
            for (int i = 0; i < kActionCount; i++) {
                if (keys[i] == UNBOUND) continue;
                keys[i] &= ~key;
                if (!keys[i]) keys[i] = UNBOUND;
            }
            keys[waiting] = adding && keys[waiting] != UNBOUND ? keys[waiting] | key : key;
            saveSavefile(); // at once: HOME must not lose it
        }
        waiting = -1;
        sfx(SFX_MENUCONFIRM);
        return;
    }

    if (tab == kControls && selection < kActionCount) {
        if (key_hit(KEY_TRIANGLE)) {
            waiting = selection;
            adding = true;
            armed = false;
            sfx(SFX_MENUCONFIRM);
            return;
        }
        if (key_hit(KEY_SQUARE)) {
            keys[selection] = UNBOUND;
            saveSavefile();
            sfx(SFX_MENUCANCEL);
            return;
        }
    }

    if (key_hit(KEY_L) || key_hit(KEY_R)) {
        tab = (tab + (key_hit(KEY_R) ? 1 : kTabs - 1)) % kTabs;
        selection = first = 0;
        build();
        sfx(SFX_MENUMOVE);
        return;
    }
    const int count = (int)rows.size();
    if (up || down) {
        selection = (selection + (down ? 1 : count - 1)) % count;
        sfx(SFX_MENUMOVE);
    }
    Row& row = rows[selection];
    if ((left || right) && row.change) row.change(right ? 1 : -1);
    if (key_hit(KEY_A) && row.activate) {
        const std::function<void()> run = row.activate;
        run();
        return;
    }
    if (key_hit(KEY_B)) {
        leave();
        sfx(SFX_MENUCANCEL);
        previousElement = "Settings";
        changeScene(previousScene(), Transitions::FADE);
        return;
    }
    if (tab == kHandling && key_hit(KEY_START)) {
        leave();
        handlingTest = true;
        BlockEngine::Options options;
        options.tuning = getTuning();
        startGame(options, (int)randNext());
        changeScene([]() { return new GameScene(); }, Transitions::FADE);
    }
}

void SettingsScreen::render() {
    const psp::Theme& t = menuTheme();
    psp::background(t);
    int x = 16;
    for (int i = 0; i < kTabs; i++) {
        const int w = psp::textWidth(psp::kValue_, kTabNames[i]) + 20;
        if (i == tab) {
            psp::fill(x, 4, w, 24, t.highlight);
            psp::fill(x, 26, w, 2, t.accent);
        }
        psp::drawText(psp::kValue_, kTabNames[i], x + 10, 4, i == tab ? t.value : t.label);
        x += w + 4;
    }

    constexpr int kVisible = 9, kHeight = 20, kTop = 34;
    if (selection < first) first = selection;
    if (selection >= first + kVisible) first = selection - kVisible + 1;
    const int width = tab == kLook ? 320 : 448;
    for (int i = first; i < (int)rows.size() && i < first + kVisible; i++) {
        const int y = kTop + (i - first) * kHeight;
        if (i == selection) {
            psp::fill(16, y, width, kHeight - 1, t.highlight);
            psp::fill(16, y, 3, kHeight - 1, t.accent);
        }
        psp::drawText(kRow, rows[i].label, 26, y + 1, i == selection ? t.value : t.label);
        std::string value = i == waiting ? (adding ? "Add which?" : "Press a button") : rows[i].value();
        if (i == selection && rows[i].change) value = "<  " + value + "  >";
        psp::drawText(kRow, value, 16 + width - 8 - psp::textWidth(kRow, value), y + 1,
                      i == selection ? t.value : t.label);
    }
    if (first > 0) psp::centredText(kCaption, "...", 16 + width / 2, 24, t.label);
    if (first + kVisible < (int)rows.size())
        psp::centredText(kCaption, "...", 16 + width / 2, 211, t.label);

    if (tab == kLook) preview(356, 40);

    psp::fill(16, 224, 448, 26, t.well);
    const std::string help = waiting >= 0
                                 ? std::string("Press a button. START cancels.")
                                 : rows[selection].help;
    psp::centredText(kCaption, help, 240, 229, t.value);

    std::string hint = "L / R: page    Left / Right: change    Cross: select    Circle: save and back";
    if (tab == kHandling) hint = "L / R: page    Left / Right: change    START: try it    Circle: back";
    if (tab == kControls && selection < kActionCount)
        hint = "Cross: set    Triangle: add one more    Square: clear    Circle: back";
    footer(hint);
}

class ColourScreen : public PspScreen {
public:
    explicit ColourScreen(bool fromSettings) : fromSettings(fromSettings) {}

    std::function<Scene*()> previousScene() override {
        if (fromSettings) return [] { return pspSettingsScreen(kLook); };
        previousElement = "Color Editor";
        return [] { return new MainMenuScene(); };
    }

    void init() override {
        PspScreen::init();
        psp::Config& c = psp::config();
        previous = c.theme;
        previousMenu = c.menuTheme;
        // Start from what is on screen.
        if (!c.ownMenu) copyMenu(psp::menuTheme());
        if (!c.ownColours) copyGame(psp::theme());
        show();
    }

    void render() override {
        static const char* const kSlots[] = {
            "I piece", "J piece",  "L piece",   "O piece",   "S piece",
            "T piece", "Z piece",  "Background", "Playfield", "Menu background",
            "Menu bar", "Menu accent", "Menu text"};
        const psp::Theme& t = menuTheme();
        psp::Config& c = psp::config();
        header(menu() ? "Color editor: your own menu" : "Color editor: your own theme");
        const uint8_t* colour = value();
        for (int i = 0; i < 5; i++) {
            const int y = 40 + i * 34;
            if (i == row) {
                psp::fill(16, y - 4, 300, 30, t.highlight);
                psp::fill(16, y - 4, 3, 30, t.accent);
            }
            const psp::Rgb ink = i == row ? t.value : t.label;
            if (i == 0) {
                psp::drawText(psp::kValue_, std::string("<  ") + kSlots[slot] + "  >", 30, y, ink);
                psp::fill(264, y, 40, 22, {colour[0], colour[1], colour[2]});
            } else if (i < 4) {
                static const char* const kNames[] = {"Red", "Green", "Blue"};
                static const psp::Rgb kBar[] = {{235, 80, 80}, {80, 205, 110}, {90, 140, 255}};
                const int v = colour[i - 1];
                psp::drawText(kRow, kNames[i - 1], 30, y + 3, ink);
                psp::fill(96, y + 7, 180, 8, t.well);
                psp::fill(96, y + 7, v * 180 / 255, 8, kBar[i - 1]);
                psp::fill(94 + v * 180 / 255, y + 3, 4, 16, t.value);
                psp::drawText(kCaption, std::to_string(v), 284, y + 4, ink);
            } else {
                psp::drawText(kRow, "Copy from", 30, y + 3, ink);
                psp::drawText(kRow, std::string("<  ") + psp::themeAt(source).name + "  >", 130, y + 3, ink);
            }
        }
        if (menu()) { // a small menu to judge the colours by
            psp::drawText(kRow, "Play", 376, 70, t.label);
            psp::fill(340, 94, 120, 22, t.highlight);
            psp::fill(340, 94, 3, 22, t.accent);
            psp::drawText(kRow, "Settings", 362, 96, t.value);
            psp::drawText(kRow, "Stats", 374, 122, t.label);
        } else {
            preview(348, 40);
        }
        const char* note = row == 4 ? "Cross copies that theme's colors here, to start from."
                           : menu() ? "Changing a color selects the menu theme Custom."
                                    : "Changing a color selects your theme, Custom.";
        psp::centredText(kCaption, note, 240, 232, t.value);
        footer("Up / Down: choose    Left / Right: change    Circle: save and back");
    }

protected:
    void input() override {
        psp::Config& c = psp::config();
        if (up || down) {
            row = (row + (down ? 1 : 4)) % 5;
            sfx(SFX_MENUMOVE);
        }
        const int dir = right - left;
        constexpr int kAll = psp::kColourSlots + psp::kMenuSlots;
        if (dir && row == 0) {
            slot = (slot + dir + kAll) % kAll;
            show();
        }
        if (dir && row >= 1 && row <= 3) {
            uint8_t& v = value()[row - 1];
            v = max(0, min(255, v + dir * (v == 255 && dir < 0 ? 7 : 8)));
            use();
        }
        const int presets = psp::themeCount() - 1;
        if (dir && row == 4) source = (source + dir + presets) % presets;
        if (dir) sfx(SFX_MENUMOVE);
        if (row == 4 && key_hit(KEY_A)) {
            if (menu())
                copyMenu(psp::themeAt(source));
            else
                copyGame(psp::themeAt(source));
            use();
            sfx(SFX_MENUCONFIRM);
        }
        if (key_hit(KEY_B)) {
            c.theme = changed ? psp::themeCount() - 1 : previous;
            c.menuTheme = menuChanged ? psp::themeCount() : previousMenu;
            psp::lookChanged();
            psp::saveConfig();
            sfx(SFX_MENUCANCEL);
            changeScene(previousScene(), Transitions::FADE);
        }
    }

private:
    int row = 0, slot = 0, source = 0, previous = 0, previousMenu = 0;
    bool fromSettings, changed = false, menuChanged = false;

    bool menu() const { return slot >= psp::kColourSlots; }
    uint8_t* value() {
        return menu() ? psp::config().menuColours[slot - psp::kColourSlots]
                      : psp::config().colours[slot];
    }
    // What is being edited is what is shown.
    void show() {
        psp::Config& c = psp::config();
        c.theme = !menu() || changed ? psp::themeCount() - 1 : previous;
        c.menuTheme = menu() || menuChanged ? psp::themeCount() : previousMenu;
        psp::lookChanged();
    }
    static void set(uint8_t* to, psp::Rgb v) { to[0] = v.r, to[1] = v.g, to[2] = v.b; }
    static void copyGame(const psp::Theme& from) {
        for (int i = 0; i < psp::kColourSlots; i++)
            set(psp::config().colours[i],
                i < 7 ? from.piece[i] : i == 7 ? from.background : from.well);
    }
    static void copyMenu(const psp::Theme& from) {
        const psp::Rgb v[] = {from.background, from.highlight, from.accent, from.value};
        for (int i = 0; i < psp::kMenuSlots; i++) set(psp::config().menuColours[i], v[i]);
    }
    void use() {
        psp::Config& c = psp::config();
        if (menu()) {
            menuChanged = true;
            c.ownMenu = 1;
        } else {
            changed = true;
            c.ownColours = 1;
        }
        psp::lookChanged();
    }
};

class SkinScreen : public PspScreen {
public:
    explicit SkinScreen(bool fromSettings) : fromSettings(fromSettings) {}

    std::function<Scene*()> previousScene() override {
        if (fromSettings) return [] { return pspSettingsScreen(kLook); };
        previousElement = "Skin Editor";
        return [] { return new MainMenuScene(); };
    }

    void init() override {
        PspScreen::init();
        psp::Config& c = psp::config();
        previous = c.style;
        painted = c.handPainted;
        if (!c.ownSkin) { // start from the skin in use
            source = c.style == psp::kStyleCustom ? 0 : c.style;
            copy(source);
        }
        show(psp::kStyleCustom);
    }

    void render() override {
        static const char* const kShades[] = {"Empty", "Color", "Light", "Shine", "Shadow", "Edge"};
        const psp::Theme& t = menuTheme();
        const psp::Theme& game = theme();
        psp::Config& c = psp::config();
        header("Skin editor: your own skin");
        constexpr int x0 = 20, y0 = 32, cell = 16;
        psp::fill(x0 - 2, y0 - 2, psp::kSkinSize * cell + 3, psp::kSkinSize * cell + 3, game.well);
        for (int y = 0; y < psp::kSkinSize; y++)
            for (int x = 0; x < psp::kSkinSize; x++)
                psp::fill(x0 + x * cell, y0 + y * cell, cell - 1, cell - 1,
                          c.skin[y][x] ? psp::skinColour(game.piece[5], c.skin[y][x]) : game.line);
        if (line < psp::kSkinSize) {
            const int cx = x0 + column * cell, cy = y0 + line * cell;
            psp::fill(cx - 2, cy - 2, cell + 3, 2, t.value);
            psp::fill(cx - 2, cy + cell - 1, cell + 3, 2, t.value);
            psp::fill(cx - 2, cy, 2, cell - 1, t.value);
            psp::fill(cx + cell - 1, cy, 2, cell - 1, t.value);
        }

        psp::drawText(kCaption, "PAINT  (L / R)", 232, 34, t.label);
        for (int i = 0; i < 6; i++) {
            const int y = 50 + i * 24;
            if (i == shade) psp::fill(228, y - 2, 100, 22, t.highlight);
            psp::fill(232, y, 18, 18, i ? psp::skinColour(game.piece[5], i) : game.well);
            psp::drawText(kRow, kShades[i], 258, y, i == shade ? t.value : t.label);
        }
        preview(348, 40);

        const bool onRow = line == psp::kSkinSize;
        if (onRow) {
            psp::fill(16, 228, 312, 24, t.highlight);
            psp::fill(16, 228, 3, 24, t.accent);
        }
        const psp::Rgb ink = onRow ? t.value : t.label;
        psp::drawText(kRow, "Copy from", 30, 231, ink);
        psp::drawText(kRow, std::string("<  ") + psp::styleName(source) + "  >", 130, 231, ink);
        if (onRow)
            psp::drawText(kCaption, confirm ? "Cross again: replace" : "Cross: copy", 340, 234, t.value);
        footer(onRow ? "Left / Right: choose a skin    Cross: copy it here    Circle: save and back"
                     : "D-pad: move    Cross: paint    Square: erase    Circle: save and back");
    }

protected:
    void input() override {
        psp::Config& c = psp::config();
        constexpr int kLines = psp::kSkinSize + 1; // the canvas and "Copy from"
        if (up || down) {
            line = (line + (down ? 1 : kLines - 1)) % kLines;
            confirm = false;
            show(line == psp::kSkinSize ? source : psp::kStyleCustom); // preview it
        }
        if (key_hit(KEY_L)) shade = (shade + 5) % 6;
        if (key_hit(KEY_R)) shade = (shade + 1) % 6;
        const bool erase = key_is_down(KEY_SQUARE);
        if (line == psp::kSkinSize) {
            const int dir = right - left;
            if (dir) {
                source = (source + dir + psp::kStyleCustom) % psp::kStyleCustom;
                confirm = false;
                show(source);
                sfx(SFX_MENUMOVE);
            }
            if (key_hit(KEY_A)) {
                // A hand-painted skin is only replaced on the second press.
                if (painted && !confirm) {
                    confirm = true;
                } else {
                    copy(source);
                    confirm = painted = false;
                    use();
                    show(psp::kStyleCustom);
                }
                sfx(SFX_MENUCONFIRM);
            }
        } else {
            if (left) column = (column + psp::kSkinSize - 1) % psp::kSkinSize;
            if (right) column = (column + 1) % psp::kSkinSize;
            if (key_is_down(KEY_A) || erase) {
                const uint8_t v = erase ? 0 : shade;
                if (c.skin[line][column] != v) {
                    c.skin[line][column] = v;
                    painted = true;
                    c.handPainted = 1;
                    use();
                }
            }
        }
        if (key_hit(KEY_B) && !erase) {
            show(changed ? psp::kStyleCustom : previous);
            psp::saveConfig();
            sfx(SFX_MENUCANCEL);
            changeScene(previousScene(), Transitions::FADE);
        }
    }

private:
    int column = 5, line = 5, shade = 1, source = 0, previous = 0;
    bool fromSettings, changed = false, confirm = false, painted = false;
    static void show(int style) {
        if (psp::config().style == style) return;
        psp::config().style = style;
        psp::lookChanged();
    }
    static void copy(int style) {
        psp::Config& c = psp::config();
        psp::skinFromStyle(c.skin, style);
        c.fullSkin = style == psp::kStyleFull;
        c.handPainted = 0;
    }
    void use() {
        changed = true;
        psp::config().ownSkin = 1;
        psp::lookChanged();
    }
};

class CreditsScreen : public PspScreen {
public:
    std::function<Scene*()> previousScene() override {
        previousElement = "Credits";
        return [] { return new MainMenuScene(); };
    }

    void render() override {
        const psp::Theme& t = menuTheme();
        header("Apotris PSP Edition");
        const auto block = [&t](int y, const char* title, std::initializer_list<const char*> lines) {
            psp::fill(16, y + 2, 3, 13 + 14 * (int)lines.size(), t.accent);
            psp::drawText(kCaption, title, 26, y, t.label);
            for (const char* line : lines) {
                y += 14;
                psp::drawText(kCaption, line, 26, y, t.value);
            }
        };
        block(36, "THE GAME", {"Apotris by akouzoukos and contributors. Its game logic is unchanged."});
        psp::drawText(psp::kValue_, "apotris.com", 26, 64, t.accent);
        block(94, "PSP EDITION",
              {"New PSP visuals, menus, themes and editors, PSP controls, update to 4.2.0.",
               "Built on the PSP port by dadcapgamer."});
        psp::drawText(psp::kValue_, "github.com/Linkyrex/apotrisPSP", 26, 136, t.accent);
        block(168, "MUSIC",
              {"supernao, substance, schmid, Nikku4211, kb-zip, curt cool,",
               "Basq, xtd, panther, karl"});
        psp::drawText(kCaption, "Font Nunito (SIL OFL). Free software under AGPL-3.0.", 26, 224, t.label);
        footer("Circle: back");
    }

protected:
    void input() override {
        if (key_hit(KEY_B)) {
            sfx(SFX_MENUCANCEL);
            changeScene(previousScene(), Transitions::FADE);
        }
    }
};

} // namespace

Scene* pspSettingsScreen(int tab) { return new SettingsScreen(tab); }
Scene* pspColourScreen(bool fromSettings) { return new ColourScreen(fromSettings); }
Scene* pspSkinScreen(bool fromSettings) { return new SkinScreen(fromSettings); }
Scene* pspCreditsScreen() { return new CreditsScreen(); }

namespace psp {

bool renderScreen() {
    PspScreen* screen = dynamic_cast<PspScreen*>(scene);
    if (screen) screen->render();
    return screen;
}

} // namespace psp
#endif
