#pragma once
// The PSP's own screens: settings, colour editor, block editor and credits.
#include "scene.hpp"

class PspScreen : public Scene {
public:
    void draw() override {}
    void update() override;
    bool control() override;
    void init() override;
    void deinit() override {}
    std::function<Scene*()> previousScene() override;

    virtual void render() = 0;

protected:
    // Buttons hit this frame, with auto-repeat on the directions.
    bool up = false, down = false, left = false, right = false;
    virtual void input() = 0;

private:
    int held = 0;
};

Scene* pspSettingsScreen(int tab = 0);
Scene* pspColourScreen(bool fromSettings = false);
Scene* pspSkinScreen(bool fromSettings = false);
Scene* pspCreditsScreen();
