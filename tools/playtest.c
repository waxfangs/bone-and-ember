/* Mashes buttons through many runs to look for crashes, hangs and stuck screens. */
#include "../ui.h"
#include "../gfx.h"
#include <stdio.h>
#include <stdlib.h>
static uint32_t frame[SW * SH];
int main(int argc, char **argv)
{
    int secs = argc > 1 ? atoi(argv[1]) : 3600;
    ui_init(11);
    srand(5);
    const int B[] = { B_A, B_A, B_A, B_B, B_X, B_Y, B_LEFT, B_RIGHT, B_L1, B_UP, B_DOWN, B_A };
    int held = -1, frames = secs * 30;
    for (int f = 0; f < frames; f++) {
        if (f % 7 == 0) {
            if (held >= 0) { ui_release(held); held = -1; }
            else { held = B[rand() % 12]; ui_press(held); }
        }
        ui_update(1 / 30.f);
        if (f % 3 == 0) ui_draw(frame);
        if (ui_quit_requested()) { printf("quit requested at frame %d\n", f); break; }
        static int ls = -1, lr = -1, ends = 0, wins = 0, maxroom = 0, same = 0, lb = -1;
        int s, r, b; ui_debug_info(&s, &r, &b);
        if (s != ls || r != lr || b != lb) { same = 0; if (s == 5 && ls != 5) { ends++; if (r == 6) wins++; } if (r > maxroom) maxroom = r; }
        else if (++same > 30 * 120 && s == 2 && b != 4 && b != 5) { printf("STUCK state %d room %d bst %d\n", s, r, b); return 1; }
        ls = s; lr = r; lb = b;
        if (f == frames - 1) printf("runs ended %d, max room %d\n", ends, maxroom + 1);
    }
    printf("done\n");
    return 0;
}
