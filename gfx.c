/* Bone and Ember - anti-aliased software drawing. Everything is drawn into a 512x384
 * buffer; shapes use distance fields or 4x4 supersampling so edges stay smooth. */
#include "gfx.h"
#include <math.h>
#include <string.h>
#include <ctype.h>

uint32_t *fb;
const Col INK = { 7, 6, 7 }, BONE = { 230, 222, 200 }, DIMBONE = { 92, 88, 78 };
float g_alpha = 1.f;

static float T_ox = 0, T_oy = 0, T_s = 1, T_sh = 0;

Col mixc(Col a, Col b, float t) { Col c = { a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t }; return c; }

void g_target(uint32_t *buf) { fb = buf; }
void g_tf(float ox, float oy, float s, float shear) { T_ox = ox; T_oy = oy; T_s = s; T_sh = shear; }
void g_tf_reset(void) { T_ox = T_oy = 0; T_s = 1; T_sh = 0; }

static inline void tp(float x, float y, float *X, float *Y)
{
    *X = T_ox + T_s * x - T_sh * y * T_s;
    *Y = T_oy + T_s * y;
}

static inline int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

void g_fill(Col c)
{
    uint32_t p = 0xFF000000u | ((uint32_t)c.r << 16) | ((uint32_t)c.g << 8) | (uint32_t)c.b;
    for (int i = 0; i < SW * SH; i++) fb[i] = p;
}

void g_blend(int x, int y, Col c, float a)
{
    if ((unsigned)x >= SW || (unsigned)y >= SH) return;
    a *= g_alpha;
    if (a <= 0.003f) return;
    if (a > 1) a = 1;
    uint32_t *p = &fb[y * SW + x], v = *p;
    float r = (float)((v >> 16) & 255), g = (float)((v >> 8) & 255), b = (float)(v & 255);
    r += (c.r - r) * a; g += (c.g - g) * a; b += (c.b - b) * a;
    *p = 0xFF000000u | ((uint32_t)(r + .5f) << 16) | ((uint32_t)(g + .5f) << 8) | (uint32_t)(b + .5f);
}

void g_add(int x, int y, Col c, float a)
{
    if ((unsigned)x >= SW || (unsigned)y >= SH) return;
    a *= g_alpha;
    if (a <= 0.003f) return;
    uint32_t *p = &fb[y * SW + x], v = *p;
    int r = (int)((v >> 16) & 255) + (int)(c.r * a), g = (int)((v >> 8) & 255) + (int)(c.g * a), b = (int)(v & 255) + (int)(c.b * a);
    if (r > 255) r = 255;
    if (g > 255) g = 255;
    if (b > 255) b = 255;
    *p = 0xFF000000u | ((uint32_t)r << 16) | ((uint32_t)g << 8) | (uint32_t)b;
}

static void seg(float x0, float y0, float x1, float y1, float hw, Col c, float a)
{
    int bx0 = clampi((int)floorf(fminf(x0, x1) - hw - 1), 0, SW - 1), bx1 = clampi((int)ceilf(fmaxf(x0, x1) + hw + 1), 0, SW - 1);
    int by0 = clampi((int)floorf(fminf(y0, y1) - hw - 1), 0, SH - 1), by1 = clampi((int)ceilf(fmaxf(y0, y1) + hw + 1), 0, SH - 1);
    float dx = x1 - x0, dy = y1 - y0, l2 = dx * dx + dy * dy;
    if (hw < 0.5f) { a *= hw * 2; hw = 0.5f; }   /* very thin lines: fainter rather than broken */
    for (int y = by0; y <= by1; y++)
        for (int x = bx0; x <= bx1; x++) {
            float px = x + .5f - x0, py = y + .5f - y0;
            float t = l2 > 0 ? (px * dx + py * dy) / l2 : 0;
            t = t < 0 ? 0 : t > 1 ? 1 : t;
            float ex = px - dx * t, ey = py - dy * t;
            float d = sqrtf(ex * ex + ey * ey);
            float cov = hw - d + .5f;
            if (cov > 0) g_blend(x, y, c, a * (cov > 1 ? 1 : cov));
        }
}

void g_line(float x0, float y0, float x1, float y1, float w, Col c, float a)
{
    float X0, Y0, X1, Y1;
    tp(x0, y0, &X0, &Y0); tp(x1, y1, &X1, &Y1);
    seg(X0, Y0, X1, Y1, w * T_s * .5f, c, a);
}

void g_ellipse(float cx, float cy, float rx, float ry, Col c, float a)
{
    float X, Y; tp(cx, cy, &X, &Y);
    rx *= T_s; ry *= T_s;
    float m = fminf(rx, ry);
    int bx0 = clampi((int)(X - rx - 2), 0, SW - 1), bx1 = clampi((int)(X + rx + 2), 0, SW - 1);
    int by0 = clampi((int)(Y - ry - 2), 0, SH - 1), by1 = clampi((int)(Y + ry + 2), 0, SH - 1);
    for (int y = by0; y <= by1; y++)
        for (int x = bx0; x <= bx1; x++) {
            float dx = (x + .5f - X) / rx, dy = (y + .5f - Y) / ry;
            float k = sqrtf(dx * dx + dy * dy);
            float cov = (1 - k) * m + .5f;
            if (cov > 0) g_blend(x, y, c, a * (cov > 1 ? 1 : cov));
        }
}

void g_disc(float cx, float cy, float r, Col c, float a) { g_ellipse(cx, cy, r, r, c, a); }

void g_ring(float cx, float cy, float rx, float ry, float w, Col c, float a)
{
    float X, Y; tp(cx, cy, &X, &Y);
    rx *= T_s; ry *= T_s; w *= T_s;
    float m = fminf(rx, ry), hw = w * .5f;
    int bx0 = clampi((int)(X - rx - hw - 2), 0, SW - 1), bx1 = clampi((int)(X + rx + hw + 2), 0, SW - 1);
    int by0 = clampi((int)(Y - ry - hw - 2), 0, SH - 1), by1 = clampi((int)(Y + ry + hw + 2), 0, SH - 1);
    for (int y = by0; y <= by1; y++)
        for (int x = bx0; x <= bx1; x++) {
            float dx = (x + .5f - X) / rx, dy = (y + .5f - Y) / ry;
            float d = fabsf(sqrtf(dx * dx + dy * dy) - 1) * m;
            float cov = hw - d + .5f;
            if (cov > 0) g_blend(x, y, c, a * (cov > 1 ? 1 : cov));
        }
}

void g_arc(float cx, float cy, float rx, float ry, float a0, float a1, float w, Col c, float a)
{
    int n = (int)(fabsf(a1 - a0) / 8) + 2;
    float px = 0, py = 0;
    for (int i = 0; i <= n; i++) {
        float t = (a0 + (a1 - a0) * i / n) * 3.14159265f / 180.f;
        float x = cx + cosf(t) * rx, y = cy + sinf(t) * ry;
        if (i) g_line(px, py, x, y, w, c, a);
        px = x; py = y;
    }
}

void g_poly(const float *xy, int n, Col c, float a)
{
    float P[64];
    if (n > 32) n = 32;
    float mnx = 1e9f, mny = 1e9f, mxx = -1e9f, mxy = -1e9f;
    for (int i = 0; i < n; i++) {
        tp(xy[i * 2], xy[i * 2 + 1], &P[i * 2], &P[i * 2 + 1]);
        mnx = fminf(mnx, P[i * 2]); mxx = fmaxf(mxx, P[i * 2]);
        mny = fminf(mny, P[i * 2 + 1]); mxy = fmaxf(mxy, P[i * 2 + 1]);
    }
    int bx0 = clampi((int)mnx - 1, 0, SW - 1), bx1 = clampi((int)mxx + 1, 0, SW - 1);
    int by0 = clampi((int)mny - 1, 0, SH - 1), by1 = clampi((int)mxy + 1, 0, SH - 1);
    for (int y = by0; y <= by1; y++) {
        /* crossings for the 4 sub-rows of this pixel row */
        float xs[4][32]; int nx[4];
        for (int s = 0; s < 4; s++) {
            float sy = y + (s + .5f) / 4.f;
            nx[s] = 0;
            for (int i = 0, j = n - 1; i < n; j = i++) {
                float yi = P[i * 2 + 1], yj = P[j * 2 + 1];
                if ((yi > sy) != (yj > sy)) xs[s][nx[s]++] = P[i * 2] + (sy - yi) / (yj - yi) * (P[j * 2] - P[i * 2]);
            }
        }
        for (int x = bx0; x <= bx1; x++) {
            int hit = 0;
            for (int s = 0; s < 4; s++)
                for (int k = 0; k < 4; k++) {
                    float sx = x + (k + .5f) / 4.f;
                    int in = 0;
                    for (int q = 0; q < nx[s]; q++) if (xs[s][q] < sx) in ^= 1;
                    hit += in;
                }
            if (hit) g_blend(x, y, c, a * hit / 16.f);
        }
    }
}

void g_outline(const float *xy, int n, float w, Col c, float a)
{
    for (int i = 0; i < n; i++) {
        int j = (i + 1) % n;
        g_line(xy[i * 2], xy[i * 2 + 1], xy[j * 2], xy[j * 2 + 1], w, c, a);
    }
}

void g_rect(int x0, int y0, int w, int h, Col c, float a)
{
    for (int y = y0; y < y0 + h; y++) for (int x = x0; x < x0 + w; x++) g_blend(x, y, c, a);
}

void g_frame(int x, int y, int w, int h, Col c, float a)
{
    g_rect(x, y, w, 1, c, a); g_rect(x, y + h - 1, w, 1, c, a);
    g_rect(x, y + 1, 1, h - 2, c, a); g_rect(x + w - 1, y + 1, 1, h - 2, c, a);
}

void (*g_glow_hook)(float X, float Y, float r, Col c, float a);

void g_glow(float cx, float cy, float r, Col c, float a)
{
    float X, Y; tp(cx, cy, &X, &Y); r *= T_s;
    if (g_glow_hook) { g_glow_hook(X, Y, r, c, a * g_alpha); return; }
    int bx0 = clampi((int)(X - r), 0, SW - 1), bx1 = clampi((int)(X + r), 0, SW - 1);
    int by0 = clampi((int)(Y - r), 0, SH - 1), by1 = clampi((int)(Y + r), 0, SH - 1);
    float ir2 = 1.f / (r * r);
    for (int y = by0; y <= by1; y++)
        for (int x = bx0; x <= bx1; x++) {
            float dx = x + .5f - X, dy = y + .5f - Y, d2 = (dx * dx + dy * dy) * ir2;
            if (d2 >= 1) continue;
            float d = sqrtf(d2), f = (1 - d) * (1 - d);
            g_add(x, y, c, a * f);
        }
}

/* ---- 5x7 font, drawn at whole-number scales ---- */
static const unsigned char *glyph(char c)
{
    static const unsigned char SP[5] = {0, 0, 0, 0, 0};
    static const unsigned char AZ[26][5] = {
        {0x7C,0x12,0x11,0x12,0x7C},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},
        {0x7F,0x41,0x41,0x22,0x1C},{0x7F,0x49,0x49,0x49,0x41},{0x7F,0x09,0x09,0x09,0x01},
        {0x3E,0x41,0x49,0x49,0x7A},{0x7F,0x08,0x08,0x08,0x7F},{0x00,0x41,0x7F,0x41,0x00},
        {0x20,0x40,0x41,0x3F,0x01},{0x7F,0x08,0x14,0x22,0x41},{0x7F,0x40,0x40,0x40,0x40},
        {0x7F,0x02,0x0C,0x02,0x7F},{0x7F,0x04,0x08,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},
        {0x7F,0x09,0x09,0x09,0x06},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,0x09,0x19,0x29,0x46},
        {0x46,0x49,0x49,0x49,0x31},{0x01,0x01,0x7F,0x01,0x01},{0x3F,0x40,0x40,0x40,0x3F},
        {0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},{0x63,0x14,0x08,0x14,0x63},
        {0x07,0x08,0x70,0x08,0x07},{0x61,0x51,0x49,0x45,0x43}};
    static const unsigned char D[10][5] = {
        {0x3E,0x51,0x49,0x45,0x3E},{0x00,0x42,0x7F,0x40,0x00},{0x42,0x61,0x51,0x49,0x46},
        {0x21,0x41,0x45,0x4B,0x31},{0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},
        {0x3C,0x4A,0x49,0x49,0x30},{0x01,0x71,0x09,0x05,0x03},{0x36,0x49,0x49,0x49,0x36},
        {0x06,0x49,0x49,0x29,0x1E}};
    static const unsigned char DASH[5] = {0x08,0x08,0x08,0x08,0x08}, DOT[5] = {0x00,0x60,0x60,0x00,0x00};
    static const unsigned char COL_[5] = {0x00,0x36,0x36,0x00,0x00}, SLH[5] = {0x20,0x10,0x08,0x04,0x02};
    static const unsigned char PLS[5] = {0x08,0x08,0x3E,0x08,0x08}, GT[5] = {0x00,0x41,0x22,0x14,0x08};
    static const unsigned char LT[5] = {0x08,0x14,0x22,0x41,0x00}, EX[5] = {0x00,0x00,0x5F,0x00,0x00};
    static const unsigned char LP[5] = {0x00,0x1C,0x22,0x41,0x00}, RP[5] = {0x00,0x41,0x22,0x1C,0x00};
    static const unsigned char APO[5] = {0x00,0x05,0x03,0x00,0x00}, COM[5] = {0x00,0x50,0x30,0x00,0x00};
    static const unsigned char QU[5] = {0x02,0x01,0x51,0x09,0x06}, PCT[5] = {0x23,0x13,0x08,0x64,0x62};
    static const unsigned char STAR[5] = {0x14,0x08,0x3E,0x08,0x14}, EQ[5] = {0x14,0x14,0x14,0x14,0x14};
    c = (char)toupper((unsigned char)c);
    if (c >= 'A' && c <= 'Z') return AZ[c - 'A'];
    if (c >= '0' && c <= '9') return D[c - '0'];
    switch (c) {
    case '-': return DASH; case '.': return DOT; case ':': return COL_; case '/': return SLH;
    case '+': return PLS;  case '>': return GT;  case '<': return LT;   case '!': return EX;
    case '(': return LP;   case ')': return RP;  case '\'': return APO; case ',': return COM;
    case '?': return QU;   case '%': return PCT; case '*': return STAR; case '=': return EQ;
    }
    return SP;
}

int g_text_w(const char *s, int sc) { int n = (int)strlen(s); return n ? n * 6 * sc - sc : 0; }

void g_text(const char *s, int x, int y, int sc, Col c, float a)
{
    for (; *s; s++, x += 6 * sc) {
        const unsigned char *gl = glyph(*s);
        for (int cx = 0; cx < 5; cx++) for (int cy = 0; cy < 7; cy++)
            if (gl[cx] & (1 << cy))
                for (int dy = 0; dy < sc; dy++) for (int dx = 0; dx < sc; dx++)
                    g_blend(x + cx * sc + dx, y + cy * sc + dy, c, a);
    }
}
void g_text_c(const char *s, int cx, int y, int sc, Col c, float a) { g_text(s, cx - g_text_w(s, sc) / 2, y, sc, c, a); }
void g_text_r(const char *s, int rx, int y, int sc, Col c, float a) { g_text(s, rx - g_text_w(s, sc), y, sc, c, a); }
