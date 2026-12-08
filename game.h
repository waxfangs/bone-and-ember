/* Bone and Ember - rules: classes, skills, monsters, relics, turn-based combat and the run. */
#ifndef GAME_H
#define GAME_H

enum { CL_KNIGHT, CL_ROGUE, CL_PRIEST, CL_MAGE, CL_RANGER, CL_ALCHEMIST, CL_BARD, CL_BONEWRIGHT, NCLASS };
#define NSTARTCLASS 4
enum { C_SCORCH, C_BLEED, C_ROT, C_DAZE, C_CRACK, C_WARD, C_TAUNT, C_KINDLE, NCOND };

/* who a hero skill can be aimed at */
enum { T_MELEE, T_ANY, T_ALL_EN, T_FRONT2, T_ALLY, T_SELF, T_PARTY, T_OTHER_ALLY };
/* who a monster move goes for */
enum { MT_MELEE, MT_ANY, MT_LOWEST, MT_ALL, MT_SELF, MT_BACK };
/* intent icons */
enum { IC_ATTACK, IC_MULTI, IC_BLOCK, IC_FIRE, IC_BLEED, IC_ROT, IC_BUFF, IC_SUMMON, IC_DAZED, IC_HEAL };
/* how an action looks */
enum { FX_SLASH, FX_STAB, FX_BOLT, FX_HOLY, FX_HEAL, FX_WARD, FX_BLAST, FX_BITE, FX_SWEEP, FX_KNIVES, FX_BUFF, FX_SWAP, FX_BREATH, FX_ARROW, FX_SONG };
/* extra rules on a skill */
enum { SP_NONE, SP_VS_CRACKED, SP_VS_UNDEAD, SP_CLEANSE, SP_SWAP, SP_VS_SCORCHED, SP_SUMMON,
       SP_PIERCE, SP_SPLASH, SP_ACID, SP_ROUSE, SP_DIRGE, SP_DRAIN, SP_FRONT_WARD, SP_SNARE, SP_VS_BACK };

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

enum { M_RATTLEBONES, M_RAT, M_WRAITH, M_GHOUL, M_KILN, M_WYRM, M_MIMIC, NMON };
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
    int skill[4], cd[4], up[4], just_used;
    int cond[NCOND];
    int intent, itarget;        /* monsters: planned move and target (-1 = everyone) */
    /* drawing state, owned by the screen code */
    float x, lunge, flash, alpha, shake, dead_t, appear;
} Unit;

enum { EV_DMG, EV_BLOCK, EV_HEAL, EV_COND, EV_DEATH, EV_TICK, EV_CLEANSE, EV_SWAP, EV_SUMMON, EV_MISS };
typedef struct { int type, unit, value, flag, src; } Event;

typedef struct {
    Unit u[NU];
    int order[24], norder, turn_i, round;
    int snare, hero_hits;
    int actor;
    int emberheart_used, summoned, boss_step;
    Event ev[96]; int nev;
} Battle;

/* the floor: rooms on a grid, Binding of Isaac style */
#define MAPW 7
#define MAPH 5
#define MAXROOMS 16
enum { RT_START, RT_FIGHT, RT_ELITE, RT_BOSS, RT_TREASURE, RT_SHRINE, RT_CAMPFIRE, RT_MERCHANT, RT_EVENT, RT_SECRET, NRT };
typedef struct {
    int x, y, type, dist;
    int visited, seen, cleared, searched, variant;
    int comp[4];
} Room;

enum { EVT_WELL, EVT_ADVENTURER, EVT_ORACLE, EVT_GHOUL, EVT_CANDLES, NEVT };
enum { SHR_BLOOD, SHR_EMBER, SHR_SAINT, SHR_SKULL, NSHR };

typedef struct {
    int cls[3];
    Unit hero[3];               /* kept between fights */
    int relic[NRELIC];
    Room rooms[MAXROOMS];
    int nrooms, cur, secret_found;
    int grid[MAPH][MAPW];       /* room index, or -1 */
    int gold, rounds, kills, explored;
    int dmg_bonus, dmg_taken, next_ward;
    int shop_hero, shop_skill, shop_relic, shop_sold[4];
    int fight_comp_override[4], override_on;   /* events that start a fight */
    int danger, carto, market, shop_relic2;
    int relic_ok[NRELIC];        /* relics that can turn up anywhere (the rest hide in vaults and elites) */
    int relics_gained, unlock_mask;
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
enum { RW_SKILL, RW_RELIC, RW_REST, RW_GOLD };
enum { RWK_FIGHT, RWK_ELITE, RWK_CHEST };
typedef struct { int type, hero, skill, relic, amount; } Reward;
void rewards_roll(Run *r, Reward out[3], int kind);
void reward_take(Run *r, const Reward *w, int replace_slot);

/* the floor */
void floor_generate(Run *r);
int  room_at(Run *r, int x, int y);
int  room_neighbour(Run *r, int room, int dir);   /* 0 up 1 down 2 left 3 right; -1 = none */
void room_enter(Run *r, int room);                 /* marks visited, reveals neighbours */
int  room_search(Run *r);                          /* 1 = found the secret room */
int  room_is_fight(int type);
int  fight_gold(Run *r);

/* out of combat */
int  random_new_skill(Run *r, int hero);           /* a skill this hero doesn't have, or -1 */
int  random_free_relic(Run *r);
int  random_relic_any(Run *r, int allow_locked);
void gain_relic(Run *r, int relic);
void heal_party(Run *r, int pct);
void hurt_hero(Run *r, int h, int amount);         /* never below 1 */
void upgrade_skill(Run *r, int h, int slot);
extern const char *SHRINE_NAMES[NSHR], *SHRINE_TEXT[NSHR];

/* between runs: what the town remembers */
enum { UP_FORGE, UP_CHAPEL, UP_CARTO, UP_MARKET, NUP };
typedef struct {
    int gold;
    int unlocked[NCLASS], hired[NCLASS];
    int up[NUP];
    int danger;
    int relic_found[NRELIC];
    int runs, wins, falls;
} Profile;
extern const int UP_MAX[NUP], UP_COST[NUP][2], HIRE_COST;
extern const char *UNLOCK_HINT[NCLASS];
void profile_default(Profile *p);
int  profile_save(const Profile *p, const char *path);
int  profile_load(Profile *p, const char *path);
void run_apply_profile(Run *r, const Profile *p);
int  shop_price(const Run *r, int item);

/* saving */
int  run_save(const Run *r, const char *path);
int  run_load(Run *r, const char *path);

#endif
