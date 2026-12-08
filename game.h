/* Bone and Ember - rules: classes, skills, monsters, relics, turn-based combat and the run. */
#ifndef GAME_H
#define GAME_H

enum { CL_KNIGHT, CL_ROGUE, CL_PRIEST, CL_MAGE, NCLASS };
enum { C_SCORCH, C_BLEED, C_ROT, C_DAZE, C_CRACK, C_WARD, C_TAUNT, C_KINDLE, NCOND };

/* who a hero skill can be aimed at */
enum { T_MELEE, T_ANY, T_ALL_EN, T_FRONT2, T_ALLY, T_SELF, T_PARTY, T_OTHER_ALLY };
/* who a monster move goes for */
enum { MT_MELEE, MT_ANY, MT_LOWEST, MT_ALL, MT_SELF, MT_BACK };
/* intent icons */
enum { IC_ATTACK, IC_MULTI, IC_BLOCK, IC_FIRE, IC_BLEED, IC_ROT, IC_BUFF, IC_SUMMON, IC_DAZED, IC_HEAL };
/* how an action looks */
enum { FX_SLASH, FX_STAB, FX_BOLT, FX_HOLY, FX_HEAL, FX_WARD, FX_BLAST, FX_BITE, FX_SWEEP, FX_KNIVES, FX_BUFF, FX_SWAP, FX_BREATH };
/* extra rules on a skill */
enum { SP_NONE, SP_VS_CRACKED, SP_VS_UNDEAD, SP_CLEANSE, SP_SWAP, SP_VS_SCORCHED, SP_SUMMON };

typedef struct {
    const char *name;      /* 7 letters at most, it sits on a button */
    const char *desc;      /* one line under the battle */
    int target, dmin, dmax, hits, heal;
    int cond, cturns, cchance;   /* condition put on each target (chance in %) */
    int cooldown, fx, special, bonus;
} Skill;

typedef struct {
    const char *name;
    int target, dmin, dmax, heal;
    int cond, cturns, cchance, self_cond;
    int icon, fx, weight;
} Move;

enum { M_RATTLEBONES, M_RAT, M_WRAITH, M_GHOUL, M_KILN, M_WYRM, NMON };
typedef struct {
    const char *name;
    int hp, spd, undead, big, nmoves;
    Move mv[5];
} MonType;

typedef struct {
    const char *name, *role;
    int hp, spd;
    int start[4];       /* skill ids */
    int extra[3];       /* skills that can be found */
} ClassDef;

enum { R_EMBERHEART, R_LENS, R_SAINT, R_BELL, R_CROWN, R_TOOTH, R_WHET, R_RING, R_IDOL, R_TINDER, NRELIC };
typedef struct { const char *name, *desc; } RelicDef;

extern const Skill SKILLS[];
extern const MonType MONS[NMON];
extern const ClassDef CLASSES[NCLASS];
extern const RelicDef RELICS[NRELIC];
extern const char *COND_NAMES[NCOND];

#define NU 7          /* units 0-2 heroes, 3-6 monsters */
#define FIRST_MON 3

typedef struct {
    int alive, hero, type, hp, maxhp, spd, slot, big, undead;
    int skill[4], cd[4], just_used;
    int cond[NCOND];
    int intent, itarget;        /* monsters: planned move and target (-1 = everyone) */
    /* drawing state, owned by the screen code */
    float x, lunge, flash, alpha, shake, dead_t, appear;
} Unit;

enum { EV_DMG, EV_BLOCK, EV_HEAL, EV_COND, EV_DEATH, EV_TICK, EV_CLEANSE, EV_SWAP, EV_SUMMON, EV_MISS };
typedef struct { int type, unit, value, flag, src; } Event;

typedef struct {
    Unit u[NU];
    int order[NU], norder, turn_i, round;
    int actor;
    int emberheart_used, summoned, boss_step;
    Event ev[96]; int nev;
} Battle;

enum { ROOM_FIGHT, ROOM_ELITE, ROOM_BOSS };
#define NROOMS 7
typedef struct {
    int cls[3];
    Unit hero[3];               /* kept between fights */
    int relic[NRELIC];
    int room, kind[NROOMS], comp[NROOMS][4];
    int rounds, kills;
    Battle b;
} Run;

void rng_seed(unsigned s);
int  rnd(int lo, int hi);       /* inclusive */

void run_new(Run *r, const int cls[3]);
void battle_start(Run *r);
void battle_finish(Run *r);     /* copies heroes back, fallen heroes get up */

void battle_new_round(Run *r);
int  battle_next_actor(Run *r); /* -1 = round over; runs start-of-turn effects */
int  unit_skips_turn(Run *r, int a);
int  skill_ready(const Unit *u, int k);
int  skill_targets(Run *r, int actor, int skill, int *out);   /* valid targets */
int  skill_needs_target(int skill);
void skill_preview(Run *r, int actor, int skill, int target, int *lo, int *hi);
void hero_act(Run *r, int actor, int skill, int target);
void monster_act(Run *r, int actor);
void end_turn(Run *r, int actor);
void compact_monsters(Run *r);
int  battle_result(Run *r);     /* 0 going, 1 won, -1 party fell */
int  monster_target_now(Run *r, int actor);   /* re-aims if needed */
int  hero_at_slot(Run *r, int slot);

/* rewards */
enum { RW_SKILL, RW_RELIC, RW_REST, RW_GOLDLESS };
typedef struct { int type, hero, skill, relic; } Reward;
void rewards_roll(Run *r, Reward out[3]);
void reward_take(Run *r, const Reward *w, int replace_slot);

#endif
