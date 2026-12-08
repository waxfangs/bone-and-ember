/* Bone and Ember - small synthesized sound effects (no audio files). */
#ifndef AUDIO_H
#define AUDIO_H

enum { SFX_HIT, SFX_CRIT, SFX_BLOCK, SFX_SLASH, SFX_FIRE, SFX_HOLY, SFX_HEAL, SFX_WARD, SFX_DEATH,
       SFX_TICK, SFX_CONFIRM, SFX_BACK, SFX_BITE, SFX_BUFF, SFX_WIN, SFX_LOSE, SFX_BOSS, SFX_STEP,
       SFX_KNIFE, SFX_REWARD, SFX_SONG, SFX_COIN, NSFX };

extern int audio_on;
int  audio_init(void);
void audio_close(void);
void sfx(int id);

#endif
