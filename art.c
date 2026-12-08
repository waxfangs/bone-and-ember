/* Bone and Ember - figures are drawn in bone white with black carved detail and one
 * glowing accent colour. Coordinates are local: (0,0) is between the feet, y goes up negative. */
#include "art.h"
#include "game.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

Col FIG = { 230, 222, 200 }, ACC = { 255, 118, 36 };
static const Col WARM = { 255, 226, 160 };

#define POLY(...) do { static const float p_[] = { __VA_ARGS__ }; g_poly(p_, (int)(sizeof(p_) / sizeof(float) / 2), FIG, 1); } while (0)
#define POLYC(c, ...) do { static const float p_[] = { __VA_ARGS__ }; g_poly(p_, (int)(sizeof(p_) / sizeof(float) / 2), c, 1); } while (0)

/* ------------------------------------------------------------------ */
/* the dungeon                                                          */
/* ------------------------------------------------------------------ */
static unsigned bs = 5;
static float brand(void) { bs = bs * 1103515245u + 12345u; return (float)((bs >> 8) & 0xFFFF) / 65535.f; }

void art_background(uint32_t *buf, Col acc, int boss_room)
{
    uint32_t *keep = fb;
    g_target(buf);
    g_tf_reset();
    g_alpha = 1;
    g_fill(INK);
    bs = 5;
    /* a faint warm wash low on the wall */
    for (int y = 40; y < 252; y++) {
        float k = (float)(y - 40) / 212.f;
        g_rect(0, y, SW, 1, acc, 0.025f * k);
    }
    /* stone courses as broken engraved lines */
    for (int y = 30; y < 250; y += 22)
        for (int x = -20; x < SW; x += 36) {
            int o = (y / 22 % 2) * 18;
            if (brand() < 0.7f) g_line((float)(x + o), (float)y, (float)(x + o + 30), (float)y, 0.6f, BONE, 0.13f);
            if (brand() < 0.25f) g_line((float)(x + o), (float)y, (float)(x + o), (float)(y + 22), 0.5f, BONE, 0.08f);
        }
    int na = boss_room ? 1 : 3;
    float ax[3] = { 96, 256, 416 };
    if (boss_room) ax[0] = 256;
    for (int i = 0; i < na; i++) {
        float x = ax[i], R = boss_room ? 120 : 52, r2 = boss_room ? 104 : 40, top = boss_room ? 30 : 50;
        Col c = BONE;
        g_arc(x, top + R, R, R, 180, 360, 1.2f, c, 0.55f);
        g_line(x - R, top + R, x - R, 250, 1.2f, c, 0.55f);
        g_line(x + R, top + R, x + R, 250, 1.2f, c, 0.55f);
        g_arc(x, top + R, r2, r2, 180, 360, 0.8f, c, 0.3f);
        g_line(x - r2, top + R, x - r2, 250, 0.8f, c, 0.3f);
        g_line(x + r2, top + R, x + r2, 250, 0.8f, c, 0.3f);
        /* keystone and hatching inside the arch for darkness */
        g_line(x - 5, top - 2, x + 5, top - 2, 0.8f, c, 0.35f);
        int nh = boss_room ? 16 : 10;
        for (int k = 0; k < nh; k++) {
            float y = top + R * 0.55f + k * 13;
            if (y > 244) break;
            g_line(x - r2 + 4, y + 10, x - r2 + 30, y - 6, 0.5f, c, 0.11f);
            g_line(x + r2 - 30, y + 10, x + r2 - 4, y - 6, 0.5f, c, 0.07f);
        }
    }
    if (boss_room) {   /* bones heaped along the wall */
        for (int k = 0; k < 26; k++) {
            float x = 20 + brand() * 470, y = 240 + brand() * 10, l = 6 + brand() * 10, an = brand() * 3.1f;
            g_line(x, y, x + cosf(an) * l, y + sinf(an) * l * 0.4f, 1.2f, BONE, 0.25f);
            g_disc(x, y, 1.6f, BONE, 0.25f);
        }
        g_ring(120, 236, 7, 6, 1, BONE, 0.3f); g_ring(400, 238, 6, 5, 1, BONE, 0.3f);
    }
    /* the floor */
    g_line(0, 252, SW, 252, 1.3f, BONE, 0.7f);
    for (int k = -8; k <= 8; k++) g_line(256 + k * 30.f, 252, 256 + k * 70.f, 330, 0.6f, BONE, 0.16f);
    for (int k = 0; k < 4; k++) { float y = 262 + k * k * 6.f; g_line(0, y, SW, y, 0.5f, BONE, 0.07f); }
    /* torch brackets */
    float tx[2] = { 176, 336 };
    for (int i = 0; i < 2; i++) {
        float x = tx[i];
        g_line(x, 196, x, 218, 1.6f, BONE, 0.9f);
        float p[] = { x - 6, 196, x + 6, 196, x + 3, 202, x - 3, 202 };
        g_poly(p, 4, BONE, 0.9f);
    }
    g_target(keep);
}

void art_torches(float t, Col acc)
{
    g_tf_reset();
    float tx[2] = { 176, 336 };
    for (int i = 0; i < 2; i++) {
        float f = 0.85f + 0.1f * sinf(t * 9.1f + i * 2) + 0.06f * sinf(t * 23.7f + i);
        float x = tx[i] + sinf(t * 7 + i) * 0.6f;
        g_glow(x, 186, 84 * f, acc, 0.30f * f);
        g_glow(x, 187, 15 * f, acc, 1.0f);
        g_glow(x, 185, 5.5f * f, WARM, 1.0f);
    }
}

/* ------------------------------------------------------------------ */
/* Lantern Hill                                                         */
/* ------------------------------------------------------------------ */
const float TOWN_X[6] = { 52, 134, 216, 298, 380, 462 };
#define GROUND 262.f

static void hatch(float x0, float y0, float x1, float y1, float a)
{
    for (float x = x0; x < x1; x += 7) g_line(x, y1, fminf(x + 10, x1), y1 - 10, 0.5f, BONE, a);
    (void)y0;
}

void art_town_background(uint32_t *buf)
{
    uint32_t *keep = fb;
    g_target(buf);
    g_tf_reset(); g_alpha = 1;
    g_fill(INK);
    bs = 11;
    for (int k = 0; k < 70; k++) { float x = brand() * SW, y = brand() * 150 + 6; g_disc(x, y, 0.7f + brand() * 0.5f, BONE, 0.2f + brand() * 0.4f); }
    g_ring(410, 58, 18, 18, 1.2f, BONE, 0.6f);
    g_disc(416, 54, 16, INK, 1);                                /* a thin crescent */
    /* far hills */
    for (int x = 0; x < SW; x += 4) {
        float h = 196 + sinf(x * 0.013f) * 14 + sinf(x * 0.041f) * 5;
        g_line((float)x, h, x + 4.f, 196 + sinf((x + 4) * 0.013f) * 14 + sinf((x + 4) * 0.041f) * 5, 0.8f, BONE, 0.3f);
    }
    Col B = BONE;
    /* barracks */
    { float x = TOWN_X[0];
      float wall[] = { x - 34, GROUND, x + 34, GROUND, x + 34, GROUND - 54, x - 34, GROUND - 54 };
      g_outline(wall, 4, 1.3f, B, 0.9f);
      float roof[] = { x - 40, GROUND - 54, x + 40, GROUND - 54, x, GROUND - 86 };
      g_outline(roof, 3, 1.3f, B, 0.9f); hatch(x - 36, 0, x + 36, GROUND - 56, 0.1f);
      g_arc(x, GROUND - 22, 10, 10, 180, 360, 1.2f, B, 0.9f);
      g_line(x - 10, GROUND - 22, x - 10, GROUND, 1.2f, B, 0.9f); g_line(x + 10, GROUND - 22, x + 10, GROUND, 1.2f, B, 0.9f);
      g_line(x - 9, GROUND - 76, x + 9, GROUND - 60, 1.8f, B, 0.9f); g_line(x + 9, GROUND - 76, x - 9, GROUND - 60, 1.8f, B, 0.9f); }
    /* forge */
    { float x = TOWN_X[1];
      float wall[] = { x - 32, GROUND, x + 32, GROUND, x + 32, GROUND - 42, x - 32, GROUND - 42 };
      g_outline(wall, 4, 1.3f, B, 0.9f);
      float roof[] = { x - 36, GROUND - 42, x + 36, GROUND - 42, x + 26, GROUND - 60, x - 26, GROUND - 60 };
      g_outline(roof, 4, 1.3f, B, 0.9f); hatch(x - 30, 0, x + 30, GROUND - 44, 0.1f);
      float ch[] = { x + 12, GROUND - 60, x + 24, GROUND - 60, x + 24, GROUND - 86, x + 12, GROUND - 86 };
      g_outline(ch, 4, 1.3f, B, 0.9f);
      float an[] = { x - 20, GROUND - 14, x + 2, GROUND - 14, x - 2, GROUND - 8, x - 6, GROUND - 8, x - 6, GROUND, x - 14, GROUND, x - 14, GROUND - 8, x - 20, GROUND - 10 };
      g_poly(an, 8, B, 0.95f); }
    /* chapel */
    { float x = TOWN_X[2];
      float wall[] = { x - 26, GROUND, x + 26, GROUND, x + 26, GROUND - 62, x - 26, GROUND - 62 };
      g_outline(wall, 4, 1.3f, B, 0.9f);
      float roof[] = { x - 30, GROUND - 62, x + 30, GROUND - 62, x, GROUND - 90 };
      g_outline(roof, 3, 1.3f, B, 0.9f);
      float st[] = { x - 7, GROUND - 82, x + 7, GROUND - 82, x + 7, GROUND - 104, x - 7, GROUND - 104 };
      g_outline(st, 4, 1.2f, B, 0.9f);
      float sp[] = { x - 9, GROUND - 104, x + 9, GROUND - 104, x, GROUND - 126 };
      g_outline(sp, 3, 1.2f, B, 0.9f);
      g_line(x, GROUND - 126, x, GROUND - 138, 1.4f, B, 1); g_line(x - 4, GROUND - 133, x + 4, GROUND - 133, 1.4f, B, 1);
      g_arc(x, GROUND - 16, 8, 8, 180, 360, 1.2f, B, 0.9f);
      g_line(x - 8, GROUND - 16, x - 8, GROUND, 1.2f, B, 0.9f); g_line(x + 8, GROUND - 16, x + 8, GROUND, 1.2f, B, 0.9f); }
    /* cartographer: a round tower with a compass on its face */
    { float x = TOWN_X[3];
      g_line(x - 22, GROUND, x - 22, GROUND - 74, 1.3f, B, 0.9f); g_line(x + 22, GROUND, x + 22, GROUND - 74, 1.3f, B, 0.9f);
      g_arc(x, GROUND - 74, 22, 20, 180, 360, 1.3f, B, 0.9f);
      g_line(x, GROUND - 94, x, GROUND - 106, 1.2f, B, 0.9f);
      float fl[] = { x, GROUND - 106, x + 10, GROUND - 102, x, GROUND - 99 };
      g_poly(fl, 3, B, 0.9f);
      g_ring(x, GROUND - 46, 11, 11, 1.1f, B, 0.8f);
      g_line(x, GROUND - 59, x, GROUND - 33, 1, B, 0.8f); g_line(x - 13, GROUND - 46, x + 13, GROUND - 46, 1, B, 0.8f);
      hatch(x - 20, 0, x + 20, GROUND - 2, 0.08f); }
    /* market stall */
    { float x = TOWN_X[4];
      g_line(x - 32, GROUND, x - 32, GROUND - 52, 1.6f, B, 0.9f); g_line(x + 32, GROUND, x + 32, GROUND - 52, 1.6f, B, 0.9f);
      for (int k = 0; k < 6; k++) { float ax = x - 36 + k * 12.f; float aw[] = { ax, GROUND - 52, ax + 12, GROUND - 52, ax + 6, GROUND - 42 }; g_poly(aw, 3, B, k % 2 ? 0.35f : 0.9f); }
      g_line(x - 36, GROUND - 52, x + 36, GROUND - 52, 1.4f, B, 1);
      float tb[] = { x - 26, GROUND - 22, x + 26, GROUND - 22, x + 26, GROUND - 18, x - 26, GROUND - 18 };
      g_poly(tb, 4, B, 0.9f);
      g_rect((int)x - 20, (int)GROUND - 30, 8, 8, B, 0.8f); g_ring(x + 2, GROUND - 26, 4, 4, 1, B, 0.8f); g_rect((int)x + 12, (int)GROUND - 32, 6, 10, B, 0.8f);
      float cr[] = { x - 30, GROUND, x - 16, GROUND, x - 16, GROUND - 12, x - 30, GROUND - 12 };
      g_outline(cr, 4, 1, B, 0.7f); }
    /* the crypt gate */
    { float x = TOWN_X[5];
      float bk[] = { x - 30, GROUND, x + 30, GROUND, x + 30, GROUND - 48, x - 30, GROUND - 48 };
      g_poly(bk, 4, INK, 1);
      g_arc(x, GROUND - 48, 30, 30, 180, 360, 0, B, 0);
      g_line(x - 30, GROUND, x - 30, GROUND - 48, 2, B, 0.95f); g_line(x + 30, GROUND, x + 30, GROUND - 48, 2, B, 0.95f);
      g_arc(x, GROUND - 48, 30, 30, 180, 360, 2, B, 0.95f);
      g_arc(x, GROUND - 48, 38, 38, 180, 360, 1, B, 0.5f);
      g_line(x - 38, GROUND, x - 38, GROUND - 48, 1, B, 0.5f); g_line(x + 38, GROUND, x + 38, GROUND - 48, 1, B, 0.5f);
      for (int k = 0; k < 4; k++) g_line(x - 22 + k * 3.f, GROUND - 6 - k * 6.f, x + 22 - k * 3.f, GROUND - 6 - k * 6.f, 1, B, 0.35f - k * 0.07f);
      g_disc(x, GROUND - 92, 6, B, 0.9f); g_disc(x - 2, GROUND - 93, 1.5f, INK, 1); g_disc(x + 2, GROUND - 93, 1.5f, INK, 1); }
    /* the lane */
    g_line(0, GROUND, SW, GROUND, 1.3f, BONE, 0.7f);
    for (int k = -8; k <= 8; k++) g_line(256 + k * 30.f, GROUND, 256 + k * 70.f, 340, 0.6f, BONE, 0.1f);
    /* lantern posts */
    for (int i = 0; i < 5; i++) { float x = (TOWN_X[i] + TOWN_X[i + 1]) / 2; g_line(x, GROUND, x, GROUND - 46, 1.4f, BONE, 0.85f); g_line(x, GROUND - 46, x + 6, GROUND - 46, 1.2f, BONE, 0.85f); }
    g_target(keep);
}

void art_town_lights(float t, Col gold, Col ember)
{
    g_tf_reset();
    for (int i = 0; i < 5; i++) {
        float x = (TOWN_X[i] + TOWN_X[i + 1]) / 2 + 6, f = 0.85f + 0.12f * sinf(t * 5 + i * 1.7f);
        g_ring(x, GROUND - 40, 3, 4, 1, BONE, 0.9f);
        g_glow(x, GROUND - 40, 30 * f, gold, 0.28f);
        g_glow(x, GROUND - 40, 3.5f, gold, 1);
    }
    /* windows and fires */
    float f = 0.8f + 0.2f * sinf(t * 7);
    g_glow(TOWN_X[1] - 14, GROUND - 28, 14 * f, ember, 0.6f);          /* forge glow */
    g_rect((int)TOWN_X[1] - 22, (int)GROUND - 34, 14, 10, ember, 0.6f * f);
    for (int k = 0; k < 3; k++) { float ph = fmodf(t * 0.4f + k * 0.33f, 1.f); g_disc(TOWN_X[1] + 18 + sinf(t + k) * 3, GROUND - 90 - ph * 30, 2 + ph * 4, DIMBONE, 0.3f * (1 - ph)); }
    g_disc(TOWN_X[2], GROUND - 44, 6, gold, 0.8f); g_glow(TOWN_X[2], GROUND - 44, 20, gold, 0.3f);
    g_rect((int)TOWN_X[0] - 24, (int)GROUND - 44, 8, 10, gold, 0.55f); g_rect((int)TOWN_X[0] + 16, (int)GROUND - 44, 8, 10, gold, 0.55f);
    g_rect((int)TOWN_X[3] - 3, (int)GROUND - 72, 6, 10, gold, 0.5f);
    g_glow(TOWN_X[4] + 26, GROUND - 46, 16, gold, 0.35f); g_disc(TOWN_X[4] + 26, GROUND - 46, 2.5f, gold, 1);
    /* the crypt breathes embers */
    float cg = 0.7f + 0.3f * sinf(t * 2.3f);
    g_glow(TOWN_X[5], GROUND - 26, 40 * cg, ember, 0.35f);
    g_glow(TOWN_X[5] - 2, GROUND - 93, 3, ember, 1); g_glow(TOWN_X[5] + 2, GROUND - 93, 3, ember, 1);
}


float art_top(int hero, int type)
{
    if (hero) return hero_height(type);
    return monster_height(type);
}

float art_halfwidth(int hero, int type)
{
    if (hero) return 30;
    static const float m[NMON] = { 22, 26, 22, 28, 34, 60, 26 };
    return m[type];
}

/* ------------------------------------------------------------------ */
/* icons                                                                */
/* ------------------------------------------------------------------ */
static void icon_sword(float x, float y, float s, Col c, float a)
{
    g_line(x - 5 * s, y + 5 * s, x + 5 * s, y - 5 * s, 1.8f * s, c, a);
    g_line(x - 5 * s, y + 1 * s, x - 1 * s, y + 5 * s, 1.6f * s, c, a);
}
static void icon_flame(float x, float y, float s, Col c, float a)
{
    float p[] = { x - 4 * s, y + 5 * s, x + 4 * s, y + 5 * s, x + 4.5f * s, y - 1 * s, x + 1 * s, y - 6 * s, x - 0.5f * s, y - 1 * s, x - 3 * s, y - 3 * s, x - 4.5f * s, y + 1 * s };
    g_poly(p, 7, c, a);
}
static void icon_drop(float x, float y, float s, Col c, float a)
{
    g_disc(x, y + 2 * s, 3.6f * s, c, a);
    float p[] = { x - 3.3f * s, y + 1 * s, x + 3.3f * s, y + 1 * s, x, y - 6 * s };
    g_poly(p, 3, c, a);
}
static void icon_shield(float x, float y, float s, Col c, float a)
{
    float p[] = { x - 5 * s, y - 5 * s, x + 5 * s, y - 5 * s, x + 5 * s, y + 1 * s, x, y + 6 * s, x - 5 * s, y + 1 * s };
    g_poly(p, 5, c, a);
    g_line(x, y - 3.5f * s, x, y + 3.5f * s, 1.1f * s, INK, a);
}
static void icon_skull(float x, float y, float s, Col c, float a)
{
    g_disc(x, y - 1 * s, 4.6f * s, c, a);
    float j[] = { x - 2.6f * s, y + 2 * s, x + 2.6f * s, y + 2 * s, x + 2.2f * s, y + 5.5f * s, x - 2.2f * s, y + 5.5f * s };
    g_poly(j, 4, c, a);
    g_disc(x - 1.8f * s, y - 1 * s, 1.3f * s, INK, a);
    g_disc(x + 1.8f * s, y - 1 * s, 1.3f * s, INK, a);
}
static void icon_up(float x, float y, float s, Col c, float a)
{
    float p[] = { x, y - 6 * s, x + 5 * s, y, x + 2 * s, y, x + 2 * s, y + 5 * s, x - 2 * s, y + 5 * s, x - 2 * s, y, x - 5 * s, y };
    g_poly(p, 7, c, a);
}
static void icon_z(float x, float y, float s, Col c, float a)
{
    g_line(x - 4 * s, y - 4 * s, x + 4 * s, y - 4 * s, 1.6f * s, c, a);
    g_line(x + 4 * s, y - 4 * s, x - 4 * s, y + 4 * s, 1.6f * s, c, a);
    g_line(x - 4 * s, y + 4 * s, x + 4 * s, y + 4 * s, 1.6f * s, c, a);
}
static void icon_crack(float x, float y, float s, Col c, float a)
{
    g_line(x - 1 * s, y - 6 * s, x + 2 * s, y - 1 * s, 1.5f * s, c, a);
    g_line(x + 2 * s, y - 1 * s, x - 2 * s, y + 1 * s, 1.5f * s, c, a);
    g_line(x - 2 * s, y + 1 * s, x + 1 * s, y + 6 * s, 1.5f * s, c, a);
}
static void icon_plus(float x, float y, float s, Col c, float a)
{
    g_line(x - 5 * s, y, x + 5 * s, y, 2.4f * s, c, a);
    g_line(x, y - 5 * s, x, y + 5 * s, 2.4f * s, c, a);
}

void art_icon(int icon, float x, float y, Col c, float a)
{
    g_tf_reset();
    switch (icon) {
    case IC_ATTACK: icon_sword(x, y, 1.1f, c, a); break;
    case IC_MULTI:  icon_sword(x - 3, y, 0.95f, c, a); icon_sword(x + 4, y, 0.95f, c, a); break;
    case IC_BLOCK:  icon_shield(x, y, 1.1f, c, a); break;
    case IC_FIRE:   icon_flame(x, y, 1.1f, c, a); break;
    case IC_BLEED:  icon_drop(x, y, 1.1f, c, a); break;
    case IC_ROT:    icon_skull(x, y, 1.1f, c, a); break;
    case IC_BUFF:   icon_up(x, y, 1.1f, c, a); break;
    case IC_SUMMON: icon_skull(x - 3, y, 0.9f, c, a); icon_plus(x + 6, y - 3, 0.5f, c, a); break;
    case IC_DAZED:  icon_z(x, y, 1, c, a); break;
    case IC_HEAL:   icon_plus(x, y, 1, c, a); break;
    }
}

void art_cond(int cond, float x, float y, float a)
{
    g_tf_reset();
    const float s = 0.75f;
    switch (cond) {
    case C_SCORCH: icon_flame(x, y, s, ACC, a); break;
    case C_BLEED:  icon_drop(x, y, s, ACC, a); break;
    case C_ROT:    icon_skull(x, y, s, ACC, a); break;
    case C_DAZE:   icon_z(x, y, s, ACC, a); break;
    case C_CRACK:  icon_crack(x, y, s, ACC, a); break;
    case C_WARD:   icon_shield(x, y, s, BONE, a); break;
    case C_TAUNT:  g_line(x, y - 4, x, y + 1.5f, 2, BONE, a); g_disc(x, y + 4, 1.2f, BONE, a); break;
    case C_KINDLE: icon_up(x, y, s, ACC, a); break;
    }
}
