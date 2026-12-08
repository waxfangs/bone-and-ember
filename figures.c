/* Bone and Ember - the heroes.
 * Each hero is drawn from rounded shapes, then lit like carved bone by the torches.
 * That lighting is too heavy to do every frame on the Brick, so every pose is drawn
 * once at start-up into a small picture (a sprite) and the game just copies those.
 * Glows (fire, eyes, lanterns) are kept as a list and added live, so they still flicker. */
#include "art.h"
#include "game.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

#define NIDLE 16          /* frames in the idle loop */
#define NATK 5            /* frames from wind-up to strike */
#define MAXGLOW 10
#define NFIG (NCLASS + NMON)

typedef struct { float x, y, r, a; Col c; } Glow;
typedef struct { uint32_t *px; Glow g[MAXGLOW]; int ng; } Frame;
static Frame frames[NFIG][NIDLE + NATK];
static float fig_top[NFIG];       /* height in pixels, as drawn */

static Col F, D, A, W;     /* bone, dark, accent, warm: all white while drawing the silhouette */
static const Col ACC0 = { 255, 118, 36 }, WARM0 = { 255, 226, 160 };

/* ---------------- shapes ---------------- */
static void limb2(float x0, float y0, float x1, float y1, float x2, float y2, float w0, float w1)
{
    g_line(x0, y0, x1, y1, w0 + 1.6f, D, 1); g_line(x1, y1, x2, y2, w1 + 1.6f, D, 1);
    g_line(x0, y0, x1, y1, w0, F, 1); g_line(x1, y1, x2, y2, w1, F, 1);
    g_disc(x1, y1, (w0 < w1 ? w0 : w1) * 0.5f, F, 1);
}
static void blob(float x, float y, float rx, float ry)
{
    g_ellipse(x, y, rx + 0.8f, ry + 0.8f, D, 1);
    g_ellipse(x, y, rx, ry, F, 1);
}
static void shape(const float *p, int n)
{
    g_outline(p, n, 1.6f, D, 1);
    g_poly(p, n, F, 1);
}
static void bone(float x0, float y0, float x1, float y1, float w)
{
    g_line(x0, y0, x1, y1, w + 1.6f, D, 1);
    g_disc(x0, y0, w * 0.75f + 0.8f, D, 1); g_disc(x1, y1, w * 0.75f + 0.8f, D, 1);
    g_line(x0, y0, x1, y1, w, F, 1);
    g_disc(x0, y0, w * 0.75f, F, 1); g_disc(x1, y1, w * 0.75f, F, 1);    /* knobbly ends */
}
#define SHP(...) do { float p_[] = { __VA_ARGS__ }; shape(p_, (int)(sizeof(p_) / sizeof(float) / 2)); } while (0)

/* p: idle phase 0..2pi (one breath); atk: 0 = resting, 1 = striking */
static void knight(float p, float atk)
{
    float br = sinf(p) * 0.7f, cape = sinf(p + 1.2f) * 2.2f;
    { float c[] = { -9, -78 + br, 6, -80 + br, 3, -62, -2, -38, -8, -10, -16 + cape * 0.5f, -3, -26 + cape, -6, -29 + cape, -24, -26, -46, -20, -64 };
      shape(c, 10);
      g_line(-21 + cape * 0.7f, -8, -18, -54, 0.8f, D, 0.7f); g_line(-13 + cape * 0.4f, -6, -12, -58, 0.8f, D, 0.7f); }
    limb2(3, -44, 6, -24, 6, -6, 8.5f, 7.5f); blob(9, -3, 7, 3.6f);
    limb2(-4, -44, -8, -24, -9, -6, 9, 8); blob(-6, -3, 7.5f, 3.8f);
    blob(-8, -24, 3.6f, 3.2f); blob(6, -24, 3.4f, 3);
    blob(0, -47, 11, 7);
    SHP(-12, -48, 12, -48, 14, -38, 10, -28, 4, -32, 0, -27, -4, -32, -10, -28, -14, -38);
    blob(0, -64 + br, 13.5f, 15);
    g_line(-12, -49, 12, -49, 2.2f, D, 1); g_disc(0, -49, 1.8f, A, 1);
    g_arc(0, -64 + br, 9, 10, 200, 340, 0.8f, D, 0.6f);
    blob(1, -87 + br, 8.5f, 10);
    g_line(-3, -88 + br, 8.5f, -88 + br, 2.2f, D, 1);
    for (int k = 0; k < 3; k++) g_disc(6 - k * 2.6f, -82 + br, 0.7f, D, 1);
    { float cr[] = { -2, -96 + br, 3, -97 + br, -4, -105 + br, -12, -102 + br + sinf(p * 2) }; g_poly(cr, 4, A, 1); g_glow(-4, -101 + br, 6, A, 0.35f); }
    float a = 1.0f + atk * 1.1f;
    float ex = 15 + atk * 2, ey = -58 + br - atk * 14;
    float hx = ex + 9 - atk * 10, hy = ey + 2 - atk * 14;
    blob(13, -72 + br, 7, 5.5f);
    limb2(13, -69 + br, ex, ey, hx, hy, 7, 6.2f);
    float bx = hx + cosf(a) * 44, by = hy - sinf(a) * 44;
    g_line(hx, hy, bx, by, 3, A, 1);
    g_line(hx, hy, bx, by, 1, W, 0.7f);
    g_line(hx - sinf(a) * 6, hy - cosf(a) * 6, hx + sinf(a) * 6, hy + cosf(a) * 6, 2.4f, F, 1);
    blob(hx, hy, 3.4f, 3.4f);
    g_glow((hx + bx) / 2, (hy + by) / 2, 24, A, 0.25f);
    g_glow(bx, by, 6, A, 0.9f);
    if (atk > 0.5f) { g_arc(hx, hy, 48, 48, -125, -45, 2, A, (atk - 0.5f) * 1.2f); g_arc(hx, hy, 42, 42, -115, -55, 1, A, atk - 0.5f); }
    blob(-12, -72 + br, 7, 5.5f);
    { float s[24]; int n = 0;
      for (int k = 0; k <= 6; k++) { float u = k / 6.f; s[n++] = -31 + u * 18; s[n++] = -72 + sinf(u * 3.14159f) * -2.5f; }
      s[n++] = -13; s[n++] = -56; s[n++] = -16; s[n++] = -44; s[n++] = -22; s[n++] = -35; s[n++] = -28; s[n++] = -44; s[n++] = -31; s[n++] = -56;
      shape(s, n / 2);
      g_line(-22, -68, -22, -42, 2, A, 0.9f); g_line(-28, -59, -16, -59, 2, A, 0.9f);
      g_glow(-22, -59, 9, A, 0.22f); }
}

static void rogue(float p, float atk)
{
    float br = sinf(p) * 0.7f, sc = sinf(p * 2) * 2.5f;
    float L = atk * 9;
    { float s[] = { -1, -70 + br, 3, -65 + br, -12, -61 + sc * 0.5f, -26, -55 + sc * 1.3f, -23, -60 + sc, -11, -66 + sc * 0.5f };
      g_poly(s, 6, A, 0.95f); }
    limb2(-2, -36, -10, -20, -14, -4, 8.5f, 7); blob(-12, -2.5f, 6.5f, 3);
    limb2(4, -36, 14 + L * 0.5f, -22, 12 + L, -4, 9, 7.5f); blob(15 + L, -2.5f, 7, 3.2f);
    { float c[] = { -8, -36, 8, -36, 13 + L * 0.6f, -50, 12 + L, -66 + br, 2 + L, -70 + br, -8 + L * 0.3f, -62 + br, -12, -48 };
      shape(c, 7); }
    { float hem[] = { -12, -40, 12, -40, 13, -30, 8, -33, 4, -27, 0, -32, -4, -26, -8, -32, -13, -30 }; shape(hem, 9); }
    g_line(-10, -40, 12, -40, 2, D, 1);
    blob(-6, -38, 3, 3.2f);
    blob(9 + L, -76 + br, 9, 9.5f);
    { float pk[] = { 2 + L, -82 + br, 10 + L, -86 + br, 4 + L, -92 + br }; g_poly(pk, 3, F, 1); }
    g_ellipse(13 + L, -75 + br, 4.5f, 5.5f, D, 1);
    g_glow(11.8f + L, -76 + br, 2, A, 1); g_glow(14.6f + L, -76 + br, 2, A, 1);
    float hx = 20 + L * 1.6f, hy = -56 + br + atk * 4;
    limb2(6 + L, -64 + br, 14 + L, -58 + br, hx, hy, 6.5f, 5.6f);
    blob(hx, hy, 2.8f, 2.8f);
    g_line(hx + 2, hy - 1, hx + 15, hy - 4, 2, F, 1);
    g_line(hx + 7, hy - 2, hx + 15, hy - 4, 1.3f, A, 1);
    g_glow(hx + 15, hy - 4, 4, A, 0.8f);
    if (atk > 0.5f) for (int k = 0; k < 3; k++) g_line(hx + 20, hy - 10 + k * 6, hx + 32, hy - 12 + k * 6, 1.2f, A, (atk - 0.5f) * 1.6f);
    limb2(-2 + L * 0.4f, -62 + br, -9, -52, -6, -44, 6, 5.4f);
    g_line(-6, -44, -4, -34, 1.8f, F, 1);
}

static void priest(float p, float atk)
{
    float br = sinf(p) * 0.7f, lift = atk * 10;
    g_line(-22, 0, -22, -96 - lift, 2.2f, D, 1); g_line(-22, 0, -22, -96 - lift, 1.4f, F, 1);
    blob(-22, -102 - lift, 4, 5);
    g_ellipse(-22, -102 - lift, 2.2f, 3, W, 1);
    g_glow(-22, -102 - lift, 30 + atk * 12, W, 0.4f + atk * 0.2f);
    SHP(-9, -76 + br, 9, -76 + br, 12, -50, 15, -20, 17, 0, -17, 0, -15, -20, -12, -50);
    g_line(-1, -60, -3, -4, 0.8f, D, 0.5f); g_line(7, -50, 9, -4, 0.8f, D, 0.4f);
    g_line(-11, -46, 11, -46, 2, D, 1);
    g_line(4, -46, 6, -34, 1.2f, D, 0.8f);
    g_line(0, -70 + br, 0, -56 + br, 2.2f, A, 1); g_line(-4, -65 + br, 4, -65 + br, 2.2f, A, 1);
    g_glow(0, -63 + br, 7, A, 0.3f);
    limb2(-8, -72 + br, -16, -60, -21, -66 - lift * 0.5f, 6, 5.4f);
    blob(-21, -66 - lift * 0.5f, 2.6f, 2.6f);
    limb2(8, -72 + br, 15, -60 + br - atk * 8, 18, -66 + br - atk * 14, 6, 5.4f);
    blob(18, -67 + br - atk * 14, 2.6f, 2.6f);
    /* a cowl drawn back, so the face shows */
    SHP(-10, -76 + br, -11, -86 + br, -6, -93 + br, 0, -94 + br, -1, -84 + br, -2, -76 + br);
    blob(2, -84 + br, 6.5f, 7.5f);
    g_line(2, -86 + br, 7, -86 + br, 1.2f, D, 0.9f);
    g_line(5, -80 + br, 7, -80 + br, 0.9f, D, 0.6f);
}

static void mage(float p, float atk)
{
    float br = sinf(p) * 0.7f, f = sinf(p * 4) * 1.5f, reach = atk * 6;
    SHP(-8, -70 + br, 8, -70 + br, 11, -44, 16, -12, 19, 0, -19, 0, -15, -14, -11, -44);
    g_line(-2, -56, -5, -4, 0.8f, D, 0.5f); g_line(6, -48, 9, -4, 0.8f, D, 0.45f);
    g_line(-11, -42, 11, -42, 1.6f, D, 1);
    SHP(-9, -70 + br, -10, -82 + br, -4, -92 + br, 2, -98 + br, 6, -90 + br, 11, -80 + br, 10, -70 + br);
    g_ellipse(4, -78 + br, 4.5f, 6, D, 1);
    g_glow(2.6f, -79 + br, 2, A, 1); g_glow(5.8f, -79 + br, 2, A, 1);
    limb2(-6, -66 + br, -11, -54, -8, -46, 6, 5.5f);
    float hx = 22 + reach, hy = -56 + br - atk * 6;
    limb2(7, -66 + br, 14, -58 + br, hx, hy, 6.5f, 6);
    blob(hx + 1, hy, 2.6f, 2.6f);
    float fl[] = { hx - 2, hy - 3, hx + 5, hy - 3, hx + 4 + f * 0.6f, hy - 12, hx + 1.5f + f, hy - 20 - atk * 6, hx - 1 - f * 0.4f, hy - 11 };
    g_poly(fl, 5, A, 1);
    float in[] = { hx, hy - 3, hx + 3, hy - 3, hx + 1.5f + f * 0.3f, hy - 10 };
    g_poly(in, 3, W, 1);
    g_glow(hx + 1.5f, hy - 8, 22 + atk * 10, A, 0.45f);
}

static void ranger(float p, float atk)
{
    float br = sinf(p) * 0.7f, pull = 2 + atk * 7 + sinf(p) * 0.8f;
    g_line(-6, -62 + br, -14, -84 + br, 4.4f, D, 1); g_line(-6, -62 + br, -14, -84 + br, 3.2f, F, 1);
    for (int k = 0; k < 3; k++) g_line(-14 + k * 2.f, -84 + br - k, -17 + k * 2.f, -91 + br - k, 1.2f, F, 1);
    limb2(-3, -38, -7, -20, -8, -6, 7.5f, 6.5f); blob(-6, -3, 6.5f, 3.4f);
    limb2(4, -38, 9, -20, 9, -6, 8, 7); blob(12, -3, 6.5f, 3.4f);
    SHP(-8, -72 + br, 8, -72 + br, 11, -50, 12, -28, 6, -24, 2, -34, -2, -26, -10, -22, -13, -40);
    g_line(-11, -44, 11, -44, 1.6f, D, 1);
    SHP(-7, -72 + br, -8, -84 + br, -2, -92 + br, 6, -90 + br, 11, -80 + br, 9, -72 + br);
    g_ellipse(5, -80 + br, 4, 5.5f, D, 1);
    g_glow(3.8f, -81 + br, 1.8f, A, 1); g_glow(6.6f, -81 + br, 1.8f, A, 1);
    float bxp = 20;
    g_arc(bxp, -58 + br, 10, 26, -90, 90, 3, D, 1); g_arc(bxp, -58 + br, 10, 26, -90, 90, 2, F, 1);
    g_line(bxp, -84 + br, bxp - pull, -58 + br, 0.8f, F, 0.9f); g_line(bxp - pull, -58 + br, bxp, -32 + br, 0.8f, F, 0.9f);
    limb2(6, -68 + br, 14, -62 + br, bxp + 9, -58 + br, 6, 5.4f);
    limb2(-4, -68 + br, 2, -60 + br, bxp - pull, -58 + br, 6, 5.2f);
    g_line(bxp - pull, -58 + br, bxp + 22, -58 + br, 1.3f, F, 1);
    float tip[] = { bxp + 22, -60.5f + br, bxp + 27, -58 + br, bxp + 22, -55.5f + br };
    g_poly(tip, 3, A, 1);
    g_glow(bxp + 24, -58 + br, 6, A, 0.6f);
}

static void alchemist(float p, float atk)
{
    float br = sinf(p) * 0.7f;
    limb2(-3, -34, -6, -18, -6, -6, 7.5f, 6.5f); blob(-4, -3, 6, 3.2f);
    limb2(4, -34, 8, -18, 8, -6, 7.5f, 6.5f); blob(11, -3, 6, 3.2f);
    SHP(-9, -70 + br, 9, -70 + br, 12, -48, 14, -22, 4, -24, 0, -30, -4, -24, -14, -22, -12, -48);
    g_line(-11, -46, 11, -46, 1.8f, D, 1);
    g_line(-8, -68 + br, 8, -38, 2.2f, D, 0.85f);
    SHP(4, -34, 15, -34, 16, -22, 4, -22);
    blob(1, -78 + br, 7.5f, 8);
    g_ring(-1.5f, -79 + br, 2.6f, 2.6f, 1.2f, D, 1); g_ring(4.5f, -79 + br, 2.6f, 2.6f, 1.2f, D, 1);
    g_glow(-1.5f, -79 + br, 2.4f, A, 0.9f); g_glow(4.5f, -79 + br, 2.4f, A, 0.9f);
    g_ellipse(1, -86 + br, 17.5f, 4, D, 1); g_ellipse(1, -86 + br, 16.5f, 3, F, 1);
    SHP(-7, -87 + br, 8, -87 + br, 6, -100 + br, -1, -104 + br, -6, -98 + br);
    g_line(-6, -90 + br, 7, -90 + br, 1.4f, D, 0.9f);
    limb2(-6, -66 + br, -11, -54, -9, -46, 6, 5.4f);
    float hx = 18 + atk * 4, hy = -54 + br - atk * 16;
    limb2(7, -66 + br, 14, -58 + br, hx, hy, 6, 5.4f);
    g_line(hx + 2, hy - 8, hx + 2, hy - 4, 2.6f, F, 1);
    g_disc(hx + 2, hy + 1, 5.5f, D, 1); g_disc(hx + 2, hy + 1, 4.6f, A, 1);
    g_glow(hx + 2, hy + 1, 16, A, 0.45f);
    for (int k = 0; k < 3; k++) { float ph = fmodf(p / 6.2832f + k * 0.33f, 1.f); g_glow(hx + 2 + sinf(p + k * 2) * 3, hy - 10 - ph * 18, 1.6f, A, 1 - ph); }
}

static void bard(float p, float atk)
{
    float br = sinf(p) * 0.7f, fw = sinf(p + 2) * 2;
    limb2(-3, -38, -6, -20, -7, -6, 7, 6); blob(-5, -3, 6, 3.2f);
    limb2(4, -38, 8, -20, 9, -6, 7, 6); blob(12, -3, 6, 3.2f);
    SHP(-9, -70 + br, 9, -70 + br, 12, -50, 13, -34, 6, -30, 0, -34, -6, -30, -13, -34, -12, -50);
    g_line(-11, -46, 11, -46, 1.8f, D, 1);
    g_line(0, -68 + br, 0, -48, 0.8f, D, 0.5f);
    blob(1, -79 + br, 7.5f, 8);
    g_line(2, -79 + br, 7, -79 + br, 1.3f, D, 0.9f);
    SHP(-8, -84 + br, 9, -84 + br, 7, -91 + br, -6, -91 + br);
    g_line(4, -90 + br, -12, -104 + br + fw, 2, A, 1);
    g_line(-4, -96 + br, -8, -94 + br + fw * 0.5f, 1.1f, A, 0.8f);
    g_line(-8, -100 + br, -12, -98 + br + fw * 0.7f, 1.1f, A, 0.8f);
    /* the lute across the body, its neck up and forward */
    g_line(16, -54, 34, -78, 3.2f, D, 1); g_line(16, -54, 34, -78, 2.2f, F, 1);
    g_line(32, -76, 37, -82, 3.6f, F, 1);
    blob(12, -48, 10, 9);
    g_disc(13, -49, 2.6f, D, 1);
    /* the far hand on the neck, the near hand strumming */
    blob(28, -71, 2.6f, 2.6f);
    float st = atk * 6 + sinf(p * 3) * 1.5f;
    limb2(7, -66 + br, 14, -58 + br, 10 + st * 0.3f, -46 + st, 6, 5.2f);
    int nn = 2 + (int)(atk * 2);
    for (int k = 0; k < nn; k++) {
        float ph = fmodf(p / 6.2832f + k * 0.4f, 1.f);
        float x = 26 + k * 8 + sinf(p + k) * 3, y = -60 - ph * 36;
        g_disc(x, y, 1.9f, A, 1 - ph); g_line(x + 1.7f, y, x + 1.7f, y - 7, 0.9f, A, 1 - ph);
    }
}

static void bonewright(float p, float atk)
{
    float br = sinf(p) * 0.7f, raise = atk * 12;
    g_line(-20, 0, -20, -100 - raise, 2.8f, D, 1); g_line(-20, 0, -20, -100 - raise, 1.8f, F, 1);
    blob(-20, -106 - raise, 6, 6);
    g_disc(-22.2f, -107 - raise, 1.5f, D, 1); g_disc(-17.8f, -107 - raise, 1.5f, D, 1);
    g_glow(-20, -107 - raise, 14 + atk * 8, A, 0.35f + atk * 0.2f);
    for (int k = 0; k < 3; k++) g_line(-26, -94 + k * 4.f - raise, -14, -94 + k * 4.f - raise, 1.2f, F, 0.9f);
    SHP(-11, -76 + br, 11, -76 + br, 16, -70 + br, 14, -44, 17, -14, 18, 0, -18, 0, -16, -16, -13, -44, -16, -70 + br);
    for (int k = 0; k < 4; k++) g_line(-7, -68 + br + k * 6.f, 7, -68 + br + k * 6.f, 1.2f, D, 0.8f);
    g_line(0, -70 + br, 0, -44, 1, D, 0.7f);
    g_line(-14, -40, 14, -40, 1.8f, D, 1);
    blob(1, -87 + br, 9, 9.5f);
    SHP(-4, -80 + br, 6, -80 + br, 5, -75 + br, -3, -75 + br);
    g_disc(-2.4f, -88 + br, 2.5f, D, 1); g_disc(4.4f, -88 + br, 2.5f, D, 1);
    g_glow(-2.4f, -88 + br, 2.4f, A, 1); g_glow(4.4f, -88 + br, 2.4f, A, 1);
    limb2(-10, -70 + br, -16, -60, -19, -66 - raise * 0.5f, 6.5f, 5.6f);
    limb2(10, -70 + br, 17, -60 + br - atk * 6, 22 + atk * 4, -64 + br - atk * 10, 6.5f, 5.6f);
    for (int k = 0; k < 3; k++) {
        float an = p + k * 2.094f, x = cosf(an) * (26 + atk * 6), y = -46 + sinf(an) * 8;
        float vis = sinf(an) > 0 ? 1 : 0.5f;
        g_line(x - 3, y - 1, x + 3, y + 1, 3, D, vis); g_line(x - 3, y - 1, x + 3, y + 1, 2, F, vis);
        g_glow(x, y, 4, A, 0.3f);
    }
}

/* ================= monsters (they face left) ================= */
/* ---------------- Rattlebones ---------------- */
static void skeleton(float p, float atk)
{
    float br = sinf(p) * 0.8f, jaw = 1.5f + sinf(p * 2) * 1.2f;
    /* legs */
    bone(4, -40, 7, -21, 3.4f); bone(7, -21, 8, -4, 3); blob(5, -2, 5.5f, 2.4f);
    bone(-4, -40, -8, -21, 3.6f); bone(-8, -21, -10, -4, 3.2f); blob(-13, -2, 5.5f, 2.4f);
    /* pelvis and spine */
    SHP(-9, -44, 9, -44, 7, -38, 0, -36, -7, -38);
    for (int k = 0; k < 6; k++) blob(0, -48 - k * 5.f + br * (k / 6.f), 2.6f, 2.2f);
    /* ribs: curved, open at the front */
    for (int k = 0; k < 4; k++) {
        float y = -62 + k * 6.f + br, w = 11 - k * 1.2f;
        g_arc(0, y, w, 4.5f, 200, 340, 3.4f, D, 1); g_arc(0, y, w, 4.5f, 200, 340, 2.2f, F, 1);
        g_arc(0, y, w, 4.5f, 20, 160, 3.4f, D, 0.8f); g_arc(0, y, w, 4.5f, 20, 160, 2.2f, F, 0.8f);
    }
    /* far arm */
    bone(8, -72 + br, 14, -56, 3); bone(14, -56, 10, -44, 2.8f);
    /* skull */
    blob(-1, -84 + br, 9.5f, 9);
    SHP(-8, -78 + br, 4, -78 + br, 3, -74 + br + jaw, -7, -73 + br + jaw);
    for (int k = 0; k < 4; k++) g_line(-6 + k * 2.6f, -78 + br, -6 + k * 2.6f, -75.5f + br, 0.9f, D, 1);
    g_disc(-5, -86 + br, 3, D, 1); g_disc(2.5f, -86 + br, 3, D, 1);
    g_glow(-5, -86 + br, 3, A, 1); g_glow(2.5f, -86 + br, 3, A, 1);
    g_line(-1, -82 + br, -2, -79 + br, 1.2f, D, 1);
    /* sword arm, raised to swing when attacking */
    float hx = -16 - atk * 6, hy = -52 - atk * 22;
    bone(-8, -72 + br, -14, -60 - atk * 8, 3.2f); bone(-14, -60 - atk * 8, hx, hy, 3);
    float a = 1.9f + atk * 0.8f;
    float bx = hx + cosf(a) * 40, by = hy - sinf(a) * 40;
    g_line(hx, hy, bx, by, 4.2f, D, 1); g_line(hx, hy, bx, by, 3, F, 0.95f);
    for (int k = 1; k < 4; k++) g_disc(hx + (bx - hx) * k / 4.f + 0.6f, hy + (by - hy) * k / 4.f, 0.9f, D, 0.8f);   /* rust nicks */
    g_line(hx - 5, hy - 2, hx + 5, hy + 2, 2.6f, F, 1);
}

/* ---------------- Crypt Rat ---------------- */
static void rat(float p, float atk)
{
    float b = fabsf(sinf(p)) * 1.2f, sn = atk * 8;
    /* tail curling behind */
    g_arc(30, -14, 14, 10, 200, 360, 3.4f, D, 1); g_arc(30, -14, 14, 10, 200, 360, 2.2f, F, 1);
    g_line(44, -14, 52, -6 + sinf(p * 2) * 3, 2.4f, D, 1); g_line(44, -14, 52, -6 + sinf(p * 2) * 3, 1.4f, F, 1);
    /* hind and front legs */
    limb2(16, -14 - b, 20, -6, 16, -1, 5, 3.4f);
    limb2(-8 - sn * 0.4f, -14 - b, -12 - sn * 0.5f, -6, -15 - sn * 0.6f, -1, 4, 3);
    /* body: a hunched, round back */
    SHP(-14 - sn * 0.5f, -12 - b, -10, -22 - b, 4, -28 - b, 20, -26 - b, 30, -16 - b, 26, -8 - b, 10, -6 - b, -6, -6 - b);
    g_arc(10, -16 - b, 12, 8, 200, 300, 0.9f, D, 0.6f);
    /* head and snout */
    SHP(-10 - sn, -20 - b, -18 - sn, -24 - b, -30 - sn, -15 - b, -32 - sn, -12 - b, -22 - sn, -9 - b, -12 - sn, -10 - b);
    blob(-12 - sn, -26 - b, 3.4f, 4.2f);    /* ear */
    g_disc(-31 - sn, -13.5f - b, 1.4f, D, 1);
    if (atk > 0.3f) for (int k = 0; k < 3; k++) g_line(-28 - sn + k * 3.f, -10 - b, -28.5f - sn + k * 3.f, -7 - b, 1, F, 1);
    g_glow(-21 - sn, -18 - b, 2.6f, A, 1);
    g_line(-30 - sn, -14 - b, -38 - sn, -16 - b, 0.6f, F, 0.7f); g_line(-30 - sn, -13 - b, -37 - sn, -11 - b, 0.6f, F, 0.7f);
}

/* ---------------- Candle Wraith ---------------- */
static void wraith(float p, float atk)
{
    float h = sinf(p) * 3 - 8, sw = sinf(p * 2) * 1.5f;
    /* a ragged hooded shroud that floats */
    float s[] = { -16, -70 + h, -6, -96 + h, 6, -96 + h, 16, -72 + h, 18, -40 + h, 22, -10 + h + sw, 14, -16 + h, 10, -4 + h - sw, 2, -14 + h, -4, -2 + h + sw, -10, -14 + h, -18, -6 + h - sw, -18, -40 + h };
    shape(s, 13);
    g_line(-6, -66 + h, -10, -18 + h, 0.9f, D, 0.55f); g_line(4, -66 + h, 8, -20 + h, 0.9f, D, 0.5f);
    /* hollow face */
    g_ellipse(-4, -78 + h, 7, 9, D, 1);
    g_glow(-7, -80 + h, 2.6f, A, 1); g_glow(-1, -80 + h, 2.6f, A, 1);
    /* thin reaching arms */
    float r = atk * 10;
    limb2(-12, -66 + h, -22 - r, -56 + h, -30 - r, -62 + h - r * 0.5f, 4, 3);
    for (int k = 0; k < 3; k++) g_line(-30 - r, -62 + h - r * 0.5f, -35 - r, -66 + h + k * 3 - r * 0.5f, 1.2f, F, 1);
    /* the candle on its head */
    SHP(-4, -96 + h, 4, -96 + h, 4, -110 + h, -4, -110 + h);
    g_line(-3, -104 + h, -3, -99 + h, 1.4f, F, 1);           /* a drip */
    float f = sinf(p * 4) * 1.4f;
    float fl[] = { -3, -111 + h, 3, -111 + h, 1 + f, -122 + h - atk * 6 };
    g_poly(fl, 3, A, 1);
    g_glow(0, -114 + h, 18 + atk * 8, A, 0.5f);
    g_glow(0, -113 + h, 3, W, 1);
}

/* ---------------- Ash Ghoul ---------------- */
static void ghoul(float p, float atk)
{
    float br = sinf(p) * 1.2f, L = atk * 8;
    /* legs, bent */
    limb2(8, -30, 14, -16, 8, -3, 8, 6.5f); blob(5, -2, 6.5f, 3);
    limb2(-2, -30, -6, -16, -10, -3, 8.5f, 7); blob(-14, -2, 7, 3.2f);
    /* hunched body with a spine ridge */
    SHP(-18 - L, -46 + br, -10 - L * 0.5f, -60 + br, 6, -62 + br, 18, -50 + br, 16, -32, 4, -26, -10, -30);
    for (int k = 0; k < 4; k++) g_disc(-2 + k * 5.f, -61 + br + k * 2.6f, 1.6f, D, 0.7f);
    g_arc(0, -42 + br, 10, 9, 200, 320, 0.9f, D, 0.6f);
    /* far arm */
    limb2(6, -52 + br, 14, -36, 10, -22, 6, 5);
    /* big jawed head pushed forward */
    blob(-22 - L, -54 + br, 11, 10.5f);
    SHP(-34 - L, -52 + br, -16 - L, -50 + br, -15 - L, -44 + br + atk * 4, -32 - L, -42 + br + atk * 5);
    for (int k = 0; k < 5; k++) { float x = -32 - L + k * 3.5f; float tt[] = { x, -50 + br, x + 2.4f, -50 + br, x + 1.2f, -46.5f + br }; g_poly(tt, 3, F, 1); }
    g_line(-33 - L, -50.5f + br, -16 - L, -49.5f + br, 1, D, 1);
    g_disc(-27 - L, -57 + br, 2.8f, D, 1); g_disc(-19 - L, -58 + br, 2.6f, D, 1);
    g_glow(-27 - L, -57 + br, 3, A, 1); g_glow(-19 - L, -58 + br, 3, A, 1);
    /* the long near arm with claws, swinging when it attacks */
    float hx = -30 - L * 1.4f, hy = -24 - atk * 22;
    limb2(-10 - L * 0.5f, -50 + br, -22 - L, -36 - atk * 12, hx, hy, 7, 6);
    for (int k = 0; k < 3; k++) { float a = 3.6f + k * 0.35f - atk * 0.8f; g_line(hx, hy, hx + cosf(a) * 9, hy - sinf(a) * 9, 2.2f, D, 1); g_line(hx, hy, hx + cosf(a) * 9, hy - sinf(a) * 9, 1.4f, F, 1); }
    if (atk > 0.5f) for (int k = 0; k < 3; k++) g_arc(hx, hy + 14, 16 + k * 4.f, 16 + k * 4.f, 150, 230, 1.3f, A, (atk - 0.5f) * 1.6f);
}

/* ---------------- Kiln Knight (elite) ---------------- */
static void kiln(float p, float atk)
{
    float br = sinf(p) * 0.8f, f = 0.8f + 0.2f * sinf(p * 3);
    /* thick legs in heavy plate */
    limb2(10, -46, 13, -24, 13, -6, 11, 10); blob(16, -3, 9, 4);
    limb2(-8, -46, -11, -24, -12, -6, 11.5f, 10.5f); blob(-14, -3, 9.5f, 4.2f);
    blob(-11, -24, 5, 4.5f); blob(13, -24, 4.6f, 4.2f);
    /* barrel chest of black iron, with the furnace in it */
    SHP(-20, -48, -24, -66 + br, -18, -82 + br, 18, -82 + br, 24, -66 + br, 20, -48, 0, -42);
    g_line(-20, -50, 20, -50, 2.6f, D, 1);
    { Col k = F; F = D; SHP(-11, -76 + br, 11, -76 + br, 10, -55 + br, -10, -55 + br); F = k; }
    { float in[] = { -9, -74 + br, 9, -74 + br, 8, -57 + br, -8, -57 + br }; g_poly(in, 4, A, 0.9f * f); }
    { float hot[] = { -5, -70 + br, 5, -70 + br, 4, -60 + br, -4, -60 + br }; g_poly(hot, 4, W, 0.7f * f); }
    for (int k = 0; k < 4; k++) g_line(-6 + k * 4.f, -75 + br, -6 + k * 4.f, -56 + br, 1.6f, D, 1);
    g_glow(0, -65 + br, 28 * f, A, 0.45f);
    /* pauldrons */
    blob(-22, -78 + br, 9, 7); blob(22, -78 + br, 9, 7);
    /* helm with a chimney */
    blob(0, -92 + br, 10, 10);
    g_line(-9, -92 + br, 6, -92 + br, 3, D, 1);
    g_glow(-6, -92 + br, 2.6f, A, 1); g_glow(1, -92 + br, 2.6f, A, 1);
    SHP(-3, -100 + br, 4, -100 + br, 4, -114 + br, -3, -114 + br);
    for (int k = 0; k < 3; k++) { float ph = fmodf(p / 6.2832f + k * 0.33f, 1.f); g_disc(0 + sinf(p + k) * 3 - ph * 6, -118 - ph * 24 + br, 2 + ph * 3, DIMBONE, 0.35f * (1 - ph)); }
    /* far arm */
    limb2(20, -74 + br, 26, -58, 22, -46, 8, 7);
    /* the war hammer, raised high when it attacks */
    float hx = -30 - atk * 4, hy = -52 - atk * 30;
    limb2(-20, -74 + br, -30, -62 - atk * 12, hx, hy, 9, 8);
    blob(hx, hy, 5, 5);
    float a = 2.0f - atk * 0.7f, len = 50;
    float tx = hx + cosf(a) * len * 0.3f, ty = hy + sinf(a) * len * 0.3f, ex = hx - cosf(a) * len * 0.7f, ey = hy - sinf(a) * len * 0.7f;
    g_line(tx, ty, ex, ey, 4.6f, D, 1); g_line(tx, ty, ex, ey, 3.2f, F, 1);
    { float nx = -sinf(a), ny = cosf(a);
      float hd[] = { ex + nx * 14 + cosf(a) * 7, ey + ny * 14 + sinf(a) * 7, ex + nx * 14 - cosf(a) * 7, ey + ny * 14 - sinf(a) * 7, ex - nx * 14 - cosf(a) * 7, ey - ny * 14 - sinf(a) * 7, ex - nx * 14 + cosf(a) * 7, ey - ny * 14 + sinf(a) * 7 };
      shape(hd, 4);
      g_line(hd[4], hd[5], hd[6], hd[7], 2, A, 0.9f); }
}

/* ---------------- Mimic ---------------- */
static void mimic(float p, float atk)
{
    float o = 5 + sinf(p) * 3 + atk * 10;
    SHP(-26, 0, 26, 0, 27, -28, -27, -28);
    g_line(-26, -14, 26, -14, 1, D, 0.7f);
    g_line(-15, 0, -15, -28, 2.4f, D, 0.9f); g_line(15, 0, 15, -28, 2.4f, D, 0.9f);
    blob(-26, -6, 3, 3); blob(26, -6, 3, 3);                     /* little feet */
    /* the mouth */
    { float m[] = { -26, -29, 25, -29, 23, -31 - o * 0.3f, -26, -32 - o }; g_poly(m, 4, D, 1); }
    for (int k = 0; k < 7; k++) { float x = -23 + k * 7.f; float tt[] = { x - 2.6f, -28.5f, x + 2.6f, -28.5f, x, -23 }; g_poly(tt, 3, F, 1); }
    for (int k = 0; k < 6; k++) { float x = -20 + k * 7.f; float y = -33 - o * (1 - (x + 26) / 52.f) * 0.9f; float tt[] = { x - 2.4f, y, x + 2.4f, y, x, y + 4.5f }; g_poly(tt, 3, F, 1); }
    /* the lid */
    SHP(-28, -32 - o, 24, -31 - o * 0.3f, 26, -38 - o * 0.3f, 10, -46 - o * 0.6f, -10, -50 - o * 0.8f, -26, -46 - o);
    g_line(-16, -46 - o * 0.85f, 12, -40 - o * 0.4f, 1.2f, D, 0.8f);
    { float lk[] = { -6, -40 - o * 0.6f, 2, -40 - o * 0.5f, 2, -34 - o * 0.5f, -6, -34 - o * 0.6f }; shape(lk, 4); }
    g_glow(-2, -37 - o * 0.55f, 4, A, 0.6f);
    /* eyes in the dark, a tongue */
    g_glow(-12, -36 - o * 0.7f, 3, A, 1); g_glow(-4, -35 - o * 0.6f, 3, A, 1);
    g_line(-20, -30, -32 - atk * 8, -18 + sinf(p * 2) * 3, 3.4f, A, 0.95f);
    g_glow(-8, -32, 18, A, 0.2f);
}

/* ---------------- Bone Wyrm (boss) ---------------- */
static void spline(const float *cx, const float *cy, int n, float u, float *x, float *y)
{
    float f = u * (n - 1); int i = (int)f; if (i > n - 2) i = n - 2;
    float t = f - i, t2 = t * t, t3 = t2 * t;
    int i0 = i > 0 ? i - 1 : 0, i3 = i + 2 < n ? i + 2 : n - 1;
    *x = 0.5f * ((2 * cx[i]) + (-cx[i0] + cx[i + 1]) * t + (2 * cx[i0] - 5 * cx[i] + 4 * cx[i + 1] - cx[i3]) * t2 + (-cx[i0] + 3 * cx[i] - 3 * cx[i + 1] + cx[i3]) * t3);
    *y = 0.5f * ((2 * cy[i]) + (-cy[i0] + cy[i + 1]) * t + (2 * cy[i0] - 5 * cy[i] + 4 * cy[i + 1] - cy[i3]) * t2 + (-cy[i0] + 3 * cy[i] - 3 * cy[i + 1] + cy[i3]) * t3);
}
static void wyrm(float p, float atk)
{
    float s1 = sinf(p), s2 = sinf(p + 1.2f), lunge = atk * 18;
    float cx[8] = { 58, 34, 0, -14, 6, 30, 16 - lunge * 0.5f, -12 - lunge };
    float cy[8] = { -6, -4, -8, -34, -58, -82, -110 + lunge * 0.3f, -120 + lunge * 0.6f };
    cx[4] += s1 * 4; cx[5] += s2 * 5; cx[6] += s1 * 4; cx[7] += s2 * 3; cy[6] += s2 * 3; cy[7] += s1 * 3;
    const int N = 24;
    float px[24], py[24], pr[24];
    for (int i = 0; i < N; i++) { float u = (float)i / (N - 1); spline(cx, cy, 8, u, &px[i], &py[i]); pr[i] = 3.5f + 8 * sinf(fminf(1, u * 1.25f) * 1.5708f); }
    /* ribs behind the spine */
    for (int i = 6; i < N - 5; i += 2) {
        float dx = px[i + 1] - px[i - 1], dy = py[i + 1] - py[i - 1], l = sqrtf(dx * dx + dy * dy) + 1e-3f;
        float nx = dy / l, ny = -dx / l, len = 10 + pr[i] * 1.4f;
        for (int sd = -1; sd <= 1; sd += 2) {
            float ex = px[i] + nx * len * sd, ey = py[i] + ny * len * sd + 4;
            float mx = (px[i] + ex) / 2 + dx / l * 4, my = (py[i] + ey) / 2 + dy / l * 4 + 3;
            g_line(px[i], py[i], mx, my, 3.2f, D, 1); g_line(mx, my, ex, ey, 2.8f, D, 1);
            g_line(px[i], py[i], mx, my, 2, F, 1); g_line(mx, my, ex, ey, 1.7f, F, 1);
        }
    }
    /* vertebrae */
    for (int i = 0; i < N - 1; i++) { blob(px[i], py[i], pr[i], pr[i] * 0.85f); g_disc(px[i] - pr[i] * 0.2f, py[i], pr[i] * 0.3f, D, 0.8f); }
    /* the skull */
    float hx = px[N - 1] + 4, hy = py[N - 1], jaw = 3 + s1 * 2 + atk * 10;
    SHP(hx + 14, hy - 10, hx - 2, hy - 20, hx - 28, hy - 13, hx - 48, hy - 4, hx - 48, hy + 3, hx - 20, hy + 5, hx + 14, hy + 8);
    SHP(hx + 10, hy + 8, hx - 42, hy + 6 + jaw, hx - 40, hy + 12 + jaw, hx + 8, hy + 17);
    for (int k = 0; k < 6; k++) { float x = hx - 44 + k * 6.f; float tt[] = { x, hy + 3, x + 3, hy + 3, x + 1.5f, hy + 8 }; g_poly(tt, 3, F, 1); }
    g_ellipse(hx - 13, hy - 8, 6.5f, 4.5f, D, 1);
    g_glow(hx - 13, hy - 8, 10, A, 0.8f); g_glow(hx - 13, hy - 8, 3, W, 1);
    g_disc(hx - 40, hy - 4, 1.6f, D, 1);
    g_line(hx + 8, hy - 12, hx + 22, hy - 32, 4, D, 1); g_line(hx + 8, hy - 12, hx + 22, hy - 32, 2.8f, F, 1);
    g_line(hx - 1, hy - 17, hx + 7, hy - 39, 4, D, 1); g_line(hx - 1, hy - 17, hx + 7, hy - 39, 2.8f, F, 1);
    g_glow(hx - 34, hy + 6, 22 + atk * 20, A, 0.22f + atk * 0.4f);
}


/* how each figure is drawn: its function, size, the box its sprite needs, where the light comes from.
 * Heroes stand on the left and the torches light them from the right; monsters the other way. */
typedef struct { void (*fn)(float, float); float scale, uparam; int w, h, ox, oy; float lx; } Spec;
static const Spec SPEC[NFIG] = {
    { knight,     1.15f, 1, 160, 172, 75, 166,  0.75f }, { rogue,  1.15f, 1, 160, 172, 75, 166, 0.75f },
    { priest,     1.15f, 1, 160, 172, 75, 166,  0.75f }, { mage,   1.15f, 1, 160, 172, 75, 166, 0.75f },
    { ranger,     1.15f, 1, 160, 172, 75, 166,  0.75f }, { alchemist, 1.15f, 1, 160, 172, 75, 166, 0.75f },
    { bard,       1.15f, 1, 160, 172, 75, 166,  0.75f }, { bonewright, 1.15f, 1, 160, 172, 75, 166, 0.75f },
    /* monsters, in the order of the M_ list */
    { skeleton,   1.10f, 1, 180, 176, 100, 170, -0.75f },
    { rat,        0.92f, 1, 150, 70, 75, 64, -0.75f },
    { wraith,     1.05f, 1, 140, 180, 75, 172, -0.75f },
    { ghoul,      1.10f, 1, 160, 120, 90, 114, -0.75f },
    { kiln,       1.25f, 1.15f, 200, 210, 100, 202, -0.75f },
    { wyrm,       1.00f, 1, 210, 190, 115, 182, -0.75f },
    { mimic,      1.10f, 1, 120, 110, 65, 104, -0.75f },
};

/* ---------------- start-up: draw and light every pose ---------------- */
static uint32_t *scratch, *maskb;
static float *hgt, *tmpb;
static Frame *cur;
static void record_glow(float X, float Y, float r, Col c, float a)
{
    if (!cur || cur->ng >= MAXGLOW) return;
    Glow *g = &cur->g[cur->ng++];
    g->x = X; g->y = Y; g->r = r; g->c = c; g->a = a;
}
static void ignore_glow(float X, float Y, float r, Col c, float a) { (void)X; (void)Y; (void)r; (void)c; (void)a; }

static void blur(int x0, int y0, int x1, int y1, int r)
{
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) {
        float s = 0; int n = 0;
        for (int k = -r; k <= r; k++) { int xx = x + k; if (xx >= x0 && xx < x1) { s += hgt[y * SW + xx]; n++; } }
        tmpb[y * SW + x] = s / n;
    }
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) {
        float s = 0; int n = 0;
        for (int k = -r; k <= r; k++) { int yy = y + k; if (yy >= y0 && yy < y1) { s += tmpb[yy * SW + x]; n++; } }
        hgt[y * SW + x] = s / n;
    }
}

static void render_frame(int id, Frame *fr, float p, float atk)
{
    const Spec *sp = &SPEC[id];
    const float X = 256, BY = 330;
    const int x0 = (int)X - sp->ox, y0 = (int)BY - sp->oy, x1 = x0 + sp->w, y1 = y0 + sp->h;
    uint32_t *keep = fb;
    float ga = g_alpha; g_alpha = 1;
    Col white = { 255, 255, 255 };
    /* the silhouette */
    memset(maskb, 0, SW * SH * 4);
    g_target(maskb); g_glow_hook = ignore_glow;
    F = D = A = W = white;
    g_tf(X, BY, sp->scale, 0); sp->fn(p, atk);
    /* the figure in colour, on black */
    memset(scratch, 0, SW * SH * 4);
    g_target(scratch); cur = fr; fr->ng = 0; g_glow_hook = record_glow;
    F = BONE; D = INK; A = ACC0; W = WARM0;
    g_tf(X, BY, sp->scale, 0); sp->fn(p, atk);
    g_tf_reset(); g_glow_hook = NULL; cur = NULL;
    /* torchlight: brighter where the surface faces the fire, an ember edge there */
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) hgt[y * SW + x] = (maskb[y * SW + x] & 255) / 255.f;
    blur(x0, y0, x1, y1, 3); blur(x0, y0, x1, y1, 2);
    const float lx = sp->lx, ly = -0.55f;
    for (int y = y0 + 1; y < y1 - 1; y++) for (int x = x0 + 1; x < x1 - 1; x++) {
        if ((maskb[y * SW + x] & 255) < 128) continue;
        uint32_t pv = scratch[y * SW + x];
        int lum = (int)((pv >> 16) & 255) + (int)((pv >> 8) & 255) + (int)(pv & 255);
        if (lum < 330) continue;
        float gx = hgt[y * SW + x + 1] - hgt[y * SW + x - 1], gy = hgt[(y + 1) * SW + x] - hgt[(y - 1) * SW + x];
        float d = -gx * 4 * lx + -gy * 4 * ly;
        float h = hgt[y * SW + x];
        float shade = 0.80f + d * 0.55f + (h - 0.8f) * 0.35f;
        float low = (y - (BY - 20 * sp->scale)) / (20 * sp->scale);
        if (low > 0) shade -= low * 0.18f;
        shade = fminf(1.05f, fmaxf(0.42f, shade));
        float r = ((pv >> 16) & 255) * shade, g = ((pv >> 8) & 255) * shade, b = (pv & 255) * shade * 0.96f;
        if (d > 0.18f) { float k = fminf(0.55f, (d - 0.18f) * 1.6f); r += (ACC0.r - r) * k; g += (ACC0.g - g) * k; b += (ACC0.b - b) * k; }
        r = fminf(r, 255); g = fminf(g, 255); b = fminf(b, 255);
        scratch[y * SW + x] = 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
    }
    /* keep it as a sprite: colour already multiplied by coverage (it was drawn on black) */
    fr->px = malloc((size_t)sp->w * sp->h * 4);
    for (int y = 0; y < sp->h; y++) for (int x = 0; x < sp->w; x++) {
        int sx = x0 + x, sy = y0 + y;
        uint32_t a = maskb[sy * SW + sx] & 255, c = scratch[sy * SW + sx] & 0xFFFFFF;
        fr->px[y * sp->w + x] = (a << 24) | c;
    }
    for (int i = 0; i < fr->ng; i++) { fr->g[i].x -= X; fr->g[i].y -= BY; }
    g_target(keep); g_alpha = ga;
}

void heroes_init(void)
{
    scratch = calloc(SW * SH, 4); maskb = calloc(SW * SH, 4);
    hgt = calloc(SW * SH, sizeof(float)); tmpb = calloc(SW * SH, sizeof(float));
    for (int id = 0; id < NFIG; id++) {
        const Spec *sp = &SPEC[id];
        for (int i = 0; i < NIDLE; i++) render_frame(id, &frames[id][i], i * 6.2832f / NIDLE, 0);
        for (int i = 0; i < NATK; i++) render_frame(id, &frames[id][NIDLE + i], 0, (i + 1) / (float)NATK);
        /* how tall it stands (for markers over its head) */
        int top = sp->h;
        for (int y = 0; y < sp->h && top == sp->h; y++)
            for (int x = 0; x < sp->w; x++) if ((frames[id][0].px[y * sp->w + x] >> 24) > 100) { top = y; break; }
        fig_top[id] = (float)(sp->oy - top);
    }
    free(scratch); free(maskb); free(hgt); free(tmpb);
}

float hero_height(int cls) { return fig_top[cls]; }
float monster_height(int type) { return fig_top[NCLASS + type] / SPEC[NCLASS + type].uparam; }

/* ---------------- drawing a hero ---------------- */
static void blit(const Spec *sp, const Frame *fr, float x, float by, float s, Col tint, float tamt, float flick)
{
    const unsigned SPR_W = (unsigned)sp->w, SPR_H = (unsigned)sp->h;
    float ox = x - sp->ox * s, oy = by - sp->oy * s;
    int dx0 = (int)floorf(ox), dy0 = (int)floorf(oy), dx1 = (int)ceilf(ox + SPR_W * s), dy1 = (int)ceilf(oy + SPR_H * s);
    if (dx0 < 0) dx0 = 0;
    if (dy0 < 0) dy0 = 0;
    if (dx1 > SW) dx1 = SW;
    if (dy1 > SH) dy1 = SH;
    float ga = g_alpha;
    float tr = 1 + (tint.r / BONE.r - 1) * tamt, tg = 1 + (tint.g / BONE.g - 1) * tamt, tb = 1 + (tint.b / BONE.b - 1) * tamt;
    int exact = fabsf(s - 1) < 0.001f && fabsf(ox - roundf(ox)) < 0.001f && fabsf(oy - roundf(oy)) < 0.001f;
    float inv = 1.f / s;
    for (int y = dy0; y < dy1; y++) {
        uint32_t *row = &fb[y * SW];
        for (int xx = dx0; xx < dx1; xx++) {
            float a, r, g, b;
            if (exact) {
                int sx = xx - (int)roundf(ox), sy = y - (int)roundf(oy);
                if ((unsigned)sx >= SPR_W || (unsigned)sy >= SPR_H) continue;
                uint32_t p = fr->px[sy * SPR_W + sx];
                a = (p >> 24) / 255.f; if (a <= 0) continue;
                r = (p >> 16) & 255; g = (p >> 8) & 255; b = p & 255;
            } else {
                float fx = (xx + 0.5f - ox) * inv - 0.5f, fy = (y + 0.5f - oy) * inv - 0.5f;
                int ix = (int)floorf(fx), iy = (int)floorf(fy);
                float u = fx - ix, v = fy - iy;
                a = r = g = b = 0;
                for (int k = 0; k < 4; k++) {
                    int sx = ix + (k & 1), sy = iy + (k >> 1);
                    if ((unsigned)sx >= SPR_W || (unsigned)sy >= SPR_H) continue;
                    float w = ((k & 1) ? u : 1 - u) * ((k >> 1) ? v : 1 - v);
                    uint32_t p = fr->px[sy * SPR_W + sx];
                    a += w * (p >> 24); r += w * ((p >> 16) & 255); g += w * ((p >> 8) & 255); b += w * (p & 255);
                }
                a /= 255.f;
                if (a <= 0.004f) continue;
            }
            a *= ga; r *= ga; g *= ga; b *= ga;
            r *= tr; g *= tg; b *= tb;
            uint32_t d = row[xx];
            float k = 1 - a;
            int R = (int)(r + ((d >> 16) & 255) * k), G = (int)(g + ((d >> 8) & 255) * k), B = (int)(b + (d & 255) * k);
            R = R > 255 ? 255 : R < 0 ? 0 : R;
            G = G > 255 ? 255 : G < 0 ? 0 : G;
            B = B > 255 ? 255 : B < 0 ? 0 : B;
            row[xx] = 0xFF000000u | ((uint32_t)R << 16) | ((uint32_t)G << 8) | (uint32_t)B;
        }
    }
    /* the glows, flickering a little */
    g_tf_reset();
    for (int i = 0; i < fr->ng; i++) {
        const Glow *gl = &fr->g[i];
        g_glow(x + gl->x * s, by + gl->y * s, gl->r * s, gl->c, gl->a * flick * (tamt > 0.9f && tint.r < 150 ? 0.2f : 1));
    }
}

static void draw_fig(int id, float x, float by, float t, float atk, float scale)
{
    const Spec *sp = &SPEC[id];
    if (!frames[id][0].px) return;
    const Frame *fr;
    if (atk > 0.1f) { int i = (int)(atk * NATK + 0.5f) - 1; if (i < 0) i = 0; if (i >= NATK) i = NATK - 1; fr = &frames[id][NIDLE + i]; }
    else { float ph = fmodf(t / 2.4f, 1.f); if (ph < 0) ph += 1; fr = &frames[id][(int)(ph * NIDLE) % NIDLE]; }
    float tamt = (FIG.r != BONE.r || FIG.g != BONE.g || FIG.b != BONE.b) ? 1.f : 0.f;
    float flick = 0.88f + 0.12f * sinf(t * 9.3f) * sinf(t * 5.1f + 1);
    blit(sp, fr, x, by, scale / sp->uparam, FIG, tamt, flick);
}

void art_hero_pose(int cls, float x, float by, float t, float atk, float scale)
{
    if (cls >= 0 && cls < NCLASS) draw_fig(cls, x, by, t, atk, scale);
}

void art_hero(int cls, float x, float by, float t, float lean, float scale)
{
    (void)lean;
    art_hero_pose(cls, x, by, t, 0, scale);
}

void art_monster_pose(int type, float x, float by, float t, float atk, float scale)
{
    if (type >= 0 && type < NMON) draw_fig(NCLASS + type, x, by, t, atk, scale);
}

void art_monster(int type, float x, float by, float t, float lean, float scale)
{
    (void)lean;
    art_monster_pose(type, x, by, t, 0, scale);
}
