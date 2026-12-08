#include "../ui.h"
#include "../gfx.h"
#include <stdio.h>
#include <time.h>
static uint32_t frame[SW * SH];
static double now(void) { struct timespec t; clock_gettime(CLOCK_MONOTONIC, &t); return t.tv_sec + t.tv_nsec * 1e-9; }
int main(void)
{
    ui_init(1);
    int cls[3] = { 0, 2, 3 };
    for (int room = 0; room < 7; room += 2) {
        ui_debug_start(cls, room);
        for (int i = 0; i < 60; i++) { ui_update(1 / 30.f); ui_draw(frame); }
        double t0 = now();
        for (int i = 0; i < 300; i++) { ui_update(1 / 30.f); ui_draw(frame); }
        printf("room %d: %.2f ms per frame\n", room + 1, (now() - t0) / 300 * 1000);
    }
    ui_debug_state(0);
    double t0 = now();
    for (int i = 0; i < 300; i++) { ui_update(1 / 30.f); ui_draw(frame); }
    printf("title: %.2f ms\n", (now() - t0) / 300 * 1000);
}
