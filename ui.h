/* Bone and Ember - screens, animation and input. */
#ifndef UI_H
#define UI_H
#include <stdint.h>

enum { B_UP, B_DOWN, B_LEFT, B_RIGHT, B_A, B_B, B_X, B_Y,
       B_L1, B_R1, B_L2, B_R2, B_START, B_SELECT, B_MENU, B_COUNT };

void ui_init(unsigned seed);
void ui_press(int b);
void ui_release(int b);
void ui_update(float dt);
void ui_draw(uint32_t *frame);
int  ui_quit_requested(void);

/* for tests and screenshots */
void ui_debug_start(const int cls[3], int room);
void ui_debug_state(int which);
void ui_debug_info(int *st, int *room, int *bstate);
void ui_debug_scene(int type, int variant);
void ui_debug_profile(int gold, int all);

#endif
