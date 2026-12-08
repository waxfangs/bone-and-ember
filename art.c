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
/* heroes                                                               */
/* ------------------------------------------------------------------ */
static void knight(float t)
{
    float sw = sinf(t * 1.7f) * 2;   /* the sword drifts a little */
    POLY(-12, 0, 12, 0, 10, -44, 15, -60, 0, -68, -15, -60, -10, -44);
    g_ellipse(0, -78, 9, 10, FIG, 1);
    g_line(-6, -79.5f, 6, -79.5f, 3, INK, 1);
    g_line(0, -60, 0, -6, 1.2f, INK, 1);
    g_line(-10, -44, 10, -44, 1, INK, 1);
    POLY(-28, -66, -14, -66, -14, -34, -21, -26, -28, -34);
    g_line(-21, -62, -21, -32, 1.4f, INK, 1);
    g_line(-26, -52, -16, -52, 1.4f, INK, 1);
    g_line(12, -40, 38 + sw * 0.3f, -104 + sw, 3, ACC, 1);
    g_line(6, -46, 18, -36, 2, FIG, 1);   /* crossguard */
    g_glow(25, -72, 26, ACC, 0.32f);
    g_glow(38 + sw * 0.3f, -104 + sw, 8, ACC, 0.9f);
}

static void rogue(float t)
{
    POLY(-11, 0, 11, 0, 13, -48, 0, -82, -13, -48);
    POLYC(INK, -6, -58, 6, -58, 0, -72);
    g_line(-5, -30, 5, -4, 1, INK, 1);
    g_line(5, -30, -5, -4, 1, INK, 1);
    g_line(-11, -46, 11, -46, 0.8f, INK, 0.8f);
    float bl = 0.6f + 0.4f * sinf(t * 3.3f);
    g_glow(-2.2f, -62, 2.6f, ACC, 1.0f);
    g_glow(2.2f, -62, 2.6f, ACC, 1.0f);
    g_line(12, -34, 26, -48, 1.8f, FIG, 1);
    g_line(-12, -34, -26, -48, 1.8f, FIG, 1);
    g_line(9, -37, 14, -32, 1.6f, FIG, 1);
    g_line(-9, -37, -14, -32, 1.6f, FIG, 1);
    g_glow(26, -48, 3, ACC, 0.6f * bl);
}

static void priest(float t)
{
    POLY(-15, 0, 15, 0, 9, -54, -9, -54);
    g_ellipse(0, -64, 9, 10, FIG, 1);
    g_line(-22, 0, -22, -92, 1.8f, FIG, 1);
    g_line(-1.5f, -46, -1.5f, -18, 3, INK, 1);
    g_line(-7, -36, 7, -36, 3, INK, 1);
    g_arc(0, -64, 9, 10, 200, 340, 1.5f, INK, 1);
    g_line(-26, -92, -18, -92, 1.4f, FIG, 1);
    float f = 0.9f + 0.1f * sinf(t * 5.3f);
    g_ring(-22, -98, 4, 5, 1.2f, FIG, 1);
    g_glow(-22, -98, 30 * f, WARM, 0.45f);
    g_glow(-22, -98, 6, WARM, 1.0f);
}

static void mage(float t)
{
    POLY(-17, 0, 17, 0, 10, -38, 8, -56, 2, -76, -4, -80, -8, -58, -11, -38);
    g_ellipse(1, -60, 5, 7, INK, 1);
    g_glow(-0.8f, -61, 2.2f, ACC, 1); g_glow(2.8f, -61, 2.2f, ACC, 1);
    g_line(-14, -14, 14, -14, 0.8f, INK, 0.7f);
    g_line(-10, -36, 10, -36, 1.2f, INK, 1);
    /* sleeve reaching forward, flame in the hand */
    g_line(6, -44, 20, -50, 5, FIG, 1);
    g_disc(21, -50, 2.5f, FIG, 1);
    float f = sinf(t * 8.3f) * 1.5f, g2 = sinf(t * 5.1f + 1);
    float fl[] = { 18, -54, 26, -54, 24.5f + g2, -63, 22 + f, -72, 19.5f - g2 * 0.5f, -62 };
    g_poly(fl, 5, ACC, 1);
    g_glow(22, -58, 22, ACC, 0.45f);
    g_glow(22, -57, 4, WARM, 1);
    for (int k = 0; k < 3; k++) {
        float ph = fmodf(t * 0.8f + k * 0.33f, 1.f);
        g_glow(22 + sinf(t * 3 + k * 2) * 4, -66 - ph * 22, 1.6f, ACC, 1 - ph);
    }
}

/* ------------------------------------------------------------------ */
/* the heroes you unlock                                                */
/* ------------------------------------------------------------------ */
static void ranger(float t)
{
    /* quiver on the back */
    g_line(-7, -56, -15, -86, 3.4f, FIG, 1);
    for (int k = 0; k < 3; k++) g_line(-15 + k * 2.f, -86 - k, -19 + k * 2.f, -94 - k, 1.2f, FIG, 1);
    /* long cloak and hood */
    POLY(-14, 0, 12, 0, 11, -44, 7, -64, 1, -82, -8, -70, -12, -46);
    g_ellipse(3, -64, 4.5f, 6.5f, INK, 1);
    g_glow(1.6f, -65, 2, ACC, 1); g_glow(4.8f, -65, 2, ACC, 1);
    g_line(-12, -20, 11, -20, 0.8f, INK, 0.7f);
    g_line(-2, -44, -4, -4, 1, INK, 0.6f);
    /* the bow, drawn */
    float pull = 2 + sinf(t * 1.5f) * 1.5f;
    g_arc(13, -50, 11, 28, -90, 90, 2.2f, FIG, 1);
    g_line(13, -78, 13 - pull, -50, 0.8f, FIG, 0.9f);
    g_line(13 - pull, -50, 13, -22, 0.8f, FIG, 0.9f);
    g_line(4, -55, 13, -50, 3, FIG, 1);
    g_line(13 - pull, -50, 31, -50, 1.3f, FIG, 1);
    float tip[] = { 31, -52.5f, 36, -50, 31, -47.5f };
    g_poly(tip, 3, ACC, 1);
    g_glow(33, -50, 6, ACC, 0.6f);
}

static void alchemist(float t)
{
    POLY(-13, 0, 13, 0, 9, -54, -9, -54);
    g_line(-11, -22, 11, -22, 0.8f, INK, 0.6f);
    g_line(-9, -50, 6, -12, 2.4f, INK, 0.8f);                 /* strap */
    float sat[] = { 2, -18, 14, -18, 14, -6, 2, -6 };
    g_poly(sat, 4, FIG, 1);
    g_line(2, -14, 14, -14, 0.8f, INK, 0.8f);
    g_ellipse(0, -62, 7, 8, FIG, 1);
    g_ring(-2.5f, -63, 2.6f, 2.6f, 1, INK, 1); g_ring(3.5f, -63, 2.6f, 2.6f, 1, INK, 1);
    g_glow(-2.5f, -63, 2.5f, ACC, 0.9f); g_glow(3.5f, -63, 2.5f, ACC, 0.9f);
    g_ellipse(1, -70, 17, 3.5f, FIG, 1);                       /* hat brim */
    POLY(-8, -71, 9, -71, 6, -86, -2, -90);
    g_line(-7, -74, 8, -74, 1.4f, INK, 0.8f);
    /* a glowing flask held out */
    g_line(6, -46, 18, -40, 3.4f, FIG, 1);
    g_line(21, -46, 21, -42, 2.4f, FIG, 1);
    g_disc(21, -36, 5.5f, ACC, 1);
    g_ring(21, -36, 5.5f, 5.5f, 1, FIG, 1);
    g_glow(21, -36, 16, ACC, 0.45f);
    for (int k = 0; k < 3; k++) {
        float ph = fmodf(t * 0.9f + k * 0.33f, 1.f);
        g_glow(21 + sinf(t * 3 + k) * 3, -46 - ph * 20, 1.8f, ACC, 1 - ph);
    }
}

static void bard(float t)
{
    POLY(-12, 0, 12, 0, 10, -48, -10, -48);
    g_line(-10, -26, 10, -26, 1, INK, 0.7f);
    g_line(0, -48, 0, -26, 0.8f, INK, 0.5f);
    g_ellipse(0, -58, 8, 9, FIG, 1);
    g_line(-3, -60, 5, -60, 1.6f, INK, 1);
    /* cap with a feather */
    POLY(-9, -64, 10, -64, 6, -72, -6, -72);
    float fw = sinf(t * 2) * 2;
    g_line(4, -70, -12, -86 + fw, 1.8f, ACC, 1);
    g_line(-2, -76, -6, -74 + fw * 0.5f, 1, ACC, 0.8f);
    g_line(-7, -80, -11, -78 + fw * 0.7f, 1, ACC, 0.8f);
    /* the lute */
    g_line(14, -42, 32, -66, 2.4f, FIG, 1);
    g_line(30, -64, 35, -70, 3, FIG, 1);
    g_ellipse(11, -36, 10, 9, FIG, 1);
    g_disc(12, -37, 2.6f, INK, 1);
    g_line(4, -40, 12, -30, 3, FIG, 1);                          /* strumming hand */
    /* notes drifting up */
    for (int k = 0; k < 2; k++) {
        float ph = fmodf(t * 0.5f + k * 0.5f, 1.f);
        float x = 24 + k * 8 + sinf(t * 2 + k) * 3, y = -52 - ph * 34;
        g_disc(x, y, 1.8f, ACC, 1 - ph);
        g_line(x + 1.6f, y, x + 1.6f, y - 6, 0.9f, ACC, 1 - ph);
    }
}

static void bonewright(float t)
{
    /* the staff, topped with a little skull */
    g_line(-20, 0, -20, -98, 2, FIG, 1);
    g_disc(-20, -104, 6, FIG, 1);
    g_disc(-22, -105, 1.5f, INK, 1); g_disc(-18, -105, 1.5f, INK, 1);
    g_glow(-20, -105, 14, ACC, 0.35f);
    for (int k = 0; k < 3; k++) g_line(-26, -92 + k * 4.f, -14, -92 + k * 4.f, 1, FIG, 0.9f);
    /* broad robe */
    POLY(-15, 0, 15, 0, 12, -50, 17, -66, 0, -72, -16, -66, -11, -50);
    for (int k = 0; k < 4; k++) g_line(-8, -62 + k * 6.f, 8, -62 + k * 6.f, 1.1f, INK, 0.8f);   /* ribs on the chest */
    g_line(0, -64, 0, -40, 1, INK, 0.8f);
    /* the skull mask */
    g_disc(0, -82, 9, FIG, 1);
    float jw[] = { -5, -75, 5, -75, 4, -70, -4, -70 };
    g_poly(jw, 4, FIG, 1);
    g_disc(-3.2f, -83, 2.4f, INK, 1); g_disc(3.2f, -83, 2.4f, INK, 1);
    g_glow(-3.2f, -83, 2.4f, ACC, 1); g_glow(3.2f, -83, 2.4f, ACC, 1);
    /* bone shards circling */
    for (int k = 0; k < 3; k++) {
        float an = t * 1.6f + k * 2.094f;
        float x = cosf(an) * 24, y = -44 + sinf(an) * 8;
        g_line(x - 3, y - 1, x + 3, y + 1, 2, FIG, sinf(an) > 0 ? 1 : 0.55f);
        g_glow(x, y, 4, ACC, 0.3f);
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

void art_hero(int cls, float x, float by, float t, float lean, float scale)
{
    g_tf(x, by, scale, lean);
    switch (cls) {
    case CL_KNIGHT: knight(t); break;
    case CL_ROGUE: rogue(t); break;
    case CL_PRIEST: priest(t); break;
    case CL_MAGE: mage(t); break;
    case CL_RANGER: ranger(t); break;
    case CL_ALCHEMIST: alchemist(t); break;
    case CL_BARD: bard(t); break;
    case CL_BONEWRIGHT: bonewright(t); break;
    }
    g_tf_reset();
}

/* ------------------------------------------------------------------ */
/* monsters (they face left)                                            */
/* ------------------------------------------------------------------ */
static void skeleton(float t)
{
    float j = sinf(t * 2.1f) * 1.5f;
    g_ring(0, -82, 10, 10, 1.7f, FIG, 1);
    g_line(-6, -73 + j * 0.3f, 6, -73 + j * 0.3f, 1.2f, FIG, 1);   /* jaw */
    for (int k = 0; k < 5; k++) g_line(-11 + k * 0.8f, -64 + k * 7.f, 11 - k * 0.8f, -64 + k * 7.f, 1.4f, FIG, 1);
    g_line(0, -72, 0, -26, 1.7f, FIG, 1);
    g_line(-8, -28, 8, -28, 1.5f, FIG, 1);
    g_line(-5, -27, -9, 0, 1.7f, FIG, 1);
    g_line(5, -27, 9, 0, 1.7f, FIG, 1);
    g_line(-11, -62, -24, -42 + j, 1.5f, FIG, 1);
    g_line(11, -62, 18, -44, 1.5f, FIG, 1);
    g_line(-24, -42 + j, -30, -102 + j, 2.2f, FIG, 0.85f);
    g_line(-29, -50 + j, -19, -48 + j, 1.6f, FIG, 0.85f);
    g_glow(-4, -83, 3, ACC, 1); g_glow(4, -83, 3, ACC, 1);
}

static void rat(float t)
{
    float b = fabsf(sinf(t * 6)) * 1.5f;
    g_ellipse(2, -11 - b, 17, 9, FIG, 1);
    float hd[] = { -12, -18 - b, -28, -10 - b, -12, -4 - b };
    g_poly(hd, 3, FIG, 1);
    g_ellipse(-11, -19 - b, 3.5f, 4, FIG, 1);
    g_ellipse(-5, -20 - b, 3.5f, 4, FIG, 1);
    g_line(18, -10 - b, 30, -16, 1.4f, FIG, 1);
    g_line(30, -16, 38, -10 + sinf(t * 4) * 3, 1.2f, FIG, 1);
    g_line(-6, -4, -8, 0, 1.6f, FIG, 1);
    g_line(10, -4, 12, 0, 1.6f, FIG, 1);
    g_line(-2, -12 - b, 10, -12 - b, 0.9f, INK, 0.8f);
    g_glow(-20, -12, 2.6f, ACC, 1);
}

static void wraith(float t)
{
    float h = sinf(t * 1.6f) * 3 - 6;   /* it floats */
    float p[] = { -20, -6 + h, -12, -18 + h, -4, -2 + h, 4, -18 + h, 12, -2 + h, 20, -14 + h, 16, -70 + h, 0, -98 + h, -16, -70 + h };
    for (int i = 1; i < 18; i += 2) p[i] += sinf(t * 3 + i) * 1.2f;
    g_outline(p, 9, 1.6f, FIG, 1);
    for (int k = 0; k < 6; k++) g_line(-12 + k * 4.f, -66 + h, -16 + k * 6.f, -20 + h, 0.6f, FIG, 0.4f);
    g_glow(-5, -74 + h, 3, ACC, 1); g_glow(5, -74 + h, 3, ACC, 1);
    /* the candle on its head */
    float c[] = { -3, -98 + h, 3, -98 + h, 3, -110 + h, -3, -110 + h };
    g_poly(c, 4, FIG, 1);
    float f = sinf(t * 9) * 1.2f;
    float fl[] = { -2.5f, -111 + h, 2.5f, -111 + h, 0.5f + f, -120 + h };
    g_poly(fl, 3, ACC, 1);
    g_glow(0, -113 + h, 16, ACC, 0.5f);
    g_glow(0, -113 + h, 3, WARM, 1);
}

static void ghoul(float t)
{
    float br = sinf(t * 1.3f) * 1.5f;
    g_ellipse(-2, -28, 24, 28 + br * 0.5f, FIG, 1);
    g_ellipse(-20, -58 + br, 14, 14, FIG, 1);
    g_arc(-2, -28, 24, 28, 200, 300, 1.4f, INK, 1);
    g_line(-30, -52 + br, -12, -51 + br, 1.6f, INK, 1);
    for (int k = 0; k < 4; k++) g_line(-28 + k * 5.f, -52 + br, -27 + k * 5.f, -49 + br, 0.8f, INK, 1);
    g_line(-22, -26, -36, -12, 2.2f, FIG, 1);
    g_line(-36, -12, -42, -10, 1.4f, FIG, 1); g_line(-36, -12, -40, -6, 1.4f, FIG, 1);
    g_line(8, -8, 4, 0, 3, FIG, 1); g_line(-10, -6, -12, 0, 3, FIG, 1);
    for (int k = 0; k < 3; k++) g_line(4 + k * 5.f, -40, 2 + k * 5.f, -20, 0.8f, INK, 0.6f);
    g_glow(-26, -60 + br, 3, ACC, 1); g_glow(-16, -60 + br, 3, ACC, 1);
}

static void kiln(float t)
{
    float f = 0.8f + 0.2f * sinf(t * 6.1f);
    POLY(-20, 0, 20, 0, 18, -46, 24, -62, 14, -74, -14, -74, -24, -62, -18, -46);
    POLY(-11, -74, 11, -74, 12, -96, 0, -104, -12, -96);
    g_line(-8, -88, 4, -88, 3, INK, 1);
    g_glow(-6, -88, 2.4f, ACC, 1); g_glow(2, -88, 2.4f, ACC, 1);
    g_line(-4, -104, -4, -114, 4, FIG, 1);   /* chimney */
    for (int k = 0; k < 3; k++) {
        float ph = fmodf(t * 0.6f + k * 0.33f, 1.f);
        g_disc(-4 + sinf(t + k) * 3 - ph * 6, -118 - ph * 26, 2 + ph * 3, DIMBONE, 0.35f * (1 - ph));
    }
    /* the furnace in its chest */
    float gr[] = { -10, -64, 10, -64, 9, -46, -9, -46 };
    g_poly(gr, 4, INK, 1);
    g_glow(0, -55, 24 * f, ACC, 0.4f);
    float in[] = { -8, -62, 8, -62, 7, -48, -7, -48 };
    g_poly(in, 4, ACC, 0.85f * f);
    for (int k = 0; k < 4; k++) g_line(-6 + k * 4.f, -63, -6 + k * 4.f, -47, 1.2f, INK, 1);
    g_line(-18, -40, 18, -40, 1, INK, 0.8f);
    g_line(0, -40, 0, -4, 1, INK, 0.8f);
    /* the war hammer, held high */
    g_line(-20, -60, -30, -54, 4, FIG, 1);
    g_line(-24, -46, -58, -102, 3, FIG, 1);
    float hd[] = { -49.6f, -115.1f, -42.4f, -103.1f, -66.4f, -88.9f, -73.6f, -100.9f };
    g_poly(hd, 4, FIG, 1);
    g_line(-66.4f, -88.9f, -73.6f, -100.9f, 1.6f, ACC, 0.9f);
    g_line(-51, -108, -64, -100, 1.1f, INK, 1);
}

static void spline(const float *cx, const float *cy, int n, float u, float *x, float *y)
{
    float f = u * (n - 1);
    int i = (int)f; if (i > n - 2) i = n - 2;
    float t = f - i, t2 = t * t, t3 = t2 * t;
    int i0 = i > 0 ? i - 1 : 0, i3 = i + 2 < n ? i + 2 : n - 1;
    *x = 0.5f * ((2 * cx[i]) + (-cx[i0] + cx[i + 1]) * t + (2 * cx[i0] - 5 * cx[i] + 4 * cx[i + 1] - cx[i3]) * t2 + (-cx[i0] + 3 * cx[i] - 3 * cx[i + 1] + cx[i3]) * t3);
    *y = 0.5f * ((2 * cy[i]) + (-cy[i0] + cy[i + 1]) * t + (2 * cy[i0] - 5 * cy[i] + 4 * cy[i + 1] - cy[i3]) * t2 + (-cy[i0] + 3 * cy[i] - 3 * cy[i + 1] + cy[i3]) * t3);
}

static void wyrm(float t)
{
    /* the body coils on the floor and rises into an S; the skull looks left at the party */
    float s1 = sinf(t * 1.3f), s2 = sinf(t * 1.3f + 1.2f);
    float cx[8] = { 58, 34, 0, -14, 6, 30, 16, -12 };
    float cy[8] = { -6, -4, -8, -34, -58, -82, -110, -120 };
    cx[4] += s1 * 4; cx[5] += s2 * 5; cx[6] += s1 * 4; cx[7] += s2 * 3;
    cy[6] += s2 * 3; cy[7] += s1 * 3;
    const int N = 26;
    float px[26], py[26], pr[26];
    for (int i = 0; i < N; i++) {
        float u = (float)i / (N - 1);
        spline(cx, cy, 8, u, &px[i], &py[i]);
        pr[i] = 3.5f + 7.5f * sinf(fminf(1, u * 1.25f) * 1.5708f);
    }
    /* ribs: curved bones hanging from the middle of the body */
    for (int i = 6; i < N - 5; i += 2) {
        float dx = px[i + 1] - px[i - 1], dy = py[i + 1] - py[i - 1], l = sqrtf(dx * dx + dy * dy) + 1e-3f;
        float nx = dy / l, ny = -dx / l;           /* one side */
        float len = 9 + pr[i] * 1.3f;
        for (int sd = -1; sd <= 1; sd += 2) {
            float ex = px[i] + nx * len * sd, ey = py[i] + ny * len * sd;
            float mx = (px[i] + ex) / 2 + dx / l * 4, my = (py[i] + ey) / 2 + dy / l * 4 + 3;
            g_line(px[i], py[i], mx, my, 1.6f, FIG, sd > 0 ? 0.95f : 0.6f);
            g_line(mx, my, ex, ey + 3, 1.3f, FIG, sd > 0 ? 0.95f : 0.6f);
        }
    }
    for (int i = 0; i < N - 1; i++) {
        g_disc(px[i], py[i], pr[i], FIG, 1);
        g_disc(px[i], py[i], pr[i] * 0.32f, INK, 1);
    }
    /* the skull */
    float hx = px[N - 1] + 4, hy = py[N - 1];
    float jaw = 3 + s1 * 3;
    float sk[] = { hx + 12, hy - 10, hx - 2, hy - 18, hx - 26, hy - 12, hx - 44, hy - 4, hx - 44, hy + 3, hx - 20, hy + 4, hx + 12, hy + 8 };
    g_poly(sk, 7, FIG, 1);
    float jw[] = { hx + 8, hy + 7, hx - 40, hy + 6 + jaw, hx - 38, hy + 12 + jaw, hx + 6, hy + 16 };
    g_poly(jw, 4, FIG, 1);
    for (int k = 0; k < 5; k++) g_line(hx - 37 + k * 6.f, hy + 3, hx - 36 + k * 6.f, hy + 8, 1, INK, 1);
    g_line(hx - 42, hy - 1, hx - 30, hy - 1, 1, INK, 0.8f);
    g_ellipse(hx - 12, hy - 7, 6, 4, INK, 1);
    g_glow(hx - 12, hy - 7, 10, ACC, 0.8f);
    g_glow(hx - 12, hy - 7, 3, (Col){ 255, 226, 160 }, 1);
    g_line(hx + 6, hy - 12, hx + 20, hy - 30, 2.6f, FIG, 1);   /* horns */
    g_line(hx - 2, hy - 16, hx + 6, hy - 36, 2.6f, FIG, 1);
    g_glow(hx - 34, hy + 4, 22, ACC, 0.22f + 0.1f * sinf(t * 4));
}

static void mimic(float t)
{
    float o = 4 + sinf(t * 2.3f) * 3;   /* the lid breathes */
    /* the chest body */
    float bd[] = { -24, 0, 24, 0, 24, -26, -24, -26 };
    g_poly(bd, 4, FIG, 1);
    g_line(-24, -13, 24, -13, 1, INK, 0.7f);
    g_line(-14, 0, -14, -26, 1.4f, INK, 0.8f);
    g_line(14, 0, 14, -26, 1.4f, INK, 0.8f);
    /* the lid, tipped open */
    float ld[] = { -26, -30 - o, 22, -28, 24, -34, -24, -44 - o };
    g_poly(ld, 4, FIG, 1);
    g_line(-14, -40 - o * 0.8f, 12, -32, 1.2f, INK, 0.8f);
    /* the mouth: dark, teeth, a tongue */
    float mo[] = { -24, -27, 23, -27, 21, -29, -24, -29 - o };
    g_poly(mo, 4, INK, 1);
    for (int k = 0; k < 6; k++) {
        float x = -21 + k * 7.5f;
        float tt[] = { x - 2.5f, -26.5f, x + 2.5f, -26.5f, x, -21.5f };
        g_poly(tt, 3, FIG, 1);
    }
    g_line(-20, -26, -30, -14 + sinf(t * 4) * 3, 2.4f, ACC, 0.9f);
    g_glow(-10, -34 - o * 0.6f, 3, ACC, 1);
    g_glow(-2, -33 - o * 0.5f, 3, ACC, 1);
    g_glow(-6, -30, 18, ACC, 0.25f);
}

void art_monster(int type, float x, float by, float t, float lean, float scale)
{
    g_tf(x, by, scale, lean);
    switch (type) {
    case M_RATTLEBONES: skeleton(t); break;
    case M_RAT: g_tf(x, by, scale * 1.15f, lean); rat(t); break;
    case M_WRAITH: wraith(t); break;
    case M_GHOUL: ghoul(t); break;
    case M_KILN: kiln(t); break;
    case M_WYRM: wyrm(t); break;
    case M_MIMIC: mimic(t); break;
    }
    g_tf_reset();
}

float art_top(int hero, int type)
{
    if (hero) { static const float h[NCLASS] = { 104, 84, 100, 82, 94, 90, 86, 110 }; return h[type]; }
    static const float m[NMON] = { 100, 28, 118, 74, 112, 150, 52 };
    return m[type];
}

float art_halfwidth(int hero, int type)
{
    if (hero) return 24;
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
