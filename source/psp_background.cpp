#ifdef PSP
// The moving backgrounds. All of them stay dim so the game reads clearly, and
// answer to
// cleared lines with sparks and a short swell (and to hard drops if switched on).

#include <cmath>
#include <cstdlib>

#include "psp_config.h"
#include "psp_draw.h"

namespace psp {

namespace {

constexpr float kTau = 6.2831853f;

float beat = 0;  // 1 right after a clear, fading
float clock_ = 0; // runs faster while beat is high

float random01() { return (std::rand() & 0x7fff) / 32767.0f; }

struct Spark {
    float x, y, dx, dy, life;
    Rgb colour;
};
constexpr int kSparks = 96;
Spark sparks[kSparks];
int nextSpark = 0;

int strength(int alpha) {
    const int a = (int)(alpha * (1.0f + beat));
    return a > 255 ? 255 : a;
}

void stars(const Theme& t) {
    struct Star { float angle, distance; int tint; };
    static Star all[110];
    static bool made = false;
    if (!made) {
        made = true;
        for (Star& s : all) s = {random01() * kTau, 20 + random01() * 280, std::rand() % 14};
    }
    for (Star& s : all) {
        s.distance *= 1.006f + beat * 0.03f;
        if (s.distance > 290) s = {random01() * kTau, 15 + random01() * 40, std::rand() % 14};
        const float c = std::cos(s.angle), n = std::sin(s.angle);
        const float x = 240 + c * s.distance, y = 136 + n * s.distance * 0.7f;
        const int alpha = strength((int)(s.distance * 0.6f));
        const Rgb colour = s.tint < 7 ? t.piece[s.tint] : t.value;
        const float tail = s.distance * (0.03f + beat * 0.12f);
        line(x - c * tail, y - n * tail * 0.7f, x, y, colour, alpha);
        if (s.distance > 150) fill((int)x, (int)y, 2, 2, colour, alpha);
    }
}

void bokeh(const Theme& t) {
    for (int i = 0; i < 16; i++) {
        const float phase = i * 2.39996f;
        const float x = 240 + std::sin(phase + clock_ * (0.0021f + i % 3 * 0.0007f)) * 230;
        float y = std::fmod(i * 61 + 400 - clock_ * (0.12f + i % 4 * 0.05f), 400.0f) - 60;
        if (y < -60) y += 400;
        const int size = 44 + (i % 5) * 18 + (int)(beat * 16);
        glow((int)x, (int)y, size, t.piece[i % 7], strength(38 + i % 3 * 10));
    }
}

void waves(const Theme& t) {
    for (int w = 0; w < 5; w++) {
        const Rgb colour = t.piece[(w * 2) % 7];
        float lastX = 0, lastY = 0;
        for (int x = 0; x <= 480; x += 12) {
            const float y = 188 + w * 17 +
                            std::sin(x * 0.017f + clock_ * 0.018f + w * 1.3f) * (13 + beat * 16) +
                            std::sin(x * 0.006f - clock_ * 0.011f + w) * 9;
            if (x) {
                line(lastX, lastY, x, y, colour, strength(80));
                line(lastX, lastY + 1, x, y + 1, colour, strength(35));
            }
            lastX = x, lastY = y;
        }
    }
}

void horizon(const Theme& t) {
    constexpr int kSky = 168;
    glow(240, kSky, 260 + (int)(beat * 60), t.accent, strength(45));
    fill(0, kSky, 480, 1, t.accent, strength(110));
    for (int i = -12; i <= 12; i++)
        line(240 + i * 14, kSky, 240 + i * 84, 272, t.accent, strength(45));
    const float shift = std::fmod(clock_ * 0.008f, 1.0f);
    for (int i = 0; i < 9; i++) {
        const float depth = (i + shift) / 9.0f;
        fill(0, kSky + (int)(depth * depth * 104), 480, 1, t.accent, strength((int)(20 + depth * 70)));
    }
}

void blocks(const Theme&) {
    static const int kShapes[7][4][2] = {
        {{0, 0}, {1, 0}, {2, 0}, {3, 0}}, {{0, 0}, {0, 1}, {1, 1}, {2, 1}},
        {{2, 0}, {0, 1}, {1, 1}, {2, 1}}, {{0, 0}, {1, 0}, {0, 1}, {1, 1}},
        {{1, 0}, {2, 0}, {0, 1}, {1, 1}}, {{1, 0}, {0, 1}, {1, 1}, {2, 1}},
        {{0, 0}, {1, 0}, {1, 1}, {2, 1}}};
    for (int i = 0; i < 10; i++) {
        const int piece = (i * 3) % 7;
        const int x = (i * 137 + 23) % 450;
        const int y = (i * 89 + (int)(clock_ * (2 + i % 3) / 6)) % 330 - 40;
        for (const auto& c : kShapes[piece])
            block(piece, x + c[0] * kCell, y + c[1] * kCell, strength(34));
    }
}

} // namespace

const char* backgroundName(int i) {
    static const char* const kNames[] = {"Stars", "Bokeh", "Waves", "Horizon", "Blocks", "Plain"};
    return kNames[i];
}

void backgroundPulse(float amount) {
    if (amount > beat) beat = amount;
}

void backgroundBurst(int x, int y, int width, int piece) {
    const Theme& t = theme();
    for (int i = 0; i < 24; i++) {
        Spark& s = sparks[nextSpark];
        nextSpark = (nextSpark + 1) % kSparks;
        const float px = x + random01() * width;
        s = {px, (float)y, (px - (x + width / 2)) * 0.035f + (random01() - 0.5f) * 2,
             -random01() * 2.6f - 0.4f, 1.0f,
             t.piece[piece >= 0 ? piece % 7 : std::rand() % 7]};
    }
}

void background(const Theme& t) {
    clear(t.background);
    const int kind = config().background;
    if (kind == kBackgroundPlain) return;
    clock_ += 1 + beat * 3;
    switch (kind) {
    case kBackgroundBokeh: bokeh(t); break;
    case kBackgroundWaves: waves(t); break;
    case kBackgroundHorizon: horizon(t); break;
    case kBackgroundBlocks: blocks(t); break;
    default: stars(t); break;
    }
    beat *= 0.94f;
}

void backgroundSparks() {
    if (config().background == kBackgroundPlain) return;
    for (Spark& s : sparks) {
        if (s.life <= 0) continue;
        s.x += s.dx, s.y += s.dy;
        s.dy += 0.07f;
        s.life -= 0.022f;
        const int size = s.life > 0.5f ? 3 : 2;
        fill((int)s.x, (int)s.y, size, size, s.colour, s.life > 0 ? (int)(s.life * 230) : 0);
    }
}

} // namespace psp
#endif
