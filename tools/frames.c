/* A strip of frames through a few actions, to check the motion. */
#include "../ui.h"
#include "../gfx.h"
#include <stdio.h>
static uint32_t frame[SW * SH];
static void save(const char *name)
{
    FILE *f = fopen(name, "wb");
    fprintf(f, "P6\n%d %d\n255\n", SW, SH);
    for (int i = 0; i < SW * SH; i++) { unsigned char p[3] = { frame[i] >> 16, frame[i] >> 8, frame[i] }; fwrite(p, 1, 3, f); }
    fclose(f);
}
static void step(int n) { for (int i = 0; i < n; i++) { ui_update(1 / 30.f); ui_draw(frame); } }
static void tap(int b) { ui_press(b); step(1); ui_release(b); }
int main(void)
{
    ui_init(21);
    int cls[3] = { 0, 2, 3 };
    ui_debug_start(cls, 1);
    int st, room, b, n = 0;
    char nm[64];
    /* play with a simple pattern, saving a frame every 4 ticks for a while */
    for (int i = 0; i < 1500 && n < 48; i++) {
        ui_debug_info(&st, &room, &b);
        if (b == 4) { tap(i % 3 == 0 ? B_B : B_A); step(3); tap(B_A); }
        step(1);
        if (i > 60 && i % 5 == 0) { snprintf(nm, sizeof(nm), "/tmp/f_%02d.ppm", n++); save(nm); }
    }
    return 0;
}
