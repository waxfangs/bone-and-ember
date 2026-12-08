/* Renders screens to PPM files for checking the look. */
#include "../ui.h"
#include "../gfx.h"
#include "../game.h"
#include <stdio.h>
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
    ui_debug_profile(140, 1);
    ui_debug_state(0); run(2); save("/tmp/s_title.ppm");
    ui_debug_state(8); run(1.5f); save("/tmp/s_town.ppm");
    press(B_LEFT); press(B_LEFT); run(0.3f); save("/tmp/s_town2.ppm");
    ui_debug_state(9); run(1); save("/tmp/s_barracks.ppm");
    ui_debug_state(10); run(1); save("/tmp/s_party8.ppm");
    { int c2[3] = { 7, 4, 6 }; ui_debug_start(c2, 0); run(14); save("/tmp/s_newheroes.ppm"); }
    { int c2[3] = { 5, 0, 2 }; ui_debug_start(c2, 1); run(14); save("/tmp/s_alch.ppm"); }
    int cls[3] = { 0, 1, 3 };
    ui_debug_start(cls, 0); run(14); save("/tmp/s_choose.ppm");
    press(B_X); run(0.2f); save("/tmp/s_target.ppm");
    ui_debug_start(cls, 1); run(6); save("/tmp/s_elite.ppm");
    ui_debug_start(cls, 2); run(6); save("/tmp/s_boss.ppm");
    ui_debug_state(2); run(0.5f); save("/tmp/s_reward.ppm");
    ui_debug_state(7); run(1); save("/tmp/s_map.ppm");
    const int sc[][2] = { { RT_TREASURE, 0 }, { RT_SHRINE, 1 }, { RT_CAMPFIRE, 0 }, { RT_MERCHANT, 0 }, { RT_EVENT, 0 }, { RT_EVENT, 1 }, { RT_EVENT, 2 }, { RT_EVENT, 3 }, { RT_EVENT, 4 }, { RT_SECRET, 0 } };
    for (int i = 0; i < 10; i++) { char n[64]; ui_debug_scene(sc[i][0], sc[i][1]); run(0.5f); snprintf(n, sizeof(n), "/tmp/sc_%d.ppm", i); save(n); }
    ui_debug_scene(RT_MERCHANT, 0); press(B_DOWN); run(0.2f); save("/tmp/sc_merchant2.ppm");
    ui_debug_scene(RT_CAMPFIRE, 0); press(B_DOWN); press(B_A); run(0.2f); save("/tmp/sc_train.ppm");
    press(B_A); run(0.2f); save("/tmp/s_pick.ppm");
    ui_debug_state(3); run(0.5f); save("/tmp/s_end.ppm");
    ui_debug_state(6); ui_debug_state(5); ui_draw(frame); save("/tmp/s_help.ppm");
    ui_debug_state(6); ui_debug_state(4); ui_draw(frame); save("/tmp/s_pause.ppm");
    return 0;
}
