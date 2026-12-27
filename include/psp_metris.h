#pragma once
// Native 480x272 in-game view for the PSP, in the style of Metris.
struct SDL_Renderer;

// Set by the game loop for every frame that shows the running game.
extern bool pspGameFrame;
// "READY?" / "GO" while the countdown runs, otherwise nullptr.
extern const char* pspCountdown;

// Draws the game and returns true; false leaves the frame to the original
// renderer (menus, pause, results, and modes this view does not cover).
bool pspMetrisRender(SDL_Renderer* renderer);
