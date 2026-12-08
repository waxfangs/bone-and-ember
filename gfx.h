/* Bone and Ember - software drawing on a 512x384 frame (shown doubled on the Brick). */
#ifndef GFX_H
#define GFX_H
#include <stdint.h>

#define SW 512
#define SH 384

typedef struct { float r, g, b; } Col;

extern uint32_t *fb;          /* the frame being drawn, 0xAARRGGBB */
extern const Col INK, BONE, DIMBONE;

static inline Col col(float r, float g, float b) { Col c = { r, g, b }; return c; }
Col mixc(Col a, Col b, float t);

void g_target(uint32_t *buf);
void g_fill(Col c);
void g_blend(int x, int y, Col c, float a);
void g_add(int x, int y, Col c, float a);

/* transform for figures: point (x, y) -> (ox + s*(x*flip) + shear*(base_y - y), oy + s*y) */
void g_tf(float ox, float oy, float s, float shear);
void g_tf_reset(void);
extern float g_alpha;         /* multiplies every alpha (fading figures) */

void g_line(float x0, float y0, float x1, float y1, float w, Col c, float a);
void g_disc(float cx, float cy, float r, Col c, float a);
void g_ellipse(float cx, float cy, float rx, float ry, Col c, float a);
void g_ring(float cx, float cy, float rx, float ry, float w, Col c, float a);
void g_arc(float cx, float cy, float rx, float ry, float a0, float a1, float w, Col c, float a);
void g_poly(const float *xy, int n, Col c, float a);
void g_outline(const float *xy, int n, float w, Col c, float a);
void g_rect(int x, int y, int w, int h, Col c, float a);
void g_frame(int x, int y, int w, int h, Col c, float a);
void g_glow(float cx, float cy, float r, Col c, float a);   /* additive light */
extern void (*g_glow_hook)(float X, float Y, float r, Col c, float a);   /* catches glows instead of drawing them */

int  g_text_w(const char *s, int sc);
void g_text(const char *s, int x, int y, int sc, Col c, float a);
void g_text_c(const char *s, int cx, int y, int sc, Col c, float a);
void g_text_r(const char *s, int rx, int y, int sc, Col c, float a);

#endif
