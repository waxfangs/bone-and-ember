/* Bone and Ember - the rules. Nothing here draws or plays sound: actions write Events
 * that the screen code turns into numbers, flashes and noises. */
#include "game.h"
#include <string.h>
#include <stdio.h>

enum { SP_BLESS = 100 };

/*            name       desc                                        target    min max hits heal cond     turns  %   cd  fx        special        bonus */
const Skill SKILLS[] = {
    /* Knight */
    { "CLEAVE",  "HITS THE FRONT TWO ENEMIES FOR 3-5",       T_FRONT2,   3, 5, 1, 0, -1,       0,   0,  0, FX_SLASH,  SP_NONE, 0 },
    { "BULWARK", "WARDS AN ALLY: BLOCKS THE NEXT HIT",       T_ALLY,     0, 0, 0, 0, C_WARD,   1, 100,  1, FX_WARD,   SP_NONE, 0 },
    { "TAUNT",   "ENEMIES MUST ATTACK THE KNIGHT, 2 TURNS",  T_SELF,     0, 0, 0, 0, C_TAUNT,  2, 100,  3, FX_BUFF,   SP_NONE, 0 },
    { "RALLY",   "THE KNIGHT HEALS 8",                       T_SELF,     0, 0, 0, 8, -1,       0,   0,  2, FX_HEAL,   SP_NONE, 0 },
    { "BASH",    "HITS FOR 2-4 AND MAY DAZE (50%)",          T_MELEE,    2, 4, 1, 0, C_DAZE,   1,  50,  2, FX_SLASH,  SP_NONE, 0 },
    { "WARCRY",  "THE WHOLE PARTY'S NEXT HIT DEALS +50%",    T_PARTY,    0, 0, 0, 0, C_KINDLE, 1, 100,  3, FX_BUFF,   SP_NONE, 0 },
    { "BASTION", "WARDS THE WHOLE PARTY",                    T_PARTY,    0, 0, 0, 0, C_WARD,   1, 100,  4, FX_WARD,   SP_NONE, 0 },
    /* Rogue */
    { "STAB",    "HITS FOR 4-7, +3 ON A CRACKED ENEMY",      T_MELEE,    4, 7, 1, 0, -1,       0,   0,  0, FX_STAB,   SP_VS_CRACKED, 3 },
    { "SMOKE",   "DODGE THE NEXT ATTACK",                    T_SELF,     0, 0, 0, 0, C_WARD,   1, 100,  2, FX_WARD,   SP_NONE, 0 },
    { "EXPOSE",  "HITS FOR 1-2 AND CRACKS: +50% DAMAGE",     T_ANY,      1, 2, 1, 0, C_CRACK,  2, 100,  1, FX_KNIVES, SP_NONE, 0 },
    { "KNIVES",  "TWO THROWN KNIVES, 2-3 EACH",              T_ANY,      2, 3, 2, 0, -1,       0,   0,  1, FX_KNIVES, SP_NONE, 0 },
    { "GASH",    "HITS FOR 2-3 AND BLEEDS",                  T_MELEE,    2, 3, 1, 0, C_BLEED,  3, 100,  1, FX_STAB,   SP_NONE, 0 },
    { "FAN",     "KNIVES AT ALL ENEMIES 1-3, MAY BLEED",     T_ALL_EN,   1, 3, 1, 0, C_BLEED,  2,  50,  2, FX_KNIVES, SP_NONE, 0 },
    { "SHADOW",  "A HUGE HIT FOR 7-11",                      T_MELEE,    7,11, 1, 0, -1,       0,   0,  3, FX_STAB,   SP_VS_CRACKED, 3 },
    /* Priest */
    { "MEND",    "HEALS AN ALLY 7",                          T_ALLY,     0, 0, 0, 7, -1,       0,   0,  0, FX_HEAL,   SP_NONE, 0 },
    { "HALO",    "WARDS THE WHOLE PARTY",                    T_PARTY,    0, 0, 0, 0, C_WARD,   1, 100,  3, FX_WARD,   SP_NONE, 0 },
    { "SMITE",   "HOLY LIGHT 3-5, +3 ON UNDEAD",             T_ANY,      3, 5, 1, 0, -1,       0,   0,  0, FX_HOLY,   SP_VS_UNDEAD, 3 },
    { "CLEANSE", "CLEARS AN ALLY'S CONDITIONS, HEALS 3",     T_ALLY,     0, 0, 0, 3, -1,       0,   0,  1, FX_HEAL,   SP_CLEANSE, 0 },
    { "PRAYER",  "HEALS THE WHOLE PARTY 4",                  T_PARTY,    0, 0, 0, 4, -1,       0,   0,  2, FX_HEAL,   SP_NONE, 0 },
    { "JUDGE",   "HOLY LIGHT 2-3 THAT DAZES",                T_ANY,      2, 3, 1, 0, C_DAZE,   1, 100,  3, FX_HOLY,   SP_VS_UNDEAD, 2 },
    { "BLESS",   "AN ALLY GETS A WARD AND +50% NEXT HIT",    T_ALLY,     0, 0, 0, 0, -1,       0,   0,  2, FX_BUFF,   SP_BLESS, 0 },
    /* Ember Mage */
    { "CINDER",  "HITS FOR 3-5 AND SCORCHES",                T_ANY,      3, 5, 1, 0, C_SCORCH, 2, 100,  0, FX_BOLT,   SP_NONE, 0 },
    { "BLAZE",   "FIRE ON ALL ENEMIES, 2-4 EACH",            T_ALL_EN,   2, 4, 1, 0, -1,       0,   0,  2, FX_BLAST,  SP_NONE, 0 },
    { "KINDLE",  "AN ALLY'S NEXT HIT DEALS +50%",            T_OTHER_ALLY,0,0, 0, 0, C_KINDLE, 1, 100,  1, FX_BUFF,   SP_NONE, 0 },
    { "ASHWALK", "SWAP PLACES WITH AN ALLY AND GAIN A WARD", T_OTHER_ALLY,0,0, 0, 0, -1,       0,   0,  1, FX_SWAP,   SP_SWAP, 0 },
    { "INFERNO", "SCORCHES EVERY ENEMY FOR 3 TURNS",         T_ALL_EN,   1, 2, 1, 0, C_SCORCH, 3, 100,  3, FX_BLAST,  SP_NONE, 0 },
    { "PYRE",    "HITS FOR 5-8, +4 ON A SCORCHED ENEMY",     T_ANY,      5, 8, 1, 0, -1,       0,   0,  2, FX_BOLT,   SP_VS_SCORCHED, 4 },
    { "EMBERS",  "THREE EMBERS, 1-3 EACH",                   T_ANY,      1, 3, 3, 0, -1,       0,   0,  1, FX_BOLT,   SP_NONE, 0 },
};

const ClassDef CLASSES[NCLASS] = {
    { "KNIGHT",     "FRONT-LINE PROTECTOR",  32, 3, {  0,  1,  2,  3 }, {  4,  5,  6 } },
    { "ROGUE",      "SINGLE-TARGET STRIKER", 22, 7, {  7,  8,  9, 10 }, { 11, 12, 13 } },
    { "PRIEST",     "HEALER AND SUPPORT",    24, 4, { 14, 15, 16, 17 }, { 18, 19, 20 } },
    { "EMBER MAGE", "RANGED SPELLCASTER",    19, 5, { 21, 22, 23, 24 }, { 25, 26, 27 } },
};

/*  name, target, min, max, heal, cond, turns, %, self_cond, icon, fx, weight */
const MonType MONS[NMON] = {
    { "RATTLEBONES", 20, 4, 1, 0, 2, {
        { "SLASH",   MT_MELEE, 4, 6, 0, -1,       0,   0, -1,       IC_ATTACK, FX_SLASH, 3 },
        { "BRACE",   MT_SELF,  0, 0, 0, -1,       0,   0, C_WARD,   IC_BLOCK,  FX_WARD,  1 } } },
    { "CRYPT RAT",   10, 8, 0, 0, 1, {
        { "BITE",    MT_MELEE, 2, 4, 0, C_BLEED,  2,  50, -1,       IC_BLEED,  FX_BITE,  1 } } },
    { "CANDLE WRAITH",16, 5, 1, 0, 2, {
        { "WAX BOLT",MT_ANY,   3, 4, 0, C_SCORCH, 2, 100, -1,       IC_FIRE,   FX_BOLT,  3 },
        { "WAIL",    MT_ALL,   1, 2, 0, -1,       0,   0, -1,       IC_MULTI,  FX_BLAST, 1 } } },
    { "ASH GHOUL",   32, 2, 1, 0, 2, {
        { "MAUL",    MT_MELEE, 6, 8, 0, -1,       0,   0, -1,       IC_ATTACK, FX_SLASH, 2 },
        { "ROT BITE",MT_MELEE, 2, 4, 0, C_ROT,    3, 100, -1,       IC_ROT,    FX_BITE,  2 } } },
    { "KILN KNIGHT", 58, 3, 0, 1, 3, {
        { "CLEAVE",  MT_MELEE, 4, 6, 0, -1,       0,   0, -1,       IC_MULTI,  FX_SWEEP, 2 },
        { "STOKE",   MT_SELF,  0, 0, 0, -1,       0,   0, C_KINDLE, IC_BUFF,   FX_BUFF,  1 },
        { "SLAG",    MT_ANY,   3, 5, 0, C_SCORCH, 2, 100, -1,       IC_FIRE,   FX_BOLT,  1 } } },
    { "BONE WYRM",  100, 4, 1, 2, 5, {
        { "BITE",    MT_MELEE, 7,10, 0, -1,       0,   0, -1,       IC_ATTACK, FX_BITE,  0 },
        { "TAIL SWEEP",MT_ALL, 3, 5, 0, -1,       0,   0, -1,       IC_MULTI,  FX_SWEEP, 0 },
        { "COIL",    MT_SELF,  0, 0, 0, -1,       0,   0, C_KINDLE, IC_BUFF,   FX_BUFF,  0 },
        { "BREATH",  MT_ALL,   2, 3, 0, C_SCORCH, 2, 100, -1,       IC_FIRE,   FX_BREATH,0 },
        { "CALL BONES",MT_SELF,0, 0, 0, -1,       0,   0, -1,       IC_SUMMON, FX_BUFF,  0 } } },
    { "MIMIC",       30, 5, 0, 0, 2, {
        { "CHOMP",   MT_MELEE, 5, 8, 0, -1,       0,   0, -1,       IC_ATTACK, FX_BITE,  2 },
        { "TONGUE",  MT_ANY,   2, 4, 0, C_DAZE,   1,  40, -1,       IC_DAZED,  FX_STAB,  1 } } },
};

const RelicDef RELICS[NRELIC] = {
    { "EMBER HEART",   "YOUR FIRST HIT EACH FIGHT SCORCHES" },
    { "CRACKED LENS",  "CRITICAL HITS ARE MORE LIKELY" },
    { "SAINT'S FINGER","DEFEATING AN ENEMY HEALS THAT HERO 4" },
    { "DROWNED BELL",  "ENEMIES ACT LAST IN THE FIRST ROUND" },
    { "HOLLOW CROWN",  "SKILLS COOL DOWN FASTER, LESS HEALTH" },
    { "RAT KING'S TOOTH","BLEED LASTS TWICE AS LONG" },
    { "WHETSTONE",     "EVERY HIT DEALS 1 MORE DAMAGE" },
    { "IRON RING",     "EVERY HERO GAINS 4 HEALTH" },
    { "ASH IDOL",      "HEROES START EACH FIGHT WITH A WARD" },
    { "TINDERBOX",     "SCORCH BURNS FOR 3 INSTEAD OF 2" },
};

const char *COND_NAMES[NCOND] = { "SCORCH", "BLEED", "ROT", "DAZE", "CRACK", "WARD", "TAUNT", "KINDLE" };

/* ---------- random ---------- */
static unsigned rs = 0x1234567u;
void rng_seed(unsigned s) { rs = s ? s : 1; }
static unsigned rnext(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
int rnd(int lo, int hi) { return hi <= lo ? lo : lo + (int)(rnext() % (unsigned)(hi - lo + 1)); }

/* ---------- helpers ---------- */
static Battle *B(Run *r) { return &r->b; }
static void ev(Run *r, int type, int unit, int value, int flag, int src)
{
    Battle *b = B(r);
    if (b->nev >= (int)(sizeof(b->ev) / sizeof(b->ev[0]))) return;
    Event e = { type, unit, value, flag, src };
    b->ev[b->nev++] = e;
}

/* living units of one side, front first */
static int side_list(Run *r, int heroes, int *out)
{
    Battle *b = B(r);
    int n = 0, lo = heroes ? 0 : FIRST_MON, hi = heroes ? FIRST_MON : NU;
    for (int s = 0; s < 8; s++)
        for (int i = lo; i < hi; i++)
            if (b->u[i].alive && b->u[i].slot == s) out[n++] = i;
    return n;
}

int hero_at_slot(Run *r, int slot)
{
    for (int i = 0; i < FIRST_MON; i++) if (B(r)->u[i].alive && B(r)->u[i].slot == slot) return i;
    return -1;
}

static void init_hero(Unit *u, int cls)
{
    memset(u, 0, sizeof(*u));
    u->alive = 1; u->hero = 1; u->type = cls;
    u->hp = u->maxhp = CLASSES[cls].hp;
    u->spd = CLASSES[cls].spd;
    for (int k = 0; k < 4; k++) u->skill[k] = CLASSES[cls].start[k];
    u->just_used = -1;
}

static void init_mon(Unit *u, int type, int slot)
{
    memset(u, 0, sizeof(*u));
    u->alive = 1; u->type = type; u->slot = slot;
    u->hp = u->maxhp = MONS[type].hp;
    u->spd = MONS[type].spd;
    u->undead = MONS[type].undead;
    u->big = MONS[type].big;
    u->intent = 0; u->itarget = -1;
    u->just_used = -1;
}

/* ---------- the run ---------- */
void run_new(Run *r, const int cls[3])
{
    memset(r, 0, sizeof(*r));
    for (int i = 0; i < 3; i++) {
        r->cls[i] = cls[i];
        init_hero(&r->hero[i], cls[i]);
        r->hero[i].slot = i;
    }
    floor_generate(r);
}

void battle_start(Run *r)
{
    Battle *b = B(r);
    memset(b, 0, sizeof(*b));
    for (int i = 0; i < 3; i++) {
        b->u[i] = r->hero[i];
        memset(b->u[i].cond, 0, sizeof(b->u[i].cond));
        memset(b->u[i].cd, 0, sizeof(b->u[i].cd));
        b->u[i].just_used = -1;
        if (r->relic[R_IDOL]) b->u[i].cond[C_WARD] = 1;
    }
    if (r->next_ward) { for (int i = 0; i < 3; i++) b->u[i].cond[C_WARD] = 1; r->next_ward = 0; }
    const int *comp = r->override_on ? r->fight_comp_override : r->rooms[r->cur].comp;
    int s = 0;
    for (int i = 0; i < 4; i++)
        if (comp[i] >= 0) { init_mon(&b->u[FIRST_MON + s], comp[i], s); s++; }
    battle_new_round(r);
}

void battle_finish(Run *r)
{
    Battle *b = B(r);
    int order[3], n = 0;
    for (int s = 0; s < 3; s++)
        for (int i = 0; i < 3; i++) if (b->u[i].alive && b->u[i].slot == s) order[n++] = i;
    for (int i = 0; i < 3; i++) if (!b->u[i].alive) order[n++] = i;
    for (int k = 0; k < 3; k++) {
        int i = order[k];
        Unit *u = &b->u[i];
        if (!u->alive) { u->alive = 1; u->hp = u->maxhp * 3 / 10; if (u->hp < 1) u->hp = 1; }
        else { u->hp += u->maxhp / 20; if (u->hp > u->maxhp) u->hp = u->maxhp; }   /* catch their breath */
        memset(u->cond, 0, sizeof(u->cond));
        u->slot = k;
        r->hero[i] = *u;
    }
}

/* ---------- intents ---------- */
static int any_taunt(Run *r)
{
    for (int i = 0; i < FIRST_MON; i++) if (B(r)->u[i].alive && B(r)->u[i].cond[C_TAUNT]) return i;
    return -1;
}

static int pick_target(Run *r, int tgt)
{
    int L[3], n = side_list(r, 1, L);
    if (!n) return -1;
    if (tgt == MT_ALL) return -1;
    int t = any_taunt(r);
    if (t >= 0) return t;
    switch (tgt) {
    case MT_MELEE: return L[rnd(0, n < 2 ? n - 1 : 1)];
    case MT_ANY:   return L[rnd(0, n - 1)];
    case MT_BACK:  return L[n - 1];
    case MT_LOWEST: { int best = L[0]; for (int i = 1; i < n; i++) if (B(r)->u[L[i]].hp < B(r)->u[best].hp) best = L[i]; return best; }
    }
    return L[0];
}

static void choose_intent(Run *r, int m)
{
    Battle *b = B(r);
    Unit *u = &b->u[m];
    const MonType *t = &MONS[u->type];
    if (u->cond[C_DAZE]) { u->intent = -1; u->itarget = -1; return; }
    int k = 0;
    if (u->type == M_WYRM) {
        static const int PAT[4] = { 0, 1, 2, 3 };
        if (!b->summoned && u->hp * 2 < u->maxhp) k = 4;
        else { k = PAT[b->boss_step % 4]; }
    } else {
        int tot = 0, w[5];
        for (int i = 0; i < t->nmoves; i++) {
            w[i] = t->mv[i].weight;
            if (t->mv[i].self_cond >= 0 && u->cond[t->mv[i].self_cond]) w[i] = 0;
            tot += w[i];
        }
        int x = rnd(1, tot > 0 ? tot : 1);
        for (k = 0; k < t->nmoves - 1; k++) { x -= w[k]; if (x <= 0) break; }
    }
    u->intent = k;
    const Move *mv = &t->mv[k];
    u->itarget = mv->target == MT_SELF ? m : pick_target(r, mv->target);
}

int monster_target_now(Run *r, int m)
{
    Unit *u = &B(r)->u[m];
    if (u->intent < 0) return -1;
    const Move *mv = &MONS[u->type].mv[u->intent];
    if (mv->target == MT_SELF) return m;
    if (mv->target == MT_ALL) return -1;
    int t = any_taunt(r);
    if (t >= 0) { u->itarget = t; return t; }
    if (u->itarget < 0 || u->itarget >= FIRST_MON || !B(r)->u[u->itarget].alive)
        u->itarget = pick_target(r, mv->target);
    else if (mv->target == MT_MELEE) {   /* melee needs its target in the front two */
        int L[3], n = side_list(r, 1, L), ok = 0;
        for (int i = 0; i < n && i < 2; i++) if (L[i] == u->itarget) ok = 1;
        if (!ok) u->itarget = pick_target(r, mv->target);
    }
    return u->itarget;
}

/* ---------- rounds and turns ---------- */
void battle_new_round(Run *r)
{
    Battle *b = B(r);
    b->round++; r->rounds++;
    int key[NU];
    b->norder = 0;
    for (int i = 0; i < NU; i++) {
        if (!b->u[i].alive) continue;
        key[i] = b->u[i].spd * 4 + rnd(0, 6);
        if (i >= FIRST_MON && b->round == 1 && r->relic[R_BELL]) key[i] -= 1000;
        if (i >= FIRST_MON) choose_intent(r, i);
        b->order[b->norder++] = i;
    }
    for (int i = 1; i < b->norder; i++)
        for (int j = i; j > 0 && key[b->order[j]] > key[b->order[j - 1]]; j--) {
            int t = b->order[j]; b->order[j] = b->order[j - 1]; b->order[j - 1] = t;
        }
    b->turn_i = 0;
}

static int hurt(Run *r, int src, int t, int amount, int crit)
{
    Battle *b = B(r);
    Unit *u = &b->u[t];
    if (!u->alive) return 0;
    if (u->cond[C_WARD]) { u->cond[C_WARD] = 0; ev(r, EV_BLOCK, t, 0, 0, src); return 0; }
    if (amount < 1) amount = 1;
    u->hp -= amount;
    ev(r, EV_DMG, t, amount, crit, src);
    if (u->hp <= 0) {
        u->hp = 0; u->alive = 0;
        ev(r, EV_DEATH, t, 0, 0, src);
        if (t >= FIRST_MON) {
            r->kills++;
            if (src >= 0 && src < FIRST_MON && r->relic[R_SAINT] && b->u[src].alive) {
                Unit *h = &b->u[src];
                int a = 4; if (h->hp + a > h->maxhp) a = h->maxhp - h->hp;
                if (a > 0) { h->hp += a; ev(r, EV_HEAL, src, a, 0, src); }
            }
        }
    }
    return amount;
}

static void heal(Run *r, int src, int t, int amount)
{
    Unit *u = &B(r)->u[t];
    if (!u->alive) return;
    if (u->cond[C_ROT]) amount /= 2;
    if (u->hp + amount > u->maxhp) amount = u->maxhp - u->hp;
    if (amount < 0) amount = 0;
    u->hp += amount;
    ev(r, EV_HEAL, t, amount, 0, src);
}

static void give(Run *r, int src, int t, int cond, int turns)
{
    Unit *u = &B(r)->u[t];
    if (!u->alive) return;
    if (cond == C_BLEED && src < FIRST_MON && r->relic[R_TOOTH]) turns *= 2;
    if (u->cond[cond] < turns) u->cond[cond] = turns;
    ev(r, EV_COND, t, cond, 0, src);
}

int battle_next_actor(Run *r)
{
    Battle *b = B(r);
    while (b->turn_i < b->norder) {
        int a = b->order[b->turn_i++];
        Unit *u = &b->u[a];
        if (!u->alive) continue;
        b->actor = a;
        if (u->cond[C_SCORCH]) {
            int d = r->relic[R_TINDER] && a >= FIRST_MON ? 3 : 2;
            u->cond[C_SCORCH]--;
            ev(r, EV_TICK, a, d, C_SCORCH, -1);
            /* a ward doesn't stop burning */
            u->hp -= d;
            if (u->hp <= 0) { u->hp = 0; u->alive = 0; ev(r, EV_DEATH, a, 0, 0, -1); if (a >= FIRST_MON) r->kills++; }
        }
        return a;
    }
    return -1;
}

int unit_skips_turn(Run *r, int a)
{
    Unit *u = &B(r)->u[a];
    if (!u->alive) return 1;
    if (u->cond[C_DAZE]) { u->cond[C_DAZE] = 0; return 1; }
    return 0;
}

static int bleed_check(Run *r, int a)
{
    Unit *u = &B(r)->u[a];
    if (u->cond[C_BLEED] && u->alive) {
        u->cond[C_BLEED]--;
        ev(r, EV_TICK, a, 2, C_BLEED, -1);
        u->hp -= 2;
        if (u->hp <= 0) { u->hp = 0; u->alive = 0; ev(r, EV_DEATH, a, 0, 0, -1); if (a >= FIRST_MON) r->kills++; return 0; }
    }
    return u->alive;
}

void end_turn(Run *r, int a)
{
    Unit *u = &B(r)->u[a];
    for (int k = 0; k < 4; k++) if (k != u->just_used && u->cd[k] > 0) u->cd[k]--;
    u->just_used = -1;
    if (!u->alive) return;
    if (u->cond[C_ROT]) u->cond[C_ROT]--;
    if (u->cond[C_CRACK]) u->cond[C_CRACK]--;
    if (u->cond[C_TAUNT]) u->cond[C_TAUNT]--;
}

void compact_monsters(Run *r)
{
    int L[4], n = side_list(r, 0, L);
    for (int i = 0; i < n; i++) B(r)->u[L[i]].slot = i;
    int H[3], m = side_list(r, 1, H);
    for (int i = 0; i < m; i++) B(r)->u[H[i]].slot = i;
}

int battle_result(Run *r)
{
    int L[4];
    if (!side_list(r, 0, L)) return 1;
    if (!side_list(r, 1, L)) return -1;
    return 0;
}

/* ---------- hero skills ---------- */
int skill_ready(const Unit *u, int k) { return u->cd[k] == 0; }

int skill_needs_target(int s)
{
    int t = SKILLS[s].target;
    return t == T_MELEE || t == T_ANY || t == T_ALLY || t == T_OTHER_ALLY;
}

int skill_targets(Run *r, int actor, int s, int *out)
{
    int L[4], n, k = 0;
    switch (SKILLS[s].target) {
    case T_MELEE: case T_FRONT2:
        n = side_list(r, 0, L); for (int i = 0; i < n && i < 2; i++) out[k++] = L[i]; break;
    case T_ANY: case T_ALL_EN:
        n = side_list(r, 0, L); for (int i = 0; i < n; i++) out[k++] = L[i]; break;
    case T_ALLY: case T_PARTY:
        n = side_list(r, 1, L); for (int i = 0; i < n; i++) out[k++] = L[i]; break;
    case T_OTHER_ALLY:
        n = side_list(r, 1, L); for (int i = 0; i < n; i++) if (L[i] != actor) out[k++] = L[i]; break;
    case T_SELF: out[k++] = actor; break;
    }
    return k;
}

static int crit_roll(Run *r) { return rnd(1, 100) <= (r->relic[R_LENS] ? 25 : 10); }

static int base_damage(Run *r, int actor, int s, int t, int roll, int *crit)
{
    const Skill *sk = &SKILLS[s];
    Battle *b = B(r);
    float d = (float)roll + (r->relic[R_WHET] ? 1 : 0) + r->dmg_bonus;
    for (int k = 0; k < 4; k++) if (b->u[actor].skill[k] == s) d += b->u[actor].up[k] * 2;
    if (sk->special == SP_VS_CRACKED && b->u[t].cond[C_CRACK]) d += sk->bonus;
    if (sk->special == SP_VS_UNDEAD && b->u[t].undead) d += sk->bonus;
    if (sk->special == SP_VS_SCORCHED && b->u[t].cond[C_SCORCH]) d += sk->bonus;
    if (b->u[actor].cond[C_KINDLE]) d *= 1.5f;
    if (b->u[t].cond[C_CRACK]) d *= 1.5f;
    if (crit) { *crit = crit_roll(r); if (*crit) d *= 1.5f; }
    return (int)(d + 0.5f);
}

void skill_preview(Run *r, int actor, int s, int t, int *lo, int *hi)
{
    const Skill *sk = &SKILLS[s];
    if (sk->dmax <= 0 || t < FIRST_MON) { *lo = *hi = 0; return; }
    *lo = base_damage(r, actor, s, t, sk->dmin, NULL) * sk->hits;
    *hi = base_damage(r, actor, s, t, sk->dmax, NULL) * sk->hits;
}

void hero_act(Run *r, int a, int s, int target)
{
    Battle *b = B(r);
    Unit *u = &b->u[a];
    const Skill *sk = &SKILLS[s];
    int slot = -1;
    for (int k = 0; k < 4; k++) if (u->skill[k] == s) slot = k;
    if (slot >= 0) {
        int cd = sk->cooldown - (r->relic[R_CROWN] && sk->cooldown > 0 ? 1 : 0);
        u->cd[slot] = cd; u->just_used = slot;
    }
    if (!bleed_check(r, a)) return;

    int T[4], n = 0;
    switch (sk->target) {
    case T_FRONT2: case T_ALL_EN: case T_PARTY: n = skill_targets(r, a, s, T); break;
    case T_SELF: T[n++] = a; break;
    default: if (target >= 0) T[n++] = target; break;
    }
    int dealt = 0;
    for (int i = 0; i < n; i++) {
        int t = T[i];
        if (sk->dmax > 0) {
            for (int h = 0; h < sk->hits && b->u[t].alive; h++) {
                int crit = 0;
                int d = base_damage(r, a, s, t, rnd(sk->dmin, sk->dmax), &crit);
                if (hurt(r, a, t, d, crit) > 0) {
                    dealt = 1;
                    if (r->relic[R_EMBERHEART] && !b->emberheart_used && b->u[t].alive) { b->emberheart_used = 1; give(r, a, t, C_SCORCH, 2); }
                }
            }
        }
        if (sk->heal) heal(r, a, t, sk->heal + (slot >= 0 ? u->up[slot] * 3 : 0));
        if (sk->special == SP_CLEANSE) {
            int had = 0;
            for (int c = C_SCORCH; c <= C_CRACK; c++) if (b->u[t].cond[c]) { had = 1; b->u[t].cond[c] = 0; }
            if (had) ev(r, EV_CLEANSE, t, 0, 0, a);
        }
        if (sk->special == SP_BLESS) { give(r, a, t, C_WARD, 1); give(r, a, t, C_KINDLE, 1); }
        if (sk->special == SP_SWAP && b->u[t].alive) {
            int tmp = u->slot; u->slot = b->u[t].slot; b->u[t].slot = tmp;
            ev(r, EV_SWAP, a, t, 0, a);
            give(r, a, a, C_WARD, 1);
        }
        if (sk->cond >= 0 && b->u[t].alive && rnd(1, 100) <= sk->cchance) give(r, a, t, sk->cond, sk->cturns);
    }
    /* kindle is spent by the hit it powered (not by giving kindle to someone else) */
    if (dealt && u->cond[C_KINDLE] && sk->cond != C_KINDLE) u->cond[C_KINDLE] = 0;
}

/* ---------- monsters ---------- */
static void summon_bones(Run *r)
{
    Battle *b = B(r);
    for (int i = FIRST_MON; i < NU; i++) if (b->u[i].alive) b->u[i].slot += 2;
    int made = 0;
    for (int i = FIRST_MON; i < NU && made < 2; i++)
        if (!b->u[i].alive) {
            init_mon(&b->u[i], M_RATTLEBONES, made);
            b->u[i].intent = -2;   /* just arrived: does nothing this round */
            ev(r, EV_SUMMON, i, 0, 0, -1);
            made++;
        }
    b->summoned = 1;
}

void monster_act(Run *r, int a)
{
    Battle *b = B(r);
    Unit *u = &b->u[a];
    if (u->intent < 0) return;
    if (!bleed_check(r, a)) return;
    const Move *mv = &MONS[u->type].mv[u->intent];
    if (u->type == M_WYRM) { if (u->intent == 4) { summon_bones(r); return; } b->boss_step++; }

    int T[3], n = 0;
    if (mv->target == MT_ALL) n = side_list(r, 1, T);
    else if (u->type == M_KILN && u->intent == 0) {   /* the Kiln Knight's cleave hits the front two */
        int L[3], m = side_list(r, 1, L);
        int t = monster_target_now(r, a);
        T[n++] = t;
        for (int i = 0; i < m && i < 2 && n < 2; i++) if (L[i] != t) T[n++] = L[i];
    } else if (mv->target != MT_SELF) { int t = monster_target_now(r, a); if (t >= 0) T[n++] = t; }

    int dealt = 0;
    for (int i = 0; i < n; i++) {
        int t = T[i];
        if (mv->dmax > 0) {
            float d = (float)rnd(mv->dmin, mv->dmax) + r->dmg_taken;
            if (u->cond[C_KINDLE]) d *= 1.5f;
            if (b->u[t].cond[C_CRACK]) d *= 1.5f;
            if (hurt(r, a, t, (int)(d + .5f), 0) > 0) dealt = 1;
        }
        if (mv->cond >= 0 && b->u[t].alive && rnd(1, 100) <= mv->cchance) give(r, a, t, mv->cond, mv->cturns);
    }
    if (dealt && u->cond[C_KINDLE]) u->cond[C_KINDLE] = 0;
    if (mv->self_cond >= 0) {
        give(r, a, a, mv->self_cond, 1);
        if (mv->self_cond == C_KINDLE) give(r, a, a, C_WARD, 1);   /* stoking and coiling also guard */
    }
}

/* ---------- rewards ---------- */
static int has_skill(const Unit *u, int s) { for (int k = 0; k < 4; k++) if (u->skill[k] == s) return 1; return 0; }

int random_new_skill(Run *r, int h)
{
    const ClassDef *c = &CLASSES[r->cls[h]];
    int opts[3], n = 0;
    for (int i = 0; i < 3; i++) if (!has_skill(&r->hero[h], c->extra[i])) opts[n++] = c->extra[i];
    return n ? opts[rnd(0, n - 1)] : -1;
}

int random_free_relic(Run *r)
{
    int f[NRELIC], n = 0;
    for (int i = 0; i < NRELIC; i++) if (!r->relic[i]) f[n++] = i;
    return n ? f[rnd(0, n - 1)] : -1;
}

void rewards_roll(Run *r, Reward out[3], int kind)
{
    memset(out, 0, sizeof(Reward) * 3);
    /* a new skill for one hero */
    int found = 0;
    for (int tries = 0; tries < 12 && !found; tries++) {
        int h = rnd(0, 2), s = random_new_skill(r, h);
        if (s >= 0) { out[0].type = RW_SKILL; out[0].hero = h; out[0].skill = s; found = 1; }
    }
    if (!found) { out[0].type = RW_GOLD; out[0].amount = 25; }
    /* a relic (always from elites and chests, sometimes after a fight) */
    int rel = random_free_relic(r);
    if (rel >= 0 && (kind != RWK_FIGHT || rnd(1, 100) <= 30)) { out[1].type = RW_RELIC; out[1].relic = rel; }
    else { out[1].type = RW_GOLD; out[1].amount = kind == RWK_FIGHT ? 20 : 35; }
    if (kind == RWK_CHEST) { out[2].type = RW_GOLD; out[2].amount = 30; }
    else out[2].type = RW_REST;
}

void reward_take(Run *r, const Reward *w, int replace_slot)
{
    switch (w->type) {
    case RW_SKILL:
        if (replace_slot >= 0 && replace_slot < 4) { r->hero[w->hero].skill[replace_slot] = w->skill; r->hero[w->hero].up[replace_slot] = 0; }
        break;
    case RW_RELIC: gain_relic(r, w->relic); break;
    case RW_REST: heal_party(r, 40); break;
    case RW_GOLD: r->gold += w->amount; break;
    }
}

void gain_relic(Run *r, int relic)
{
    if (relic < 0 || r->relic[relic]) return;
    r->relic[relic] = 1;
    for (int i = 0; i < 3; i++) {
        Unit *h = &r->hero[i];
        if (relic == R_RING) { h->maxhp += 4; h->hp += 4; }
        if (relic == R_CROWN) { h->maxhp = h->maxhp * 85 / 100; if (h->hp > h->maxhp) h->hp = h->maxhp; }
    }
}

void heal_party(Run *r, int pct)
{
    for (int i = 0; i < 3; i++) {
        Unit *h = &r->hero[i];
        h->hp += (h->maxhp * pct + 99) / 100;
        if (h->hp > h->maxhp) h->hp = h->maxhp;
    }
}

void hurt_hero(Run *r, int h, int amount)
{
    Unit *u = &r->hero[h];
    u->hp -= amount;
    if (u->hp < 1) u->hp = 1;
}

void upgrade_skill(Run *r, int h, int slot) { if (r->hero[h].up[slot] < 1) r->hero[h].up[slot]++; }

/* ---------- the floor ---------- */
static const int DX[4] = { 0, 0, -1, 1 }, DY[4] = { -1, 1, 0, 0 };

int room_at(Run *r, int x, int y)
{
    if (x < 0 || y < 0 || x >= MAPW || y >= MAPH) return -1;
    return r->grid[y][x];
}

int room_neighbour(Run *r, int room, int dir)
{
    Room *m = &r->rooms[room];
    int n = room_at(r, m->x + DX[dir], m->y + DY[dir]);
    if (n < 0) return -1;
    /* the secret room only connects once it has been found */
    if ((r->rooms[n].type == RT_SECRET || m->type == RT_SECRET) && !r->secret_found) return -1;
    return n;
}

int room_is_fight(int t) { return t == RT_FIGHT || t == RT_ELITE || t == RT_BOSS; }

static int occupied_neighbours(Run *r, int x, int y)
{
    int n = 0;
    for (int d = 0; d < 4; d++) if (room_at(r, x + DX[d], y + DY[d]) >= 0) n++;
    return n;
}

static const int TIER1[][4] = { { M_RATTLEBONES, M_RATTLEBONES, -1, -1 }, { M_RAT, M_RAT, M_RAT, -1 }, { M_RATTLEBONES, M_RAT, -1, -1 }, { M_RAT, M_RATTLEBONES, M_RAT, -1 } };
static const int TIER2[][4] = { { M_RATTLEBONES, M_WRAITH, -1, -1 }, { M_GHOUL, M_RAT, -1, -1 }, { M_RAT, M_RAT, M_WRAITH, -1 }, { M_RATTLEBONES, M_RATTLEBONES, M_WRAITH, -1 } };
static const int TIER3[][4] = { { M_GHOUL, M_WRAITH, M_RAT, -1 }, { M_RATTLEBONES, M_RATTLEBONES, M_WRAITH, M_WRAITH }, { M_RAT, M_GHOUL, M_RAT, M_RAT }, { M_GHOUL, M_RATTLEBONES, M_WRAITH, -1 } };

void floor_generate(Run *r)
{
    const int WANT = 14;
    for (;;) {
        for (int y = 0; y < MAPH; y++) for (int x = 0; x < MAPW; x++) r->grid[y][x] = -1;
        memset(r->rooms, 0, sizeof(r->rooms));
        int sx = MAPW / 2, sy = MAPH / 2;
        r->grid[sy][sx] = 0; r->rooms[0].x = sx; r->rooms[0].y = sy; r->nrooms = 1;
        /* grow: a new room may only touch one existing room, so the floor branches */
        for (int guard = 0; guard < 4000 && r->nrooms < WANT; guard++) {
            int from = rnd(0, r->nrooms - 1), d = rnd(0, 3);
            int x = r->rooms[from].x + DX[d], y = r->rooms[from].y + DY[d];
            if (x < 0 || y < 0 || x >= MAPW || y >= MAPH || r->grid[y][x] >= 0) continue;
            if (occupied_neighbours(r, x, y) > 1) continue;
            int i = r->nrooms++;
            r->rooms[i].x = x; r->rooms[i].y = y; r->grid[y][x] = i;
        }
        if (r->nrooms < WANT) continue;
        /* distances from the start */
        int q[MAXROOMS], qh = 0, qt = 0;
        for (int i = 0; i < r->nrooms; i++) r->rooms[i].dist = -1;
        r->rooms[0].dist = 0; q[qt++] = 0;
        while (qh < qt) {
            int c = q[qh++];
            for (int d = 0; d < 4; d++) {
                int n = room_at(r, r->rooms[c].x + DX[d], r->rooms[c].y + DY[d]);
                if (n >= 0 && r->rooms[n].dist < 0) { r->rooms[n].dist = r->rooms[c].dist + 1; q[qt++] = n; }
            }
        }
        /* dead ends, furthest first */
        int dead[MAXROOMS], nd = 0;
        for (int i = 1; i < r->nrooms; i++) if (occupied_neighbours(r, r->rooms[i].x, r->rooms[i].y) == 1) dead[nd++] = i;
        if (nd < 4) continue;
        for (int i = 1; i < nd; i++)
            for (int j = i; j > 0 && r->rooms[dead[j]].dist > r->rooms[dead[j - 1]].dist; j--) { int t = dead[j]; dead[j] = dead[j - 1]; dead[j - 1] = t; }
        if (r->rooms[dead[0]].dist < 4) continue;
        for (int i = 0; i < r->nrooms; i++) r->rooms[i].type = -1;
        r->rooms[0].type = RT_START;
        r->rooms[dead[0]].type = RT_BOSS;
        /* special rooms like dead ends */
        static const int specials[] = { RT_TREASURE, RT_MERCHANT, RT_SHRINE, RT_TREASURE };
        int k = 1;
        for (int s = 0; s < 4; s++) {
            if (k < nd) { r->rooms[dead[k++]].type = specials[s]; continue; }
            for (int c = 0; c < 200; c++) { int i = rnd(1, r->nrooms - 1); if (r->rooms[i].type < 0) { r->rooms[i].type = specials[s]; break; } }
        }
        /* the elite: far from the start, but not the boss */
        int elite = -1;
        for (int i = 1; i < r->nrooms; i++) if (r->rooms[i].type < 0 && r->rooms[i].dist >= 3 && (elite < 0 || rnd(0, 1))) elite = i;
        if (elite < 0) continue;
        r->rooms[elite].type = RT_ELITE;
        static const int rest[] = { RT_CAMPFIRE, RT_EVENT };
        for (int s = 0; s < 2; s++)
            for (int c = 0; c < 200; c++) { int i = rnd(1, r->nrooms - 1); if (r->rooms[i].type < 0) { r->rooms[i].type = rest[s]; break; } }
        for (int i = 1; i < r->nrooms; i++) if (r->rooms[i].type < 0) r->rooms[i].type = RT_FIGHT;
        /* the secret room: an empty spot touching two or more rooms, away from the boss */
        int sxs[MAPW * MAPH], sys[MAPW * MAPH], ns = 0;
        for (int y = 0; y < MAPH; y++) for (int x = 0; x < MAPW; x++) {
            if (r->grid[y][x] >= 0 || occupied_neighbours(r, x, y) < 2) continue;
            int near_boss = 0;
            for (int d = 0; d < 4; d++) { int n = room_at(r, x + DX[d], y + DY[d]); if (n >= 0 && r->rooms[n].type == RT_BOSS) near_boss = 1; }
            if (!near_boss) { sxs[ns] = x; sys[ns] = y; ns++; }
        }
        if (ns == 0) continue;
        int pick = rnd(0, ns - 1), si = r->nrooms++;
        r->rooms[si].x = sxs[pick]; r->rooms[si].y = sys[pick]; r->rooms[si].type = RT_SECRET; r->rooms[si].dist = 9;
        r->grid[sys[pick]][sxs[pick]] = si;
        break;
    }
    /* what lives in each room */
    for (int i = 0; i < r->nrooms; i++) {
        Room *m = &r->rooms[i];
        for (int k = 0; k < 4; k++) m->comp[k] = -1;
        if (m->type == RT_FIGHT) {
            const int (*src)[4] = m->dist <= 2 ? TIER1 : m->dist <= 4 ? TIER2 : TIER3;
            memcpy(m->comp, src[rnd(0, 3)], sizeof(m->comp));
        } else if (m->type == RT_ELITE) { m->comp[0] = M_KILN; m->comp[1] = M_RATTLEBONES; }
        else if (m->type == RT_BOSS) m->comp[0] = M_WYRM;
        else if (m->type == RT_EVENT) m->variant = rnd(0, NEVT - 1);
        else if (m->type == RT_SHRINE) m->variant = rnd(0, NSHR - 1);
        else if (m->type == RT_TREASURE) m->variant = rnd(1, 100) <= 18;   /* 1 = a mimic */
    }
    /* the merchant's stock */
    r->shop_hero = rnd(0, 2);
    r->shop_skill = random_new_skill(r, r->shop_hero);
    r->shop_relic = random_free_relic(r);
    memset(r->shop_sold, 0, sizeof(r->shop_sold));
    room_enter(r, 0);
    r->rooms[0].cleared = 1;
}

void room_enter(Run *r, int i)
{
    Room *m = &r->rooms[i];
    if (!m->visited) r->explored++;
    m->visited = m->seen = 1;
    r->cur = i;
    for (int d = 0; d < 4; d++) { int n = room_neighbour(r, i, d); if (n >= 0) r->rooms[n].seen = 1; }
}

int room_search(Run *r)
{
    Room *m = &r->rooms[r->cur];
    if (m->searched) return -1;
    m->searched = 1;
    if (r->secret_found) return 0;
    for (int d = 0; d < 4; d++) {
        int n = room_at(r, m->x + DX[d], m->y + DY[d]);
        if (n >= 0 && r->rooms[n].type == RT_SECRET) { r->secret_found = 1; r->rooms[n].seen = 1; return 1; }
    }
    return 0;
}

int fight_gold(Run *r)
{
    Room *m = &r->rooms[r->cur];
    if (r->override_on) return rnd(8, 14);
    if (m->type == RT_ELITE) return rnd(28, 36);
    return rnd(8, 12) + m->dist * 2;
}

const char *SHRINE_NAMES[NSHR] = { "THE BLOOD ALTAR", "THE EMBER IDOL", "THE SILENT SAINT", "THE HUNGRY SKULL" };
const char *SHRINE_TEXT[NSHR] = {
    "OFFER BLOOD: EVERY HERO GAINS 5 MAX HEALTH, BUT LOSES 8 HEALTH NOW.",
    "TOUCH THE IDOL: YOUR HEROES DEAL 1 MORE DAMAGE, BUT TAKE 1 MORE TOO.",
    "KNEEL: THE PARTY IS FULLY HEALED, BUT THE SAINT TAKES ALL YOUR GOLD.",
    "FEED IT: GAIN A RELIC, BUT ONE HERO LOSES A QUARTER OF THEIR MAX HEALTH.",
};

/* ---------- saving ---------- */
typedef struct { char magic[4]; int version, size; } SaveHead;

int run_save(const Run *r, const char *path)
{
    char tmp[256]; snprintf(tmp, sizeof(tmp), "%s.tmp", path);
    FILE *f = fopen(tmp, "wb");
    if (!f) return 0;
    SaveHead h = { { 'B', 'A', 'E', '1' }, 2, (int)sizeof(Run) };
    int ok = fwrite(&h, sizeof(h), 1, f) == 1 && fwrite(r, sizeof(Run), 1, f) == 1;
    ok = (fclose(f) == 0) && ok;
    if (!ok) { remove(tmp); return 0; }
    return rename(tmp, path) == 0;
}

int run_load(Run *r, const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    SaveHead h;
    int ok = fread(&h, sizeof(h), 1, f) == 1 && !memcmp(h.magic, "BAE1", 4) && h.version == 2 && h.size == (int)sizeof(Run);
    if (ok) ok = fread(r, sizeof(Run), 1, f) == 1;
    fclose(f);
    return ok;
}
