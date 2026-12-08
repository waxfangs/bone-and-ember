/* Bone and Ember - the figures, the dungeon and the little icons. */
#ifndef ART_H
#define ART_H
#include "gfx.h"

extern Col FIG, ACC;     /* colours the next figure is drawn in */

void art_background(uint32_t *buf, Col acc, int boss_room);
void art_torches(float t, Col acc);
void heroes_init(void);                       /* draws every hero pose once, at start-up */
void art_hero(int cls, float x, float by, float t, float lean, float scale);
void art_hero_pose(int cls, float x, float by, float t, float atk, float scale);
float hero_height(int cls);
float monster_height(int type);
void art_monster_pose(int type, float x, float by, float t, float atk, float scale);
void art_monster(int type, float x, float by, float t, float lean, float scale);
float art_top(int hero, int type);           /* how tall the figure is (for markers) */
float art_halfwidth(int hero, int type);
extern const float TOWN_X[6];
void art_town_background(uint32_t *buf);
void art_town_lights(float t, Col gold, Col ember);
void art_icon(int icon, float cx, float cy, Col c, float a);
void art_cond(int cond, float cx, float cy, float a);

#endif
