/* Renders screens to PPM files for checking the look. */
#include "../ui.h"
#include "../gfx.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint32_t frame[SW * SH];
static void save(const char *name)
{
    FILE *f = fopen(name, "wb");
    fprintf(f, "P6\n%d %d\n255\n", SW, SH);
    for (int i = 0; i < SW * SH; i++) { unsigned char p[3] = { frame[i] >> 16, frame[i] >> 8, frame[i] }; fwrite(p, 1, 3, f); }
    fclose(f);
}
static void run(float secs) { for (float t = 0; t < secs; t += 1 / 30.f) { ui_update(1 / 30.f); ui_draw(frame); } }
static void press(int b) { ui_press(b); ui_update(1 / 30.f); ui_draw(frame); ui_release(b); }
int main(void)
{
    ui_init(3);
    ui_debug_state(0); run(2); save("/tmp/s_title.ppm");
    ui_debug_state(1); run(1); save("/tmp/s_party.ppm");
    int cls[3] = { 0, 1, 3 };
    ui_debug_start(cls, 2); run(0.8f); save("/tmp/s_intro.ppm");
    /* wait until a hero is choosing */
    for (int i = 0; i < 400; i++) { run(0.1f); }
    save("/tmp/s_choose.ppm");
    press(B_X); run(0.2f); save("/tmp/s_target.ppm");
    press(B_A); run(0.36f); save("/tmp/s_impact.ppm");
    run(3); save("/tmp/s_later.ppm");
    ui_debug_start(cls, 4); run(6); save("/tmp/s_elite.ppm");
    ui_debug_start(cls, 6); run(6); save("/tmp/s_boss.ppm");
    ui_debug_state(2); run(0.5f); save("/tmp/s_reward.ppm");
    ui_debug_state(3); run(0.5f); save("/tmp/s_end.ppm");
    ui_debug_state(6); ui_debug_state(4); ui_draw(frame); save("/tmp/s_pause.ppm");
    ui_debug_state(6); ui_debug_state(5); ui_draw(frame); save("/tmp/s_help.ppm");
    return 0;
}
