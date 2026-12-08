/* Bone and Ember - the screens: title, party, battle, rewards, the end.
 * Rules live in game.c; this file turns them into motion, numbers and sound. */
#include "ui.h"
#include "gfx.h"
#include "art.h"
#include "game.h"
#include "audio.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

enum { S_TITLE, S_PARTY, S_MAP, S_BATTLE, S_REWARD, S_PICK, S_SCENE, S_END, S_TOWN };
#define SAVE_FILE "save.dat"
#define PROFILE_FILE "profile.dat"
static Profile prof;
static const Col GOLDC = { 255, 196, 96 };
enum { BS_INTRO, BS_NEXT, BS_TICK, BS_WAIT, BS_CHOOSE, BS_TARGET, BS_MONPRE, BS_ACT, BS_WON, BS_LOST };

#define BY 290.f
#define PANEL_Y 322

static Run run;
static int state = S_TITLE, bst;
static float st_t, T, fade = 1, fade_to = 0;
static int pending_state = -1;
static int held[B_COUNT];
static int quit_req;
static uint32_t bgbuf[SW * SH];
static int bg_kind = -1;
static Col acc = { 255, 118, 36 };
static const Col WARM = { 255, 226, 160 }, MID = { 150, 144, 128 }, DARKACC = { 70, 36, 20 };

/* battle */
static int cur_k = -1, tgt[8], ntgt, tgt_i;
static int inspect_on, inspect_i;
static int act_actor, act_skill, act_target, act_done, act_fx, ev_seen, wait_actor;
static float impact_t, act_end;
static char msg[48]; static float msg_t;
static float shake;
static float hero_lunge_dir;

/* party select */
static int ps_cursor, picked[3], npicked;
/* rewards */
static Reward rw[3]; static int rw_sel, rep_sel;
/* overlays */
static int paused, pause_sel, help_on;
static float sel_hold = -1;
static int sel_combo;

/* ---------- particles and floating numbers ---------- */
enum { P_EMBER, P_DUST, P_SPARK, P_MOTE, P_FIRE, P_CHEVRON, P_NOTE };
typedef struct { float x, y, vx, vy, life, max, size; int kind; Col c; } Part;
#define NPART 600
static Part parts[NPART]; static int npart;

typedef struct { float x, y, t, delay; char s[16]; Col c; int sc; } Floater;
#define NFLOAT 32
static Floater fl[NFLOAT]; static int nfl;

static float frand(void) { return (float)rand() / (float)RAND_MAX; }

static void spawn(int kind, float x, float y, float vx, float vy, float life, float size, Col c)
{
    if (npart >= NPART) return;
    Part *p = &parts[npart++];
    p->x = x; p->y = y; p->vx = vx; p->vy = vy; p->life = p->max = life; p->size = size; p->kind = kind; p->c = c;
}

static void floater(float x, float y, const char *s, Col c, int sc, float delay)
{
    if (nfl >= NFLOAT) { memmove(fl, fl + 1, sizeof(Floater) * (NFLOAT - 1)); nfl--; }
    Floater *f = &fl[nfl++];
    f->x = x; f->y = y; f->t = 0; f->delay = delay; f->c = c; f->sc = sc;
    snprintf(f->s, sizeof(f->s), "%s", s);
}

static void say(const char *s) { snprintf(msg, sizeof(msg), "%s", s); msg_t = 1.6f; }

/* ---------- positions ---------- */
static float slot_x(const Unit *u)
{
    if (u->hero) return 190.f - u->slot * 70.f;
    if (u->big == 2) return 430.f;
    return 328.f + u->slot * 58.f;
}
static float uscale(const Unit *u) { return u->big == 1 ? 1.15f : 1.f; }
static float utop(const Unit *u) { return art_top(u->hero, u->type) * uscale(u); }
static const char *uname(const Unit *u) { return u->hero ? CLASSES[u->type].name : MONS[u->type].name; }
static const char *short_name(int cls) { static const char *S[NCLASS] = { "KNIGHT", "ROGUE", "PRIEST", "MAGE", "RANGER", "ALCHEMIST", "BARD", "BONEWRIGHT" }; return S[cls]; }
/* "KNIGHT 20/32", or "BONEWRIGHT 20" when the long form won't fit */
static void hp_label(char *s, int n, const Unit *h)
{
    snprintf(s, n, "%s %d/%d", short_name(h->type), h->hp, h->maxhp);
    if (strlen(s) > 13) snprintf(s, n, "%s %d", short_name(h->type), h->hp);
}

static void go(int s)
{
    pending_state = s;
    fade_to = 1;
}

/* ---------- starting things ---------- */
static void start_room(void)
{
    battle_start(&run);
    Battle *b = &run.b;
    for (int i = 0; i < NU; i++) {
        Unit *u = &b->u[i];
        u->x = slot_x(u) + (u->hero ? 0 : 40);
        u->appear = u->hero ? 1 : 0;
        u->dead_t = 0; u->flash = 0; u->lunge = 0; u->shake = 0;
    }
    int kind = run.rooms[run.cur].type == RT_BOSS && !run.override_on;
    if (bg_kind != kind) { art_background(bgbuf, acc, kind); bg_kind = kind; }
    bst = BS_INTRO; st_t = 0;
    cur_k = -1; inspect_on = 0; npart = 0; nfl = 0;
    if (kind) sfx(SFX_BOSS); else sfx(SFX_STEP);
}

static int in_boss_fight(void) { return run.rooms[run.cur].type == RT_BOSS && !run.override_on; }
static void on_battle_won(void);
static void on_battle_lost(void);
static char intro_title[32] = "", intro_sub[40] = "";

/* ---------- events -> motion and sound ---------- */
static void process_events(void)
{
    Battle *b = &run.b;
    int k = 0;
    for (; ev_seen < b->nev; ev_seen++, k++) {
        Event *e = &b->ev[ev_seen];
        Unit *u = &b->u[e->unit];
        float x = u->x, y = BY - utop(u) - 4;
        float d = k * 0.07f;
        char s[16];
        switch (e->type) {
        case EV_DMG:
            snprintf(s, sizeof(s), e->flag ? "%d!" : "%d", e->value);
            floater(x, y, s, e->flag ? WARM : acc, e->flag ? 3 : 2, d);
            u->flash = 1; u->shake = 1;
            for (int i = 0; i < (e->flag ? 18 : 9); i++) spawn(P_SPARK, x + (frand() - .5f) * 16, BY - utop(u) * 0.5f, (frand() - .5f) * 140, -frand() * 120, 0.35f + frand() * 0.3f, 1.4f, acc);
            if (e->flag) { shake = 0.35f; sfx(SFX_CRIT); } else sfx(SFX_HIT);
            if (e->unit < FIRST_MON && e->value >= 6) shake = fmaxf(shake, 0.2f);
            break;
        case EV_BLOCK:
            floater(x, y, "BLOCK", BONE, 2, d);
            for (int i = 0; i < 14; i++) { float an = frand() * 6.28f; spawn(P_SPARK, x + cosf(an) * 18, BY - utop(u) * 0.5f + sinf(an) * 24, cosf(an) * 60, sinf(an) * 60, 0.3f, 1.2f, BONE); }
            sfx(SFX_BLOCK);
            break;
        case EV_HEAL:
            if (e->value <= 0) break;
            snprintf(s, sizeof(s), "+%d", e->value);
            floater(x, y, s, WARM, 2, d);
            for (int i = 0; i < 12; i++) spawn(P_MOTE, x + (frand() - .5f) * 30, BY - frand() * 50, 0, -30 - frand() * 30, 0.9f, 1.6f, WARM);
            sfx(SFX_HEAL);
            break;
        case EV_COND:
            if (e->value == C_WARD) { floater(x, y, "WARD", BONE, 2, d); sfx(SFX_WARD); }
            else if (e->value == C_KINDLE && e->flag == 2) { floater(x, y, "AGAIN!", WARM, 2, d); sfx(SFX_SONG); }
            else if (e->value == C_KINDLE) { floater(x, y, "+50%", acc, 2, d); sfx(SFX_BUFF); }
            else if (e->value == C_TAUNT && e->flag == 1) { floater(x, y, "SNARE SET", acc, 2, d); sfx(SFX_KNIFE); }
            else if (e->value == C_TAUNT) { floater(x, y, "TAUNT", BONE, 2, d); sfx(SFX_BUFF); }
            else floater(x, y - 14, COND_NAMES[e->value], acc, 2, d + 0.12f);
            break;
        case EV_TICK:
            snprintf(s, sizeof(s), "%d", e->value);
            floater(x, y, s, acc, 2, d);
            u->flash = 0.7f;
            for (int i = 0; i < 10; i++) spawn(e->flag == C_SCORCH ? P_FIRE : P_SPARK, x + (frand() - .5f) * 20, BY - frand() * utop(u), (frand() - .5f) * 20, -40 - frand() * 40, 0.5f, 1.8f, acc);
            sfx(e->flag == C_SCORCH ? SFX_FIRE : SFX_BITE);
            break;
        case EV_DEATH:
            u->dead_t = 0.001f;
            for (int i = 0; i < 46; i++) spawn(P_DUST, x + (frand() - .5f) * art_halfwidth(u->hero, u->type) * 1.6f, BY - frand() * utop(u), (frand() - .5f) * 40, -frand() * 20, 0.8f + frand() * 0.8f, 1.6f, BONE);
            sfx(SFX_DEATH);
            if (u->hero) shake = fmaxf(shake, 0.25f);
            break;
        case EV_CLEANSE:
            floater(x, y - 14, "CLEANSED", WARM, 2, d + 0.1f);
            break;
        case EV_SUMMON:
            u->x = slot_x(u); u->appear = 0.01f;
            for (int i = 0; i < 30; i++) spawn(P_DUST, u->x + (frand() - .5f) * 40, BY, (frand() - .5f) * 30, -frand() * 60, 0.8f, 1.6f, BONE);
            sfx(SFX_BOSS);
            break;
        case EV_SWAP: sfx(SFX_STEP); break;
        }
    }
}

/* ---------- the battle flow ---------- */
static int sort_by_x(const void *a, const void *b)
{
    float xa = run.b.u[*(const int *)a].x, xb = run.b.u[*(const int *)b].x;
    return xa < xb ? -1 : xa > xb;
}

static void after_action(void)
{
    compact_monsters(&run);
    for (int m = FIRST_MON; m < NU; m++) if (run.b.u[m].alive) monster_target_now(&run, m);   /* re-aim at taunts and the fallen */
    int res = battle_result(&run);
    if (res > 0) { bst = BS_WON; st_t = 0; sfx(in_boss_fight() ? SFX_WIN : SFX_REWARD); return; }
    if (res < 0) { bst = BS_LOST; st_t = 0; sfx(SFX_LOSE); return; }
    bst = BS_NEXT; st_t = 0;
}

static void start_action(int actor, int skill, int target)
{
    Battle *b = &run.b;
    act_actor = actor; act_skill = skill; act_target = target; act_done = 0;
    b->nev = 0; ev_seen = 0;
    if (actor < FIRST_MON) act_fx = SKILLS[skill].fx;
    else { Unit *u = &b->u[actor]; act_fx = u->intent >= 0 ? MONS[u->type].mv[u->intent].fx : FX_BUFF; act_target = monster_target_now(&run, actor); }
    switch (act_fx) {
    case FX_SLASH: case FX_STAB: case FX_BITE: impact_t = 0.2f; sfx(SFX_SLASH); break;
    case FX_BOLT: impact_t = 0.34f; sfx(SFX_FIRE); break;
    case FX_KNIVES: impact_t = 0.3f; sfx(SFX_KNIFE); break;
    case FX_ARROW: impact_t = 0.26f; sfx(SFX_KNIFE); break;
    case FX_SONG: impact_t = 0.3f; sfx(SFX_SONG); break;
    case FX_HOLY: impact_t = 0.3f; sfx(SFX_HOLY); break;
    case FX_BLAST: case FX_BREATH: impact_t = 0.32f; sfx(SFX_FIRE); break;
    case FX_SWEEP: impact_t = 0.26f; sfx(SFX_SLASH); break;
    default: impact_t = 0.2f; break;
    }
    bst = BS_ACT; st_t = 0;
    hero_lunge_dir = actor < FIRST_MON ? 1.f : -1.f;
}

static void proceed_actor(int a)
{
    Battle *b = &run.b;
    Unit *u = &b->u[a];
    if (!u->alive) { after_action(); return; }
    if (unit_skips_turn(&run, a)) {
        floater(u->x, BY - utop(u) - 4, "DAZED", acc, 2, 0);
        end_turn(&run, a);
        wait_actor = a; bst = BS_WAIT; st_t = 0;
        return;
    }
    if (a < FIRST_MON) { cur_k = -1; inspect_on = 0; bst = BS_CHOOSE; st_t = 0; return; }
    if (u->intent < 0) { end_turn(&run, a); bst = BS_NEXT; st_t = 0; return; }
    bst = BS_MONPRE; st_t = 0;
    monster_target_now(&run, a);
}

static void begin_next(void)
{
    Battle *b = &run.b;
    b->nev = 0; ev_seen = 0;
    int a = battle_next_actor(&run);
    if (a < 0) { battle_new_round(&run); a = battle_next_actor(&run); }
    if (a < 0) { after_action(); return; }
    if (b->nev) { process_events(); wait_actor = a; bst = BS_TICK; st_t = 0; return; }
    proceed_actor(a);
}

static void choose_skill(int k)
{
    Battle *b = &run.b;
    int a = b->actor;
    Unit *u = &b->u[a];
    int s = u->skill[k];
    if (!skill_ready(u, k)) {
        char t[48]; snprintf(t, sizeof(t), "%s IS READY IN %d TURN%s", SKILLS[s].name, u->cd[k], u->cd[k] > 1 ? "S" : "");
        say(t); sfx(SFX_BACK); return;
    }
    if (!skill_needs_target(s)) { cur_k = k; sfx(SFX_CONFIRM); start_action(a, s, -1); return; }
    int T2[8], n2 = skill_targets(&run, a, s, T2);
    if (!n2) { say("NO ONE TO TARGET"); sfx(SFX_BACK); return; }
    ntgt = n2; memcpy(tgt, T2, sizeof(int) * n2);
    qsort(tgt, ntgt, sizeof(int), sort_by_x);
    tgt_i = 0;
    const Skill *sk = &SKILLS[s];
    if (sk->heal) {   /* heals start on whoever needs it most */
        float worst = 2;
        for (int i = 0; i < ntgt; i++) { float f = (float)b->u[tgt[i]].hp / b->u[tgt[i]].maxhp; if (f < worst) { worst = f; tgt_i = i; } }
    } else if (sk->target == T_MELEE || sk->target == T_ANY) {
        /* enemies: start on the front one (closest to the party) */
        tgt_i = 0;
        if (cur_k == k && act_target >= 0) for (int i = 0; i < ntgt; i++) if (tgt[i] == act_target) tgt_i = i;
    } else if (sk->target == T_ALLY || sk->target == T_OTHER_ALLY) {
        tgt_i = ntgt - 1;   /* the front-most ally */
    }
    cur_k = k; bst = BS_TARGET; sfx(SFX_TICK);
}

static void battle_press(int bt)
{
    Battle *b = &run.b;
    if (bst == BS_INTRO) { if (bt == B_A && st_t > 0.3f) st_t = 10; return; }
    if (bst == BS_WON || bst == BS_LOST) { if (bt == B_A && st_t > 0.6f) st_t = 10; return; }
    int k = bt == B_A ? 0 : bt == B_B ? 1 : bt == B_X ? 2 : bt == B_Y ? 3 : -1;
    if (bst == BS_CHOOSE) {
        if (inspect_on) {
            int L[NU], n = 0;
            for (int i = 0; i < NU; i++) if (b->u[i].alive) L[n++] = i;
            qsort(L, n, sizeof(int), sort_by_x);
            int pos = 0; for (int i = 0; i < n; i++) if (L[i] == inspect_i) pos = i;
            if (bt == B_LEFT || bt == B_L1) { inspect_i = L[(pos + n - 1) % n]; sfx(SFX_TICK); return; }
            if (bt == B_RIGHT || bt == B_R1) { inspect_i = L[(pos + 1) % n]; sfx(SFX_TICK); return; }
            if (bt == B_B) { inspect_on = 0; sfx(SFX_BACK); return; }
            if (k >= 0) { inspect_on = 0; choose_skill(k); }
            return;
        }
        if (k >= 0) choose_skill(k);
        else if (bt == B_L1 || bt == B_R1) {
            inspect_on = 1; sfx(SFX_TICK);
            int best = -1; for (int i = FIRST_MON; i < NU; i++) if (b->u[i].alive) { if (best < 0 || b->u[i].slot < b->u[best].slot) best = i; }
            inspect_i = best >= 0 ? best : b->actor;
        }
        return;
    }
    if (bst == BS_TARGET) {
        if (bt == B_LEFT || bt == B_UP) { tgt_i = (tgt_i + ntgt - 1) % ntgt; sfx(SFX_TICK); return; }
        if (bt == B_RIGHT || bt == B_DOWN) { tgt_i = (tgt_i + 1) % ntgt; sfx(SFX_TICK); return; }
        if (bt == B_B) { bst = BS_CHOOSE; cur_k = -1; sfx(SFX_BACK); return; }
        if (bt == B_A || (k >= 0 && k == cur_k)) {
            sfx(SFX_CONFIRM);
            start_action(b->actor, b->u[b->actor].skill[cur_k], tgt[tgt_i]);
            return;
        }
        if (k >= 0) { choose_skill(k); return; }
    }
}

static void battle_update(float dt)
{
    Battle *b = &run.b;
    st_t += dt;
    switch (bst) {
    case BS_INTRO: if (st_t > 1.6f) { bst = BS_NEXT; st_t = 0; } break;
    case BS_NEXT: if (st_t > 0.12f) begin_next(); break;
    case BS_TICK: if (st_t > 0.55f) proceed_actor(wait_actor); break;
    case BS_WAIT: if (st_t > 0.6f) { bst = BS_NEXT; st_t = 0; } break;
    case BS_MONPRE: if (st_t > 0.42f) start_action(b->actor, -1, -1); break;
    case BS_ACT:
        if (!act_done && st_t >= impact_t) {
            act_done = 1;
            if (act_actor < FIRST_MON) hero_act(&run, act_actor, act_skill, act_target);
            else monster_act(&run, act_actor);
            int hits = act_actor < FIRST_MON ? SKILLS[act_skill].hits : 1;
            act_end = st_t + 0.48f + (hits > 1 ? 0.12f * hits : 0);
            /* the look of the impact */
            if (act_fx == FX_BLAST || act_fx == FX_BREATH) {
                for (int i = FIRST_MON * (act_actor < FIRST_MON); i < (act_actor < FIRST_MON ? NU : FIRST_MON); i++)
                    if (b->u[i].alive || b->u[i].dead_t > 0)
                        for (int q = 0; q < 16; q++) spawn(P_FIRE, b->u[i].x + (frand() - .5f) * 30, BY - frand() * 70, (frand() - .5f) * 30, -50 - frand() * 50, 0.5f + frand() * 0.3f, 2.2f, acc);
            }
            if (act_fx == FX_HEAL || act_fx == FX_BUFF) {
                for (int i = 0; i < 10; i++) spawn(P_CHEVRON, b->u[act_actor].x + (frand() - .5f) * 24, BY - frand() * 40, 0, -40, 0.7f, 1, act_fx == FX_HEAL ? WARM : acc);
            }
            process_events();
        }
        if (act_done && st_t >= act_end) {
            end_turn(&run, act_actor);
            after_action();
        }
        break;
    case BS_WON:
        if (st_t > 1.4f && pending_state < 0) {
            on_battle_won();
        }
        break;
    case BS_LOST:
        if (st_t > 2.0f && pending_state < 0) on_battle_lost();
        break;
    }

    /* unit motion */
    for (int i = 0; i < NU; i++) {
        Unit *u = &b->u[i];
        if (u->type < 0) continue;
        float tx = slot_x(u);
        if (u->x == 0) u->x = tx;
        u->x += (tx - u->x) * fminf(1, dt * 7);
        if (u->appear < 1 && (u->alive || u->appear > 0)) u->appear = fminf(1, u->appear + dt * 2.2f);
        if (u->flash > 0) u->flash = fmaxf(0, u->flash - dt * 3.5f);
        if (u->shake > 0) u->shake = fmaxf(0, u->shake - dt * 4);
        if (u->dead_t > 0) u->dead_t += dt;
        float L = 0;
        if (bst == BS_ACT && i == act_actor) {
            int melee = act_fx == FX_SLASH || act_fx == FX_STAB || act_fx == FX_BITE || act_fx == FX_SWEEP;
            float amp = melee ? 1.f : 0.35f;
            if (st_t < impact_t) L = st_t / impact_t; else L = fmaxf(0, 1 - (st_t - impact_t) / 0.3f);
            L = L * L * (3 - 2 * L) * amp;
        }
        u->lunge = L;
    }
    if (msg_t > 0) msg_t -= dt;
}

/* ---------- drawing helpers ---------- */
static void tri_marker(float x, float y, Col c, float a)
{
    float bob = sinf(T * 6) * 2;
    float p[] = { x - 6, y - 8 + bob, x + 6, y - 8 + bob, x, y + bob };
    g_tf_reset();
    g_poly(p, 3, c, a);
}

static void hp_bar(const Unit *u, float x)
{
    int w = u->big == 2 ? 80 : 40;
    int x0 = (int)(x - w / 2), y0 = 297;
    Col full = u->hero ? BONE : acc, empty = u->hero ? col(60, 56, 50) : DARKACC;
    float f = u->maxhp ? (float)u->hp / u->maxhp : 0;
    int fw = (int)(w * f + 0.5f);
    g_rect(x0, y0, w, 4, empty, 1);
    g_rect(x0, y0, fw, 4, full, 1);
    char s[8]; snprintf(s, sizeof(s), "%d", u->hp);
    g_text_c(s, (int)x, 304, 2, u->hero ? BONE : acc, 1);
}

static void draw_unit(int i)
{
    Battle *b = &run.b;
    Unit *u = &b->u[i];
    float a = u->appear;
    if (!u->alive) {
        if (u->dead_t <= 0 || u->dead_t > 0.6f) {
            if (u->hero) {   /* a fallen hero leaves a little cairn of bones */
                float x = u->x;
                g_tf_reset();
                g_line(x - 12, BY - 2, x + 10, BY - 5, 2, DIMBONE, 1);
                g_line(x - 6, BY - 8, x + 12, BY - 1, 2, DIMBONE, 1);
                g_ring(x - 2, BY - 12, 5, 5, 1.5f, DIMBONE, 1);
            }
            return;
        }
        a *= 1 - u->dead_t / 0.6f;
    }
    float x = u->x + u->lunge * 22 * (u->hero ? 1 : -1) + sinf(T * 70) * 3 * u->shake;
    float by = BY + (u->dead_t > 0 ? u->dead_t * 14 : 0) + (1 - u->appear) * 6;
    float lean = sinf(T * 1.4f + i * 1.7f) * 0.025f + u->lunge * 0.12f * (u->hero ? 1 : -1);
    g_alpha = a;
    FIG = mixc(BONE, acc, u->flash);
    if (u->hero) art_hero_pose(u->type, x, by, T + i * 0.7f, (bst == BS_ACT && i == act_actor) ? u->lunge : 0, 1);
    else art_monster_pose(u->type, x, by, T + i * 1.3f, (bst == BS_ACT && i == act_actor) ? u->lunge : 0, uscale(u));
    (void)lean;
    FIG = BONE;
    g_alpha = 1;
}

static void draw_unit_ui(int i)
{
    Battle *b = &run.b;
    Unit *u = &b->u[i];
    if (!u->alive) {
        if (u->hero) { g_text_c("0", (int)u->x, 304, 2, DIMBONE, 1); }
        return;
    }
    float x = u->x, top = BY - utop(u);
    if (u->appear < 0.5f) return;
    hp_bar(u, x);
    /* conditions above the head */
    int nc = 0, cs[NCOND];
    for (int c = 0; c < NCOND; c++) if (u->cond[c]) cs[nc++] = c;
    for (int k = 0; k < nc; k++) art_cond(cs[k], x - (nc - 1) * 6 + k * 12, top - 8, 1);
    /* monsters show what they plan to do */
    if (!u->hero) {
        float iy = top - 24;
        if (u->intent == -1 || u->cond[C_DAZE]) art_icon(IC_DAZED, x, iy, acc, 1);
        else if (u->intent >= 0) {
            const Move *mv = &MONS[u->type].mv[u->intent];
            char s[12] = "";
            if (mv->dmax > 0) {
                int lo = mv->dmin, hi = mv->dmax;
                if (u->cond[C_KINDLE]) { lo = (int)(lo * 1.5f + .5f); hi = (int)(hi * 1.5f + .5f); }
                snprintf(s, sizeof(s), "%d-%d", lo, hi);
            }
            int w = g_text_w(s, 2);
            float ix = x - (w ? (w + 16) / 2.f - 6 : 0);
            g_rect((int)ix - 9, (int)iy - 10, w + 22, 20, INK, 0.6f);
            float pulse = bst == BS_MONPRE && b->actor == i ? 0.6f + 0.4f * sinf(T * 18) : 1;
            art_icon(mv->icon, ix, iy, acc, pulse);
            if (w) g_text(s, (int)(ix + 10), (int)iy - 7, 2, acc, pulse);
        }
    }
}

/* how much damage is coming at each hero (shown above their heads) */
static void draw_threats(void)
{
    Battle *b = &run.b;
    int threat[3] = { 0 };
    for (int m = FIRST_MON; m < NU; m++) {
        Unit *u = &b->u[m];
        if (!u->alive || u->intent < 0) continue;
        const Move *mv = &MONS[u->type].mv[u->intent];
        if (mv->dmax <= 0) continue;
        int hi = u->cond[C_KINDLE] ? (int)(mv->dmax * 1.5f + .5f) : mv->dmax;
        if (mv->target == MT_ALL) { for (int h = 0; h < 3; h++) threat[h] += hi; }
        else if (u->type == M_KILN && u->intent == 0) {
            int t = u->itarget;
            if (t >= 0 && t < 3) threat[t] += hi;
            for (int s = 0, n = 0; s < 3 && n < 2; s++) { int h = hero_at_slot(&run, s); if (h >= 0) { if (h != t && n < 2) threat[h] += hi; n++; } }
        }
        else if (u->itarget >= 0 && u->itarget < 3) threat[u->itarget] += hi;
    }
    for (int h = 0; h < 3; h++) {
        Unit *u = &b->u[h];
        if (!u->alive || !threat[h]) continue;
        char s[8]; snprintf(s, sizeof(s), "%d", threat[h]);
        float top = BY - utop(u) - 24;
        int w = g_text_w(s, 2);
        float ix = u->x - (w + 16) / 2.f + 6;
        g_rect((int)ix - 9, (int)top - 10, w + 22, 20, INK, 0.6f);
        art_icon(IC_ATTACK, ix, top, acc, 0.9f);
        g_text(s, (int)(ix + 10), (int)top - 7, 2, acc, 0.9f);
    }
}

static void draw_parts(float dt)
{
    g_tf_reset();
    for (int i = 0; i < npart;) {
        Part *p = &parts[i];
        p->life -= dt;
        if (p->life <= 0) { parts[i] = parts[--npart]; continue; }
        p->x += p->vx * dt; p->y += p->vy * dt;
        float f = p->life / p->max;
        switch (p->kind) {
        case P_EMBER: p->vx += sinf(T * 2 + p->y * 0.05f) * 6 * dt; g_glow(p->x, p->y, p->size * 1.6f, p->c, f * 0.9f); break;
        case P_DUST: p->vy += 50 * dt; p->vx *= 0.98f; if (p->y > BY + 6) { p->y = BY + 6; p->vy = 0; p->vx *= 0.8f; } g_disc(p->x, p->y, p->size * 0.7f, p->c, f); break;
        case P_SPARK: p->vy += 200 * dt; g_line(p->x, p->y, p->x - p->vx * 0.03f, p->y - p->vy * 0.03f, p->size, p->c, f); break;
        case P_MOTE: g_glow(p->x, p->y, 4, p->c, f * 0.8f); break;
        case P_FIRE: p->vx *= 0.97f; g_glow(p->x, p->y, p->size * 2.5f * (0.5f + f), p->c, f); break;
        case P_CHEVRON: g_line(p->x - 3, p->y + 2, p->x, p->y, 1.2f, p->c, f); g_line(p->x, p->y, p->x + 3, p->y + 2, 1.2f, p->c, f); break;
        case P_NOTE: p->vy += 20 * dt; g_disc(p->x, p->y, 2, p->c, f); g_line(p->x + 1.8f, p->y, p->x + 1.8f, p->y - 7, 1, p->c, f); g_line(p->x + 1.8f, p->y - 7, p->x + 4.5f, p->y - 5, 1, p->c, f); break;
        }
        i++;
    }
}

static void draw_floaters(float dt)
{
    for (int i = 0; i < nfl;) {
        Floater *f = &fl[i];
        if (f->delay > 0) { f->delay -= dt; i++; continue; }
        f->t += dt;
        if (f->t > 1.0f) { fl[i] = fl[--nfl]; continue; }
        float a = f->t < 0.7f ? 1 : 1 - (f->t - 0.7f) / 0.3f;
        float rise = 22 * (1 - (1 - f->t) * (1 - f->t));
        int sc = f->sc;
        if (f->t < 0.08f && sc > 2) sc = sc + 1;
        int w = g_text_w(f->s, sc);
        int x = (int)f->x - w / 2, y = (int)(f->y - rise) - 7 * sc;
        if (x < 2) x = 2;
        if (x + w > SW - 2) x = SW - 2 - w;
        g_text(f->s, x + 1, y + 1, sc, INK, a);
        g_text(f->s, x, y, sc, f->c, a);
        i++;
    }
}

/* the moving part of an action: projectiles and slashes */
static void draw_action_fx(void)
{
    if (bst != BS_ACT) return;
    Battle *b = &run.b;
    Unit *a = &b->u[act_actor];
    float sx = a->x + (a->hero ? 20 : -20), sy = BY - utop(a) * 0.55f;
    int tg = act_target;
    float tx = tg >= 0 ? b->u[tg].x : (a->hero ? 400 : 110);
    float ty = tg >= 0 ? BY - utop(&b->u[tg]) * 0.5f : BY - 50;
    float p = st_t / impact_t;
    g_tf_reset();
    switch (act_fx) {
    case FX_BOLT:
        if (p < 1 && tg >= 0) {
            float x = sx + (tx - sx) * p, y = sy + (ty - sy) * p - sinf(p * 3.14f) * 20;
            g_glow(x, y, 16, acc, 0.6f);
            g_glow(x, y, 4, WARM, 1);
            spawn(P_FIRE, x, y, (frand() - .5f) * 20, -10, 0.3f, 1.4f, acc);
        }
        break;
    case FX_ARROW:
        if (p < 1) {
            int L[4], n = 0;
            if (tg >= 0) L[n++] = tg;
            else for (int i = FIRST_MON; i < NU && n < 4; i++) if (b->u[i].alive) L[n++] = i;
            for (int k = 0; k < n; k++) {
                Unit *t = &b->u[L[k]];
                float ex = t->x, ey = BY - utop(t) * 0.5f;
                float x = sx + (ex - sx) * p, y = sy + (ey - sy) * p - sinf(p * 3.14f) * 14;
                float dx = ex - sx, dy = ey - sy - cosf(p * 3.14f) * 14 * 3.14f, l = sqrtf(dx * dx + dy * dy) + 1e-3f;
                g_line(x - dx / l * 10, y - dy / l * 10, x, y, 1.4f, BONE, 1);
                g_line(x - dx / l * 10, y - dy / l * 10, x - dx / l * 13 - dy / l * 3, y - dy / l * 13 + dx / l * 3, 1, BONE, 1);
                g_glow(x, y, 4, acc, 0.8f);
            }
        }
        break;
    case FX_SONG:
        if (st_t < impact_t + 0.2f && frand() < 0.6f) {
            float nx = sx + (frand() - .5f) * 20;
            spawn(P_NOTE, nx, sy, (tx - sx) * 0.8f + (frand() - .5f) * 30, -30 - frand() * 30, 0.8f, 1.6f, acc);
        }
        if (st_t > impact_t && st_t < impact_t + 0.4f) {
            float f = (st_t - impact_t) / 0.4f;
            int L[4], n = 0;
            if (tg >= 0) L[n++] = tg;
            else for (int i = (a->hero && act_actor < FIRST_MON && SKILLS[act_skill].target == T_PARTY ? 0 : FIRST_MON); i < (SKILLS[act_skill].target == T_PARTY ? FIRST_MON : NU) && n < 4; i++) if (b->u[i].alive) L[n++] = i;
            for (int k = 0; k < n; k++) { Unit *t = &b->u[L[k]]; g_ring(t->x, BY - utop(t) * 0.5f, 16 + f * 18, 20 + f * 22, 1.2f, acc, 1 - f); }
        }
        break;
    case FX_KNIVES:
        if (p < 1 && tg >= 0)
            for (int k = 0; k < 2; k++) {
                float q = fminf(1, p * 1.2f - k * 0.2f); if (q < 0) continue;
                float x = sx + (tx - sx) * q, y = sy + (ty - sy) * q - sinf(q * 3.14f) * 10 + k * 6;
                g_line(x - 5, y, x + 5, y, 1.6f, BONE, 1);
            }
        break;
    case FX_HOLY:
        if (tg >= 0 && st_t > impact_t * 0.5f && st_t < impact_t + 0.35f) {
            float f = st_t < impact_t ? (st_t - impact_t * 0.5f) / (impact_t * 0.5f) : 1 - (st_t - impact_t) / 0.35f;
            for (int y = 40; y < (int)BY; y += 6) g_glow(tx, (float)y, 10, WARM, 0.18f * f);
            g_line(tx, 40, tx, BY, 3, WARM, 0.6f * f);
        }
        break;
    case FX_SLASH: case FX_STAB: case FX_SWEEP:
        if (st_t > impact_t && st_t < impact_t + 0.25f) {
            float f = 1 - (st_t - impact_t) / 0.25f;
            int L[4], n = 0;
            if (act_fx == FX_SWEEP || (act_actor < FIRST_MON && SKILLS[act_skill].target == T_FRONT2)) {
                for (int i = (a->hero ? FIRST_MON : 0); i < (a->hero ? NU : FIRST_MON) && n < 4; i++)
                    if ((b->u[i].alive || b->u[i].dead_t > 0) && b->u[i].slot < (act_fx == FX_SWEEP && !a->hero ? 3 : 2)) L[n++] = i;
            } else if (tg >= 0) L[n++] = tg;
            for (int k = 0; k < n; k++) {
                Unit *t = &b->u[L[k]];
                float cy = BY - utop(t) * 0.5f;
                if (act_fx == FX_STAB) g_line(t->x - 16, cy + 4, t->x + 16, cy - 4, 2.4f * f, acc, f);
                else g_arc(t->x, cy, 22, 26, 200, 330, 2.6f * f, acc, f);
            }
        }
        break;
    case FX_BITE:
        if (tg >= 0 && st_t > impact_t - 0.1f && st_t < impact_t + 0.25f) {
            float f = st_t < impact_t ? 1 : 1 - (st_t - impact_t) / 0.25f;
            float c = st_t < impact_t ? 1 - (impact_t - st_t) / 0.1f : 1;
            float cy = BY - utop(&b->u[tg]) * 0.5f;
            for (int k = -1; k <= 1; k += 2) {
                float y0 = cy + k * (14 - 10 * c);
                g_line(tx - 12, y0, tx, y0 + k * 6, 2, acc, f);
                g_line(tx, y0 + k * 6, tx + 12, y0, 2, acc, f);
            }
        }
        break;
    case FX_WARD:
        if (st_t > impact_t && st_t < impact_t + 0.4f) {
            float f = (st_t - impact_t) / 0.4f;
            int L[4], n = 0;
            if (act_actor < FIRST_MON && SKILLS[act_skill].target == T_PARTY) { for (int i = 0; i < 3; i++) if (b->u[i].alive) L[n++] = i; }
            else L[n++] = tg >= 0 ? tg : act_actor;
            for (int k = 0; k < n; k++) { Unit *t = &b->u[L[k]]; g_ring(t->x, BY - utop(t) * 0.5f, 20 + f * 14, 30 + f * 18, 1.5f, BONE, 1 - f); }
        }
        break;
    case FX_BREATH:
        if (st_t < impact_t + 0.2f) {
            float hx = a->x - 70, hy = BY - 120;
            for (int k = 0; k < 3; k++) spawn(P_FIRE, hx, hy, -220 - frand() * 120, 60 + frand() * 80, 0.6f, 2.4f, acc);
        }
        break;
    }
}

/* ---------- screens ---------- */
static void top_bar(void)
{
    g_text("FLOOR I - THE EMBER CRYPT", 8, 6, 2, acc, 1);
    char s[24]; snprintf(s, sizeof(s), "GOLD %d", run.gold);
    g_text_r(s, SW - 8, 6, 2, BONE, 1);
}

static void turn_strip(void)
{
    Battle *b = &run.b;
    int L[NU], n = 0;
    int from = b->turn_i - 1; if (from < 0) from = 0;
    for (int i = from; i < b->norder; i++) { int u = b->order[i]; if (b->u[u].alive) L[n++] = u; }
    if (!n) return;
    int w = n * 24 - 4, x = SW / 2 - w / 2, y = 26;
    for (int i = 0; i < n; i++) {
        Unit *u = &b->u[L[i]];
        int cur = L[i] == b->actor && i == 0 && bst != BS_INTRO && bst != BS_NEXT;
        Col c = u->hero ? BONE : acc;
        static const char HL[NCLASS] = { 'K', 'R', 'P', 'M', 'N', 'A', 'B', 'W' };
        char s[2] = { u->hero ? HL[u->type] : uname(u)[0], 0 };
        if (cur) { g_rect(x, y, 20, 20, c, 1); g_text_c(s, x + 10, y + 3, 2, INK, 1); }
        else { g_frame(x, y, 20, 20, c, 0.8f); g_text_c(s, x + 10, y + 3, 2, c, 0.9f); }
        x += 24;
    }
}

static void wrap_text(const char *s, int x, int y, int maxc, int sc, Col c, float a, int line_h)
{
    char buf[128]; snprintf(buf, sizeof(buf), "%s", s);
    char *p = buf;
    while (*p) {
        int n = (int)strlen(p);
        if (n > maxc) { n = maxc; while (n > 0 && p[n] != ' ') n--; if (n == 0) n = maxc; }
        char line[64]; snprintf(line, sizeof(line), "%.*s", n, p);
        g_text(line, x, y, sc, c, a);
        y += line_h;
        p += n; while (*p == ' ') p++;
    }
}

static void skill_box(int k, int x, int y, int w, const Unit *u, int sel, float a)
{
    static const char *LBL = "ABXY";
    int s = u->skill[k];
    int ready = skill_ready(u, k);
    Col frame = sel ? BONE : col(90, 86, 76);
    if (sel) g_rect(x, y, w, 32, acc, 0.12f);
    g_frame(x, y, w, 32, frame, a);
    char l[2] = { LBL[k], 0 };
    g_text(l, x + 7, y + 6, 2, ready ? acc : DIMBONE, a);
    g_text(SKILLS[s].name, x + 25, y + 6, 2, ready ? BONE : DIMBONE, a);
    if (!ready) for (int i = 0; i < u->cd[k]; i++) g_rect(x + 25 + i * 9, y + 25, 6, 3, acc, a * 0.8f);
}

static void panel(void)
{
    Battle *b = &run.b;
    g_rect(0, PANEL_Y, SW, 1, col(120, 114, 100), 1);
    int a = b->actor;
    Unit *u = &b->u[a];
    char t[64];
    if (bst == BS_INTRO || bst == BS_NEXT || bst == BS_TICK || bst == BS_WAIT) {
        return;
    }
    if (bst == BS_WON) { g_text_c("VICTORY", SW / 2, 340, 3, acc, fminf(1, st_t * 3)); return; }
    if (bst == BS_LOST) { g_text_c("THE PARTY HAS FALLEN", SW / 2, 340, 2, acc, fminf(1, st_t * 2)); return; }
    if (a >= FIRST_MON) {
        if (u->intent >= 0) {
            const Move *mv = &MONS[u->type].mv[u->intent];
            snprintf(t, sizeof(t), "%s", uname(u));
            g_text(t, 10, 328, 2, acc, 1);
            g_text(mv->name, 10, 350, 3, BONE, 1);
        }
        return;
    }
    if (inspect_on) {
        Unit *v = &b->u[inspect_i];
        snprintf(t, sizeof(t), "%s  %d/%d", uname(v), v->hp, v->maxhp);
        g_text(t, 10, 327, 2, v->hero ? BONE : acc, 1);
        char line[96] = "";
        if (!v->hero && v->intent >= 0) {
            const Move *mv = &MONS[v->type].mv[v->intent];
            if (mv->dmax) snprintf(line, sizeof(line), "NEXT: %s %d-%d", mv->name, mv->dmin, mv->dmax);
            else snprintf(line, sizeof(line), "NEXT: %s", mv->name);
            if (v->itarget >= 0 && v->itarget < FIRST_MON) { strncat(line, " ON ", sizeof(line) - strlen(line) - 1); strncat(line, uname(&b->u[v->itarget]), sizeof(line) - strlen(line) - 1); }
            if (mv->target == MT_ALL) strncat(line, " ON EVERYONE", sizeof(line) - strlen(line) - 1);
        } else if (!v->hero && v->intent == -1) snprintf(line, sizeof(line), "DAZED: LOSES ITS NEXT TURN");
        else if (v->hero) snprintf(line, sizeof(line), "%s, SPEED %d", CLASSES[v->type].role, v->spd);
        g_text(line, 10, 345, 2, MID, 1);
        char cl[96] = "";
        for (int c = 0; c < NCOND; c++) if (v->cond[c]) { if (cl[0]) strncat(cl, " ", sizeof(cl) - strlen(cl) - 1); strncat(cl, COND_NAMES[c], sizeof(cl) - strlen(cl) - 1); }
        if (!cl[0] && v->undead) snprintf(cl, sizeof(cl), "UNDEAD");
        else if (v->undead) strncat(cl, " - UNDEAD", sizeof(cl) - strlen(cl) - 1);
        g_text(cl, 10, 363, 2, acc, 1);
        return;
    }
    if (msg_t > 0) { g_text(msg, 10, 327, 2, acc, fminf(1, msg_t * 3)); }
    else if (bst == BS_TARGET || (bst == BS_ACT && cur_k >= 0)) {
        g_text(SKILLS[u->skill[cur_k]].desc, 10, 327, 2, BONE, 1);
    } else {
        g_text(uname(u), 10, 327, 2, BONE, 1);
        g_text("- CHOOSE A SKILL", 10 + g_text_w(uname(u), 2) + 12, 327, 2, MID, 1);
    }
    for (int k = 0; k < 4; k++) skill_box(k, 6 + k * 126, 346, 122, u, k == cur_k && (bst == BS_TARGET || bst == BS_ACT), bst == BS_ACT ? 0.5f : 1);
}

static void draw_stage(float dt, int with_monsters)
{
    memcpy(fb, bgbuf, sizeof(bgbuf));
    art_torches(T, acc);
    /* ambient embers rising from the torches */
    if (frand() < dt * 14) {
        float tx = frand() < 0.5f ? 176 : 336;
        spawn(P_EMBER, tx + (frand() - .5f) * 8, 184, (frand() - .5f) * 10, -12 - frand() * 18, 3 + frand() * 3, 1 + frand() * 0.6f, acc);
    }
    if (frand() < dt * 4) spawn(P_EMBER, 60 + frand() * 400, 250, (frand() - .5f) * 6, -8 - frand() * 10, 4, 0.9f, acc);
    Battle *b = &run.b;
    for (int i = 0; i < FIRST_MON; i++) draw_unit(i);
    if (with_monsters) for (int i = NU - 1; i >= FIRST_MON; i--) draw_unit(i);
    draw_action_fx();
    draw_parts(dt);
    (void)b;
}

static void apply_shake(void)
{
    if (shake <= 0) return;
    int dx = (int)(sinf(T * 90) * shake * 10), dy = (int)(cosf(T * 77) * shake * 6);
    static uint32_t tmp[SW * SH];
    memcpy(tmp, fb, sizeof(tmp));
    for (int y = 0; y < SH; y++) {
        int sy = y - dy; if (sy < 0) sy = 0; if (sy >= SH) sy = SH - 1;
        for (int x = 0; x < SW; x++) { int sx = x - dx; if (sx < 0) sx = 0; if (sx >= SW) sx = SW - 1; fb[y * SW + x] = tmp[sy * SW + sx]; }
    }
}

static void draw_battle(float dt)
{
    Battle *b = &run.b;
    draw_stage(dt, 1);
    apply_shake();
    /* markers */
    if (bst == BS_CHOOSE || bst == BS_TARGET) {
        Unit *u = &b->u[b->actor];
        tri_marker(u->x, BY - utop(u) - 36, BONE, 1);
    }
    if (bst == BS_TARGET) {
        Unit *u = &b->u[b->actor];
        int s = u->skill[cur_k];
        Unit *t = &b->u[tgt[tgt_i]];
        tri_marker(t->x, BY - utop(t) - (t->hero ? 36 : 40), acc, 1);
        int lo, hi; skill_preview(&run, b->actor, s, tgt[tgt_i], &lo, &hi);
        if (hi > 0) {
            char p[16];
            if (lo >= t->hp) snprintf(p, sizeof(p), "KILL"); else snprintf(p, sizeof(p), lo == hi ? "%d" : "%d-%d", lo, hi);
            int w = g_text_w(p, 2);
            int px = (int)t->x - w / 2; if (px + w > SW - 4) px = SW - 4 - w;
            g_rect(px - 3, (int)(BY - utop(t) - 66), w + 6, 18, INK, 0.75f);
            g_text(p, px, (int)(BY - utop(t) - 64), 2, WARM, 1);
        }
    }
    if (inspect_on && bst == BS_CHOOSE) {
        Unit *t = &b->u[inspect_i];
        tri_marker(t->x, BY - utop(t) - 40, MID, 1);
    }
    if (bst == BS_MONPRE) {
        Unit *u = &b->u[b->actor];
        if (u->itarget >= 0 && u->itarget < FIRST_MON) { Unit *t = &b->u[u->itarget]; tri_marker(t->x, BY - utop(t) - 36, acc, 1); }
    }
    for (int i = 0; i < NU; i++) if (b->u[i].type >= 0 && (b->u[i].alive || b->u[i].hero)) draw_unit_ui(i);
    if (bst == BS_CHOOSE || bst == BS_TARGET || bst == BS_MONPRE) draw_threats();
    draw_floaters(dt);
    top_bar();
    if (bst != BS_INTRO) turn_strip();
    panel();
    if (bst == BS_INTRO) {
        float a = st_t < 1.2f ? fminf(1, st_t * 3) : fmaxf(0, 1 - (st_t - 1.2f) / 0.4f);
        g_rect(0, 120, SW, 90, INK, 0.7f * a);
        g_text_c(intro_title, SW / 2, 136, 4, BONE, a);
        g_text_c(intro_sub, SW / 2, 180, 2, acc, a);
    }
}

static int pending_trigger;
/* ------------------------------------------------------------------ */
/* title                                                               */
/* ------------------------------------------------------------------ */
static int has_save, title_sel;

static void draw_title(float dt)
{
    if (bg_kind != 1) { art_background(bgbuf, acc, 1); bg_kind = 1; }
    memcpy(fb, bgbuf, sizeof(bgbuf));
    art_torches(T, acc);
    if (frand() < dt * 16) {
        float tx = frand() < 0.5f ? 176 : 336;
        spawn(P_EMBER, tx + (frand() - .5f) * 8, 184, (frand() - .5f) * 10, -12 - frand() * 18, 3 + frand() * 3, 1 + frand() * 0.6f, acc);
    }
    if (frand() < dt * 6) spawn(P_EMBER, 40 + frand() * 430, 260, (frand() - .5f) * 6, -10 - frand() * 10, 5, 1, acc);
    for (int c = 0; c < 4; c++) art_hero(c, 106 + c * 100.f, 290, T + c * 0.6f, 0, 1);
    draw_parts(dt);
    g_text_c("BONE", SW / 2 - 2, 64, 6, BONE, 1);
    g_text_c("AND EMBER", SW / 2, 116, 4, acc, 1);
    g_glow(SW / 2, 132, 120, acc, 0.12f);
    if (has_save) {
        static const char *O[2] = { "CONTINUE", "LANTERN HILL" };
        for (int i = 0; i < 2; i++) {
            int y = 316 + i * 24;
            if (i == title_sel) tri_marker(SW / 2 - g_text_w(O[i], 2) / 2 - 14, y + 11, acc, 1);
            g_text_c(O[i], SW / 2, y, 2, i == title_sel ? BONE : DIMBONE, 1);
        }
    } else {
        float p = 0.55f + 0.45f * sinf(T * 3);
        g_text_c("PRESS A TO BEGIN", SW / 2, 328, 2, BONE, p);
    }
    g_text_c("PROTOTYPE 5", SW / 2, 366, 2, DIMBONE, 0.7f);
}

/* ------------------------------------------------------------------ */
/* Lantern Hill                                                        */
/* ------------------------------------------------------------------ */
static uint32_t townbuf[SW * SH];
static int town_ready, town_sel = 5, barracks_on, bar_sel;
static char banner1[48], banner2[64]; static float banner_t;
static int start_unlocked[NCLASS];
static int end_banked, end_danger_before, end_abandoned, end_won_flag;

static const char *TOWN_NAME[6] = { "THE BARRACKS", "THE FORGE", "THE CHAPEL", "THE CARTOGRAPHER", "THE MARKET", "THE CRYPT GATE" };
static const int TOWN_UP[6] = { -1, UP_FORGE, UP_CHAPEL, UP_CARTO, UP_MARKET, -1 };
static const char *UP_TEXT[NUP][3] = {
    { "HEROES START A RUN WITH THEIR FIRST SKILL SHARPENED.", "HEROES START WITH THEIR FIRST TWO SKILLS SHARPENED.", "EVERY HERO STARTS WITH TWO SHARPENED SKILLS." },
    { "EVERY HERO STARTS WITH 4 MORE HEALTH.", "EVERY HERO STARTS WITH 8 MORE HEALTH.", "EVERY HERO STARTS WITH 8 MORE HEALTH." },
    { "THE SPECIAL ROOMS SHOW ON THE MAP FROM THE START.", "THE MAP ALSO MARKS THE WALLS THAT HIDE THE VAULT.", "SPECIAL ROOMS SHOWN, THE VAULT'S WALLS MARKED." },
    { "THE MERCHANT'S PRICES DROP BY A QUARTER.", "THE MERCHANT ALSO STOCKS A SECOND RELIC.", "LOWER PRICES AND A SECOND RELIC." },
};

static void banner(const char *a, const char *b) { snprintf(banner1, sizeof(banner1), "%s", a); snprintf(banner2, sizeof(banner2), "%s", b); banner_t = 3.2f; }

static void profile_store(void) { profile_save(&prof, PROFILE_FILE); }

/* things found during a run are remembered by the town straight away */
static void sync_unlocks(void)
{
    int changed = 0;
    for (int c = NSTARTCLASS; c < NCLASS; c++)
        if ((run.unlock_mask >> c & 1) && !prof.unlocked[c]) {
            prof.unlocked[c] = 1; changed = 1;
            char b[64]; snprintf(b, sizeof(b), "THE %s - HIRE AT THE BARRACKS", CLASSES[c].name);
            banner("NEW HERO UNLOCKED", b);
            sfx(SFX_WIN);
        }
    for (int i = 0; i < NRELIC; i++) if (run.relic[i] && !prof.relic_found[i]) { prof.relic_found[i] = 1; changed = 1; }
    if (changed) profile_store();
}

static void finish_run(int won, int abandoned)
{
    sync_unlocks();
    end_won_flag = won; end_abandoned = abandoned;
    end_danger_before = prof.danger;
    end_banked = won ? run.gold : run.gold / 2;
    prof.gold += end_banked;
    if (won) { prof.wins++; prof.danger = 0; }
    else { prof.falls++; if (prof.danger < 3) prof.danger++; }
    profile_store();
    remove(SAVE_FILE); has_save = 0;
    go(S_END);
}

static void draw_banner(void)
{
    if (banner_t <= 0) return;
    float a = fminf(1, banner_t * 2) * fminf(1, (3.2f - banner_t) * 4 + 0.2f);
    g_rect(0, 140, SW, 70, INK, 0.85f * a);
    g_rect(0, 140, SW, 1, GOLDC, a); g_rect(0, 209, SW, 1, GOLDC, a);
    g_text_c(banner1, SW / 2, 150, 3, GOLDC, a);
    g_text_c(banner2, SW / 2, 184, 2, BONE, a);
}

static int upgrade_cost(int up) { int l = prof.up[up]; return l < UP_MAX[up] ? UP_COST[up][l] : -1; }

static void draw_town(float dt)
{
    if (!town_ready) { art_town_background(townbuf); town_ready = 1; }
    memcpy(fb, townbuf, sizeof(townbuf));
    art_town_lights(T, GOLDC, acc);
    if (frand() < dt * 5) spawn(P_EMBER, TOWN_X[5] + (frand() - .5f) * 40, 250, (frand() - .5f) * 8, -14 - frand() * 14, 3, 1, acc);
    if (frand() < dt * 2) spawn(P_MOTE, frand() * SW, 200 + frand() * 50, (frand() - .5f) * 8, -4, 3, 1, GOLDC);
    draw_parts(dt);
    g_text("LANTERN HILL", 8, 6, 2, GOLDC, 1);
    char s[96]; snprintf(s, sizeof(s), "GOLD %d", prof.gold);
    g_text_r(s, SW - 8, 6, 2, BONE, 1);
    if (prof.danger) { snprintf(s, sizeof(s), "THE CRYPT HAS CHANGED: DANGER %d", prof.danger); g_text_c(s, SW / 2, 28, 2, acc, 0.85f); }
    /* upgrade pips and the lantern over the chosen building */
    for (int i = 0; i < 6; i++) {
        float x = TOWN_X[i];
        if (TOWN_UP[i] >= 0) {
            int up = TOWN_UP[i];
            for (int k = 0; k < UP_MAX[up]; k++) {
                int px = (int)x - UP_MAX[up] * 6 + k * 12 + 2;
                if (k < prof.up[up]) g_rect(px, 108, 8, 8, GOLDC, 1); else g_frame(px, 108, 8, 8, DIMBONE, 1);
            }
        }
        if (i == 0) { int n = 0; for (int c = NSTARTCLASS; c < NCLASS; c++) n += prof.hired[c]; snprintf(s, sizeof(s), "%d/4", n); g_text_c(s, (int)x, 106, 1 + 1, DIMBONE, 1); }
    }
    if (!barracks_on) {
        float x = TOWN_X[town_sel];
        tri_marker(x, 92, GOLDC, 1);
        g_glow(x, 230, 50, GOLDC, 0.08f);
    }
    /* the panel */
    g_rect(0, 274, SW, 1, col(120, 114, 100), 1);
    if (barracks_on) {
        g_rect(0, 0, SW, 274, INK, 0.9f);
        g_text_c("THE BARRACKS", SW / 2, 40, 2, GOLDC, 1);
        for (int k = 0; k < 4; k++) {
            int c = NSTARTCLASS + k;
            float x = 92 + k * 110.f;
            if (prof.unlocked[c]) { g_alpha = k == bar_sel ? 1 : 0.6f; art_hero(c, x, 218, T + k, sinf(T * 1.3f + k) * 0.02f, 1); g_alpha = 1; }
            else { g_alpha = 0.18f; FIG = DIMBONE; art_hero(c, x, 218, 0, 0, 1); FIG = BONE; g_alpha = 1; g_text_c("?", (int)x, 160, 3, DIMBONE, 1); }
            if (k == bar_sel) tri_marker(x, 218 - art_top(1, c) - 14, GOLDC, 1);
            const char *st = prof.hired[c] ? "HIRED" : prof.unlocked[c] ? "60 GOLD" : "LOCKED";
            g_text_c(st, (int)x, 232, 2, prof.hired[c] ? BONE : prof.unlocked[c] ? GOLDC : DIMBONE, 1);
        }
        int c = NSTARTCLASS + bar_sel;
        if (prof.unlocked[c]) {
            snprintf(s, sizeof(s), "%s - %s", CLASSES[c].name, CLASSES[c].role); g_text(s, 8, 282, 2, BONE, 1);
            char sk[64] = "";
            for (int k = 0; k < 4; k++) { strncat(sk, SKILLS[CLASSES[c].start[k]].name, sizeof(sk) - strlen(sk) - 1); if (k < 3) strncat(sk, "  ", sizeof(sk) - strlen(sk) - 1); }
            g_text(sk, 8, 302, 2, acc, 1);
            snprintf(s, sizeof(s), "HEALTH %d  SPEED %d", CLASSES[c].hp, CLASSES[c].spd); g_text(s, 8, 320, 2, MID, 1);
        } else {
            g_text("A HERO YOU HAVEN'T MET YET", 8, 282, 2, BONE, 1);
            g_text(UNLOCK_HINT[c], 8, 302, 2, acc, 1);
        }
        const char *hint = prof.hired[c] ? "B: BACK" : prof.unlocked[c] ? (prof.gold >= HIRE_COST ? "A: HIRE FOR 60 GOLD   B: BACK" : "NEED 60 GOLD   B: BACK") : "B: BACK";
        if (msg_t > 0) g_text(msg, 8, 342, 2, acc, 1);
        g_text(hint, 8, 362, 2, DIMBONE, 1);
        return;
    }
    g_text(TOWN_NAME[town_sel], 8, 282, 2, GOLDC, 1);
    const char *hint = "LEFT/RIGHT: WALK   A: ENTER";
    char act[64] = "";
    if (town_sel == 0) {
        wrap_text("HIRE THE HEROES YOU'VE UNLOCKED. EACH ONE JOINS YOUR CHOICES AT THE CRYPT GATE.", 8, 302, 41, 2, BONE, 1, 18);
    } else if (town_sel == 5) {
        wrap_text("CHOOSE THREE HEROES AND DESCEND INTO THE EMBER CRYPT.", 8, 302, 41, 2, BONE, 1, 18);
        snprintf(act, sizeof(act), "RUNS %d   WINS %d", prof.runs, prof.wins);
        hint = "A: CHOOSE YOUR PARTY";
    } else {
        int up = TOWN_UP[town_sel], l = prof.up[up], cost = upgrade_cost(up);
        if (l < UP_MAX[up]) {
            snprintf(s, sizeof(s), "NEXT: %s", UP_TEXT[up][l]);
            wrap_text(s, 8, 302, 41, 2, BONE, 1, 18);
            snprintf(act, sizeof(act), "LEVEL %d OF %d", l, UP_MAX[up]);
            static char hb[48]; snprintf(hb, sizeof(hb), prof.gold >= cost ? "A: UPGRADE FOR %d GOLD" : "NEED %d GOLD", cost); hint = hb;
        } else {
            wrap_text(UP_TEXT[up][2], 8, 302, 41, 2, BONE, 1, 18);
            snprintf(act, sizeof(act), "FULLY UPGRADED");
            hint = "LEFT/RIGHT: WALK";
        }
    }
    if (msg_t > 0) g_text(msg, 8, 342, 2, acc, 1);
    else if (act[0]) g_text(act, 8, 342, 2, MID, 1);
    g_text(hint, 8, 362, 2, DIMBONE, 1);
}

static void town_press(int b)
{
    if (barracks_on) {
        int c = NSTARTCLASS + bar_sel;
        if (b == B_LEFT || b == B_UP) { bar_sel = (bar_sel + 3) % 4; sfx(SFX_TICK); }
        else if (b == B_RIGHT || b == B_DOWN) { bar_sel = (bar_sel + 1) % 4; sfx(SFX_TICK); }
        else if (b == B_B) { barracks_on = 0; sfx(SFX_BACK); }
        else if (b == B_A) {
            if (prof.unlocked[c] && !prof.hired[c] && prof.gold >= HIRE_COST) {
                prof.gold -= HIRE_COST; prof.hired[c] = 1; profile_store(); sfx(SFX_COIN);
                char t[48]; snprintf(t, sizeof(t), "THE %s JOINS YOU", CLASSES[c].name); say(t);
            } else if (prof.unlocked[c] && !prof.hired[c]) { say("NOT ENOUGH GOLD"); sfx(SFX_BACK); }
            else sfx(SFX_BACK);
        }
        return;
    }
    if (b == B_LEFT) { town_sel = (town_sel + 5) % 6; sfx(SFX_STEP); msg_t = 0; }
    else if (b == B_RIGHT) { town_sel = (town_sel + 1) % 6; sfx(SFX_STEP); msg_t = 0; }
    else if (b == B_A) {
        if (town_sel == 0) { barracks_on = 1; bar_sel = 0; sfx(SFX_CONFIRM); }
        else if (town_sel == 5) { sfx(SFX_CONFIRM); npicked = 0; ps_cursor = 0; go(S_PARTY); }
        else {
            int up = TOWN_UP[town_sel], cost = upgrade_cost(up);
            if (cost < 0) { sfx(SFX_BACK); return; }
            if (prof.gold < cost) { say("NOT ENOUGH GOLD"); sfx(SFX_BACK); return; }
            prof.gold -= cost; prof.up[up]++; profile_store(); sfx(SFX_COIN);
            say("UPGRADED");
        }
    }
}

/* the heroes you can take into the crypt */
static int avail_list(int *out) { int n = 0; for (int c = 0; c < NCLASS; c++) if (prof.hired[c]) out[n++] = c; return n; }

/* ------------------------------------------------------------------ */
/* party select                                                        */
/* ------------------------------------------------------------------ */
static int is_picked(int c) { for (int i = 0; i < npicked; i++) if (picked[i] == c) return i + 1; return 0; }

static void draw_party(float dt)
{
    if (bg_kind != 0) { art_background(bgbuf, acc, 0); bg_kind = 0; }
    memcpy(fb, bgbuf, sizeof(bgbuf));
    art_torches(T, acc);
    if (frand() < dt * 10) {
        float tx = frand() < 0.5f ? 176 : 336;
        spawn(P_EMBER, tx + (frand() - .5f) * 8, 184, (frand() - .5f) * 10, -12 - frand() * 18, 3, 1.2f, acc);
    }
    draw_parts(dt);
    g_text_c("CHOOSE THREE HEROES", SW / 2, 8, 2, acc, 1);
    int L[NCLASS], n = avail_list(L);
    if (ps_cursor >= n) ps_cursor = 0;
    float sp = n <= 4 ? 112.f : 480.f / n, sc = n <= 4 ? 1.f : n <= 5 ? 0.85f : n <= 6 ? 0.78f : 0.7f;
    for (int i = 0; i < n; i++) {
        int c = L[i];
        float x = SW / 2.f - (n - 1) * sp / 2 + i * sp;
        int p = is_picked(c);
        g_alpha = p || i == ps_cursor ? 1 : 0.5f;
        art_hero(c, x, 270, T + i, sinf(T * 1.3f + i) * 0.02f, sc);
        g_alpha = 1;
        if (i == ps_cursor) tri_marker(x, 270 - art_top(1, c) * sc - 16, acc, 1);
        if (p) {
            static const char *POS[3] = { "1 FRONT", "2 MIDDLE", "3 BACK" };
            static const char *NUM[3] = { "1", "2", "3" };
            g_text_c(n <= 4 ? POS[p - 1] : NUM[p - 1], (int)x, 280, 2, acc, 1);
        }
    }
    const ClassDef *cd = &CLASSES[L[ps_cursor]];
    g_rect(0, PANEL_Y - 18, SW, 1, col(120, 114, 100), 1);
    char t[64]; snprintf(t, sizeof(t), "%s - %s", cd->name, cd->role);
    g_text(t, 10, 310, 2, BONE, 1);
    snprintf(t, sizeof(t), "HEALTH %d  SPEED %d", cd->hp + 4 * prof.up[UP_CHAPEL], cd->spd);
    g_text(t, 10, 328, 2, MID, 1);
    char sk[64] = "";
    for (int k = 0; k < 4; k++) { strncat(sk, SKILLS[cd->start[k]].name, sizeof(sk) - strlen(sk) - 1); if (k < prof.up[UP_FORGE] && k < 2) strncat(sk, "+", sizeof(sk) - strlen(sk) - 1); if (k < 3) strncat(sk, "  ", sizeof(sk) - strlen(sk) - 1); }
    g_text(sk, 10, 346, 2, acc, 1);
    if (npicked == 3) g_text("START OR A: DESCEND", 10, 366, 2, BONE, 0.6f + 0.4f * sinf(T * 4));
    else g_text(n > 4 ? "A: CHOOSE  B: UNDO  1 IS THE FRONT" : "A: CHOOSE   B: UNDO", 10, 366, 2, DIMBONE, 1);
}

/* ------------------------------------------------------------------ */
/* the floor map                                                       */
/* ------------------------------------------------------------------ */
#define MAP_PX 66
#define MAP_PY 46
#define MAP_OX 25
#define MAP_OY 34
static float mk_x, mk_y;          /* the party marker, gliding between rooms */
static int moving_to = -1;
static float move_t;

static float room_cx(int x) { return MAP_OX + x * MAP_PX + MAP_PX / 2.f; }
static float room_cy(int y) { return MAP_OY + y * MAP_PY + MAP_PY / 2.f; }

static const char *room_name(const Room *m)
{
    switch (m->type) {
    case RT_START: return "THE CRYPT GATE";
    case RT_FIGHT: return m->cleared ? "AN EMPTY CHAMBER" : "A CRYPT CHAMBER";
    case RT_ELITE: return m->cleared ? "THE COLD KILN" : "THE KILN";
    case RT_BOSS: return "THE WYRM'S LAIR";
    case RT_TREASURE: return m->cleared ? "AN EMPTY TREASURE ROOM" : "A TREASURE ROOM";
    case RT_SHRINE: return m->cleared ? "A SPENT SHRINE" : "A SHRINE";
    case RT_CAMPFIRE: return m->cleared ? "A DEAD CAMPFIRE" : "A CAMPFIRE";
    case RT_MERCHANT: return "THE MERCHANT";
    case RT_EVENT: return m->cleared ? "A QUIET ROOM" : "A STRANGE ROOM";
    case RT_SECRET: return m->cleared ? "THE EMPTY VAULT" : "THE HIDDEN VAULT";
    }
    return "";
}

static void map_icon(int type, float x, float y, Col c, float a)
{
    g_tf_reset();
    switch (type) {
    case RT_START:
        for (int k = 0; k < 3; k++) g_line(x - 7 + k * 5.f, y + 5 - k * 4.f, x - 2 + k * 5.f, y + 5 - k * 4.f, 1.6f, c, a);
        for (int k = 0; k < 3; k++) g_line(x - 2 + k * 5.f, y + 5 - k * 4.f, x - 2 + k * 5.f, y + 1 - k * 4.f, 1.6f, c, a);
        break;
    case RT_FIGHT: art_icon(IC_ATTACK, x, y, c, a); break;
    case RT_ELITE: art_icon(IC_MULTI, x, y, c, a); break;
    case RT_BOSS: art_icon(IC_ROT, x, y, c, a); g_line(x - 6, y - 5, x - 9, y - 10, 1.5f, c, a); g_line(x + 6, y - 5, x + 9, y - 10, 1.5f, c, a); break;
    case RT_TREASURE: case RT_SECRET: {
        float b[] = { x - 8, y + 6, x + 8, y + 6, x + 8, y - 2, x - 8, y - 2 };
        g_poly(b, 4, c, a);
        g_arc(x, y - 2, 8, 5, 180, 360, 1.8f, c, a);
        g_disc(x, y + 1, 1.6f, INK, a);
        if (type == RT_SECRET) g_glow(x, y, 14, acc, 0.5f * a);
        break; }
    case RT_SHRINE:
        g_line(x, y + 7, x, y - 1, 3, c, a);
        g_line(x - 5, y + 7, x + 5, y + 7, 1.6f, c, a);
        g_disc(x, y - 4, 3, c, a);
        g_glow(x, y - 4, 8, acc, 0.5f * a);
        break;
    case RT_CAMPFIRE: art_icon(IC_FIRE, x, y, c, a); break;
    case RT_MERCHANT:
        g_ring(x, y, 6.5f, 6.5f, 1.6f, c, a);
        g_line(x, y - 4, x, y + 4, 1.4f, c, a);
        g_line(x - 2.5f, y - 2, x + 2.5f, y - 2, 1.2f, c, a);
        g_line(x - 2.5f, y + 2, x + 2.5f, y + 2, 1.2f, c, a);
        break;
    case RT_EVENT: g_text_c("?", (int)x, (int)y - 7, 2, c, a); break;
    }
}

/* special rooms show what they are as soon as they're seen; fights and events stay a mystery */
static int known_from_afar(int type) { return type == RT_BOSS || type == RT_TREASURE || type == RT_SHRINE || type == RT_CAMPFIRE || type == RT_MERCHANT || type == RT_SECRET; }

static void draw_map(float dt)
{
    g_fill(INK);
    /* faint engraved texture */
    for (int y = 30; y < 270; y += 22) for (int x = (y / 22 % 2) * 18; x < SW; x += 36) g_line((float)x, (float)y, x + 30.f, (float)y, 0.5f, BONE, 0.05f);
    g_text("FLOOR I - THE EMBER CRYPT", 8, 6, 2, acc, 1);
    char s[64]; snprintf(s, sizeof(s), "GOLD %d", run.gold);
    g_text_r(s, SW - 8, 6, 2, BONE, 1);
    /* doorways */
    for (int i = 0; i < run.nrooms; i++) {
        Room *m = &run.rooms[i];
        if (!m->visited) continue;
        for (int d = 0; d < 4; d++) {
            int n = room_neighbour(&run, i, d);
            if (n < 0 || !run.rooms[n].seen) continue;
            float x0 = room_cx(m->x), y0 = room_cy(m->y), x1 = room_cx(run.rooms[n].x), y1 = room_cy(run.rooms[n].y);
            if (d >= 2) g_line(x0 + (x1 > x0 ? 25 : -25), y0, x1 + (x1 > x0 ? -25 : 25), y1, 3, BONE, 0.7f);
            else g_line(x0, y0 + (y1 > y0 ? 16 : -16), x1, y1 + (y1 > y0 ? -16 : 16), 3, BONE, 0.7f);
        }
    }
    /* rooms */
    for (int i = 0; i < run.nrooms; i++) {
        Room *m = &run.rooms[i];
        if (!m->seen) continue;
        int x = (int)room_cx(m->x) - 25, y = (int)room_cy(m->y) - 16;
        if (m->visited) {
            g_rect(x, y, 50, 32, BONE, 0.05f);
            g_frame(x, y, 50, 32, BONE, 0.85f);
            g_frame(x + 3, y + 3, 44, 26, BONE, 0.2f);
            map_icon(m->type, room_cx(m->x), room_cy(m->y), m->cleared && m->type != RT_MERCHANT ? DIMBONE : (m->type == RT_START ? MID : acc), 1);
        } else {
            g_frame(x, y, 50, 32, DIMBONE, 0.7f);
            if (known_from_afar(m->type)) map_icon(m->type, room_cx(m->x), room_cy(m->y), m->type == RT_BOSS ? acc : MID, 0.8f);
            else g_text_c("?", (int)room_cx(m->x), (int)room_cy(m->y) - 7, 2, DIMBONE, 1);
        }
    }
    /* the cartographer marks the walls that hide the vault */
    if (run.carto >= 2 && !run.secret_found)
        for (int i = 0; i < run.nrooms; i++) {
            Room *m = &run.rooms[i];
            if (m->type != RT_SECRET) continue;
            static const int DX4[4] = { 0, 0, -1, 1 }, DY4[4] = { -1, 1, 0, 0 };
            for (int d = 0; d < 4; d++) {
                int n = room_at(&run, m->x + DX4[d], m->y + DY4[d]);
                if (n >= 0 && run.rooms[n].seen && !run.rooms[n].searched) { float tw = 0.6f + 0.4f * sinf(T * 5 + n); g_glow(room_cx(run.rooms[n].x) + 18, room_cy(run.rooms[n].y) - 10, 5, GOLDC, tw); g_text("X", (int)room_cx(run.rooms[n].x) + 14, (int)room_cy(run.rooms[n].y) - 14, 1, GOLDC, tw); }
            }
        }
    /* the party */
    Room *c = &run.rooms[run.cur];
    float tx = room_cx(c->x), ty = room_cy(c->y);
    if (moving_to >= 0) {
        float p = fminf(1, move_t / 0.22f); p = p * p * (3 - 2 * p);
        tx += (room_cx(run.rooms[moving_to].x) - tx) * p;
        ty += (room_cy(run.rooms[moving_to].y) - ty) * p;
    }
    mk_x = tx; mk_y = ty;
    int cx = (int)room_cx(c->x) - 25, cy = (int)room_cy(c->y) - 16;
    if (moving_to < 0) g_frame(cx - 2, cy - 2, 54, 36, acc, 0.6f + 0.3f * sinf(T * 4));
    float bob = sinf(T * 3) * 1.5f;
    g_glow(mk_x + 16, mk_y - 8 + bob, 16, acc, 0.5f);
    g_disc(mk_x + 16, mk_y - 8 + bob, 3, acc, 1);
    g_glow(mk_x + 16, mk_y - 9 + bob, 3, WARM, 1);
    if (frand() < dt * 6) spawn(P_EMBER, mk_x + 16, mk_y - 10, (frand() - .5f) * 8, -10 - frand() * 10, 1.2f, 0.8f, acc);
    draw_parts(dt);

    /* the panel */
    g_rect(0, 272, SW, 1, col(120, 114, 100), 1);
    g_text(room_name(c), 8, 278, 2, BONE, 1);
    for (int i = 0; i < 3; i++) {
        Unit *h = &run.hero[i];
        hp_label(s, sizeof(s), h);
        int x = 8 + i * 168;
        g_text(s, x, 300, 2, h->hp * 3 < h->maxhp ? acc : BONE, 1);
        g_rect(x, 318, 150, 3, col(60, 56, 50), 1);
        g_rect(x, 318, 150 * h->hp / (h->maxhp ? h->maxhp : 1), 3, BONE, 1);
    }
    if (msg_t > 0) g_text(msg, 8, 330, 2, acc, fminf(1, msg_t * 2));
    else if (run.danger > 0) { snprintf(s, sizeof(s), "THE CRYPT HAS CHANGED: DANGER %d", run.danger); g_text(s, 8, 330, 2, acc, 0.75f); }
    const char *hint = c->searched ? "D-PAD: MOVE      START: MENU" : "D-PAD: MOVE   X: SEARCH   START: MENU";
    if (c->type == RT_MERCHANT || ((c->type == RT_SHRINE || c->type == RT_EVENT || c->type == RT_TREASURE) && !c->cleared))
        hint = c->searched ? "D-PAD: MOVE   A: ENTER   START: MENU" : "D-PAD: MOVE  A: ENTER  X: SEARCH";
    g_text(hint, 8, 362, 2, DIMBONE, 1);
}

/* ------------------------------------------------------------------ */
/* rooms without a fight: one screen with a picture and some choices    */
/* ------------------------------------------------------------------ */
enum { PIC_NONE, PIC_CHEST, PIC_VAULT, PIC_SHRINE, PIC_FIRE, PIC_MERCHANT, PIC_WELL, PIC_RUBBLE, PIC_ORACLE, PIC_GHOUL, PIC_CANDLES };
enum { OP_LEAVE = 90, OP_DONE = 91, OP_BACK = 92 };
typedef struct { char label[40]; char detail[96]; int enabled, id; } Opt;
static struct { char title[40]; char text[200]; int pic; Opt opt[5]; int nopt, sel; } sc;

/* after a reward or a skill choice, where do we go? */
enum { AFTER_MAP, AFTER_SCENE };
static int after_pick = AFTER_MAP, pick_mode, pick_hero, pick_skill, pick_from_reward;
enum { PICK_REPLACE, PICK_UPGRADE };
static int reward_gold_note, reward_kind;
static int event_fight_bonus;

static void save_now(void) { run_save(&run, SAVE_FILE); has_save = 1; }
static void clear_room(void) { run.rooms[run.cur].cleared = 1; run.override_on = 0; }

static void opt_add(const char *label, const char *detail, int enabled, int id)
{
    if (sc.nopt >= 5) return;
    Opt *o = &sc.opt[sc.nopt++];
    snprintf(o->label, sizeof(o->label), "%s", label);
    snprintf(o->detail, sizeof(o->detail), "%s", detail ? detail : "");
    o->enabled = enabled; o->id = id;
}

static void scene_reset(const char *title, const char *text, int pic)
{
    memset(&sc, 0, sizeof(sc));
    snprintf(sc.title, sizeof(sc.title), "%s", title);
    snprintf(sc.text, sizeof(sc.text), "%s", text);
    sc.pic = pic;
}

static void scene_result(const char *text)
{
    snprintf(sc.text, sizeof(sc.text), "%s", text);
    sc.nopt = 0; sc.sel = 0;
    opt_add("CONTINUE", NULL, 1, OP_DONE);
}

static int random_hero(void) { return rnd(0, 2); }

static void start_fight(const char *title, const char *sub)
{
    snprintf(intro_title, sizeof(intro_title), "%s", title);
    snprintf(intro_sub, sizeof(intro_sub), "%s", sub);
    go(S_BATTLE);
}

static void start_event_fight(int mon, const char *title, const char *sub, int bonus)
{
    run.override_on = 1;
    run.fight_comp_override[0] = mon;
    for (int k = 1; k < 4; k++) run.fight_comp_override[k] = -1;
    event_fight_bonus = bonus;
    start_fight(title, sub);
}

static void open_rewards(int kind, int gold_note)
{
    rewards_roll(&run, rw, kind);
    rw_sel = 0; reward_kind = kind; reward_gold_note = gold_note;
    go(S_REWARD);
}

static void open_pick(int mode, int hero, int skill, int from_reward, int after)
{
    pick_mode = mode; pick_hero = hero; pick_skill = skill; pick_from_reward = from_reward; after_pick = after;
    rep_sel = 0;
    state = S_PICK;
}

static void merchant_build(void);

static void scene_open(void)
{
    Room *m = &run.rooms[run.cur];
    char t[200];
    switch (m->type) {
    case RT_TREASURE:
        scene_reset("A TREASURE ROOM", "AN IRON-BOUND CHEST SITS ALONE IN THE DUST. NOTHING ELSE IN HERE MOVES.", PIC_CHEST);
        opt_add("OPEN THE CHEST", NULL, 1, 1);
        opt_add("LEAVE IT", NULL, 1, OP_LEAVE);
        break;
    case RT_SECRET:
        scene_reset("THE HIDDEN VAULT", "BEHIND THE LOOSE STONES: A FORGOTTEN VAULT. GOLD GLITTERS BETWEEN OLD BONES.", PIC_VAULT);
        opt_add("TAKE WHAT'S HERE", NULL, 1, 1);
        break;
    case RT_SHRINE:
        scene_reset(SHRINE_NAMES[m->variant], SHRINE_TEXT[m->variant], PIC_SHRINE);
        opt_add("ACCEPT", NULL, 1, 1);
        opt_add("WALK AWAY", NULL, 1, OP_LEAVE);
        break;
    case RT_CAMPFIRE:
        scene_reset("A CAMPFIRE", "A FIRE STILL BURNS HERE. SOMEONE RESTED BEFORE YOU, AND DIDN'T LEAVE.", PIC_FIRE);
        opt_add("REST: EVERY HERO HEALS 40%", NULL, 1, 1);
        opt_add("TRAIN: SHARPEN ONE SKILL", NULL, 1, 2);
        opt_add("LEAVE", NULL, 1, OP_LEAVE);
        break;
    case RT_MERCHANT:
        scene_reset("THE MERCHANT", "", PIC_MERCHANT);
        merchant_build();
        break;
    case RT_EVENT:
        switch (m->variant) {
        case EVT_WELL:
            scene_reset("THE WHISPERING WELL", "COINS GLINT FAR BELOW. SOMETHING DOWN THERE IS WHISPERING YOUR NAMES.", PIC_WELL);
            opt_add("TOSS IN 10 GOLD", NULL, run.gold >= 10, 1);
            opt_add("CLIMB DOWN FOR THE COINS", NULL, 1, 2);
            opt_add("LEAVE", NULL, 1, OP_LEAVE);
            break;
        case EVT_ADVENTURER:
            scene_reset("THE TRAPPED ADVENTURER", "A KNIGHT LIES PINNED UNDER FALLEN STONE. HE BEGS FOR HELP.", PIC_RUBBLE);
            opt_add("LIFT THE STONE", NULL, 1, 1);
            opt_add("TAKE HIS PURSE", NULL, 1, 2);
            opt_add("LEAVE", NULL, 1, OP_LEAVE);
            break;
        case EVT_ORACLE:
            scene_reset("THE BONE ORACLE", "A SKULL ON A PEDESTAL OFFERS TO TEACH ONE OF YOU, FOR A PRICE.", PIC_ORACLE);
            opt_add("PAY 25 GOLD", NULL, run.gold >= 25, 1);
            opt_add("SMASH IT", NULL, 1, 2);
            opt_add("LEAVE", NULL, 1, OP_LEAVE);
            break;
        case EVT_GHOUL:
            scene_reset("THE SLEEPING GHOUL", "AN ASH GHOUL SNORES ON A PILE OF COINS.", PIC_GHOUL);
            opt_add("SNEAK UP AND TAKE SOME", NULL, 1, 1);
            opt_add("ATTACK IT IN ITS SLEEP", NULL, 1, 2);
            opt_add("LEAVE", NULL, 1, OP_LEAVE);
            break;
        default:
            scene_reset("THE CANDLE CIRCLE", "THIRTEEN CANDLES BURN IN A RING. ONE IS UNLIT.", PIC_CANDLES);
            opt_add("LIGHT THE LAST CANDLE", NULL, 1, 1);
            opt_add("PRY UP THE WAX FOR COINS", NULL, 1, 2);
            opt_add("LEAVE", NULL, 1, OP_LEAVE);
            break;
        }
        break;
    default: return;
    }
    (void)t;
    state = S_SCENE;
}

static void merchant_build(void)
{
    int keep = sc.sel;
    sc.nopt = 0;
    snprintf(sc.text, sizeof(sc.text), "A HOODED MERCHANT SPREADS HIS WARES ON A TABLE OF BONES. \"COIN FIRST.\"");
    char l[40], d[96];
    if (run.shop_skill >= 0 && !run.shop_sold[0]) {
        snprintf(l, sizeof(l), "%s (%s)  %d", SKILLS[run.shop_skill].name, short_name(run.cls[run.shop_hero]), shop_price(&run, 0));
        snprintf(d, sizeof(d), "%s", SKILLS[run.shop_skill].desc);
        opt_add(l, d, run.gold >= shop_price(&run, 0), 1);
    } else opt_add("SOLD", NULL, 0, 1);
    if (run.shop_relic >= 0 && !run.shop_sold[1] && !run.relic[run.shop_relic]) {
        snprintf(l, sizeof(l), "%s  %d", RELICS[run.shop_relic].name, shop_price(&run, 1));
        snprintf(d, sizeof(d), "%s", RELICS[run.shop_relic].desc);
        opt_add(l, d, run.gold >= shop_price(&run, 1), 2);
    } else opt_add("SOLD", NULL, 0, 2);
    if (run.shop_relic2 >= 0) {
        if (!run.shop_sold[3] && !run.relic[run.shop_relic2]) {
            snprintf(l, sizeof(l), "%s  %d", RELICS[run.shop_relic2].name, shop_price(&run, 3));
            snprintf(d, sizeof(d), "%s", RELICS[run.shop_relic2].desc);
            opt_add(l, d, run.gold >= shop_price(&run, 3), 4);
        } else opt_add("SOLD", NULL, 0, 4);
    }
    if (!run.shop_sold[2]) { snprintf(l, sizeof(l), "HEALING DRAUGHT  %d", shop_price(&run, 2)); opt_add(l, "EVERY HERO HEALS 30%", run.gold >= shop_price(&run, 2), 3); }
    else opt_add("SOLD", NULL, 0, 3);
    opt_add("LEAVE", NULL, 1, OP_LEAVE);
    sc.sel = keep < sc.nopt ? keep : 0;
}

static void scene_choose(int id)
{
    Room *m = &run.rooms[run.cur];
    char t[200];
    if (id == OP_LEAVE) { sfx(SFX_BACK); save_now(); go(S_MAP); return; }
    if (id == OP_DONE) { sfx(SFX_CONFIRM); if (m->type != RT_MERCHANT) clear_room(); save_now(); go(S_MAP); return; }
    if (id == OP_BACK) { scene_open(); return; }
    switch (m->type) {
    case RT_TREASURE:
        if (m->variant == 1) { m->variant = 0; save_now(); sfx(SFX_BITE); start_event_fight(M_MIMIC, "MIMIC!", "THE CHEST HAS TEETH", 0); }
        else { sfx(SFX_REWARD); clear_room(); open_rewards(RWK_CHEST, 0); }
        return;
    case RT_SECRET:
        run.gold += 40; sfx(SFX_REWARD); clear_room(); open_rewards(RWK_CHEST, 40);
        return;
    case RT_SHRINE: {
        int h = random_hero();
        switch (m->variant) {
        case SHR_BLOOD:
            for (int i = 0; i < 3; i++) { run.hero[i].maxhp += 5; run.hero[i].hp += 5; hurt_hero(&run, i, 8); }
            scene_result("THE ALTAR DRINKS. EVERY HERO FEELS STRONGER, AND WEAKER.");
            break;
        case SHR_EMBER:
            run.dmg_bonus++; run.dmg_taken++;
            scene_result("THE IDOL BURNS YOUR HANDS. YOU HIT HARDER NOW, AND SO DOES EVERYTHING ELSE.");
            break;
        case SHR_SAINT:
            heal_party(&run, 100); run.gold = 0;
            scene_result("A COLD CALM. EVERY WOUND CLOSES. YOUR PURSE FEELS LIGHT.");
            break;
        default: {
            int rel = random_free_relic(&run);
            if (rel >= 0) gain_relic(&run, rel); else run.gold += 50;
            Unit *u = &run.hero[h];
            u->maxhp -= u->maxhp / 4; if (u->hp > u->maxhp) u->hp = u->maxhp;
            snprintf(t, sizeof(t), "THE SKULL CRUNCHES. IT SPITS OUT %s. THE %s FEELS HOLLOW.", rel >= 0 ? RELICS[rel].name : "50 GOLD", CLASSES[u->type].name);
            scene_result(t);
            break; }
        }
        sfx(SFX_HOLY);
        return; }
    case RT_CAMPFIRE:
        if (id == 1) { heal_party(&run, 40); sfx(SFX_HEAL); scene_result("THE PARTY RESTS BY THE FIRE. WOUNDS CLOSE A LITTLE."); }
        else if (id == 2) {
            sc.nopt = 0; sc.sel = 0;
            snprintf(sc.text, sizeof(sc.text), "WHO SHARPENS A SKILL? A SHARPENED SKILL DEALS 2 MORE DAMAGE, OR HEALS 3 MORE.");
            for (int i = 0; i < 3; i++) opt_add(CLASSES[run.cls[i]].name, NULL, 1, 10 + i);
            opt_add("BACK", NULL, 1, OP_BACK);
            sfx(SFX_TICK);
        } else if (id >= 10 && id < 13) { sfx(SFX_CONFIRM); open_pick(PICK_UPGRADE, id - 10, -1, 0, AFTER_MAP); }
        return;
    case RT_MERCHANT:
        if (id == 1 && run.gold >= shop_price(&run, 0)) { run.gold -= shop_price(&run, 0); run.shop_sold[0] = 1; sfx(SFX_REWARD); open_pick(PICK_REPLACE, run.shop_hero, run.shop_skill, 0, AFTER_SCENE); return; }
        if (id == 2 && run.gold >= shop_price(&run, 1)) { run.gold -= shop_price(&run, 1); run.shop_sold[1] = 1; gain_relic(&run, run.shop_relic); sfx(SFX_REWARD); }
        if (id == 4 && run.gold >= shop_price(&run, 3)) { run.gold -= shop_price(&run, 3); run.shop_sold[3] = 1; gain_relic(&run, run.shop_relic2); sfx(SFX_REWARD); }
        if (id == 3 && run.gold >= shop_price(&run, 2)) { run.gold -= shop_price(&run, 2); run.shop_sold[2] = 1; heal_party(&run, 30); sfx(SFX_HEAL); }
        merchant_build(); save_now();
        return;
    case RT_EVENT: {
        int h = random_hero();
        const char *hn = CLASSES[run.cls[h]].name;
        switch (m->variant) {
        case EVT_WELL:
            if (id == 1) {
                run.gold -= 10;
                if (rnd(1, 100) <= 60) { heal_party(&run, 30); sfx(SFX_HOLY); scene_result("THE WATER GLOWS. THE WHISPERS BLESS YOU: EVERY HERO HEALS 30%."); }
                else { sfx(SFX_BACK); scene_result("THE WHISPERS LAUGH. THE COINS ARE GONE. NOTHING HAPPENS."); }
            } else {
                hurt_hero(&run, h, 6); run.gold += 35; sfx(SFX_HIT);
                snprintf(t, sizeof(t), "THE %s SCRAPES DOWN THE WALL AND BACK: -6 HEALTH, +35 GOLD.", hn); scene_result(t);
            }
            return;
        case EVT_ADVENTURER:
            if (id == 1) {
                hurt_hero(&run, h, 5);
                int rel = random_free_relic(&run);
                if (rel >= 0) gain_relic(&run, rel); else run.gold += 40;
                snprintf(t, sizeof(t), "THE %s STRAINS (-5 HEALTH). FREED, HE GIVES YOU %s.", hn, rel >= 0 ? RELICS[rel].name : "40 GOLD");
                sfx(SFX_REWARD); scene_result(t);
            } else {
                run.gold += 30; for (int i = 0; i < 3; i++) hurt_hero(&run, i, 3); sfx(SFX_DEATH);
                scene_result("+30 GOLD. HIS CURSES FOLLOW YOU DOWN THE HALL: EVERY HERO LOSES 3 HEALTH.");
            }
            return;
        case EVT_ORACLE:
            if (id == 1) {
                int who = -1, s = -1;
                for (int k = 0; k < 6 && s < 0; k++) { who = random_hero(); s = random_new_skill(&run, who); }
                run.gold -= 25;
                if (s < 0) { run.gold += 25; scene_result("THE SKULL HAS NOTHING LEFT TO TEACH YOU. IT RETURNS YOUR COINS."); return; }
                sfx(SFX_HOLY);
                clear_room();
                open_pick(PICK_REPLACE, who, s, 0, AFTER_MAP);
            } else {
                run.gold += 15; hurt_hero(&run, h, 4); sfx(SFX_DEATH);
                snprintf(t, sizeof(t), "BONE SHARDS FLY. +15 GOLD FROM ITS TEETH, -4 HEALTH FOR THE %s.", hn); scene_result(t);
            }
            return;
        case EVT_GHOUL:
            if (id == 1) {
                if (rnd(1, 100) <= 55) { run.gold += 40; sfx(SFX_REWARD); scene_result("NOT A SOUND. YOU SLIP AWAY WITH 40 GOLD."); }
                else { save_now(); sfx(SFX_BOSS); start_event_fight(M_GHOUL, "IT WAKES", "THE GHOUL IS HUNGRY", 40); }
            } else { run.next_ward = 1; save_now(); start_event_fight(M_GHOUL, "AMBUSH", "STRIKE WHILE IT SLEEPS", 40); }
            return;
        default:
            if (id == 1) { run.next_ward = 1; sfx(SFX_WARD); scene_result("THE FLAMES BOW TO YOU. YOUR HEROES WILL START THE NEXT FIGHT WITH A WARD."); }
            else { run.gold += 20; hurt_hero(&run, h, 4); sfx(SFX_FIRE); snprintf(t, sizeof(t), "+20 GOLD. HOT WAX SPILLS ON THE %s: -4 HEALTH.", hn); scene_result(t); }
            return;
        }
    }
    }
}

static void draw_pic(int pic, float x, float by)
{
    g_tf_reset();
    float f = sinf(T * 9) * 2;
    switch (pic) {
    case PIC_CHEST: case PIC_VAULT: {
        if (pic == PIC_VAULT) for (int k = 0; k < 14; k++) { float cx = x - 50 + (k * 37 % 100), cy = by - 2 - (k % 3) * 2; g_ellipse(cx, cy, 4, 2, BONE, 0.9f); g_glow(cx, cy, 6, acc, 0.25f); }
        float b[] = { x - 30, by, x + 30, by, x + 30, by - 30, x - 30, by - 30 };
        g_poly(b, 4, BONE, 1);
        g_arc(x, by - 30, 30, 16, 180, 360, 0, BONE, 0);
        float lid[] = { x - 30, by - 30, x + 30, by - 30, x + 26, by - 42, x + 14, by - 47, x - 14, by - 47, x - 26, by - 42 };
        g_poly(lid, 6, BONE, 1);
        g_line(x - 30, by - 30, x + 30, by - 30, 1.4f, INK, 1);
        g_line(x - 18, by, x - 18, by - 46, 2, INK, 0.8f);
        g_line(x + 18, by, x + 18, by - 46, 2, INK, 0.8f);
        g_rect((int)x - 4, (int)by - 34, 8, 9, INK, 1);
        g_glow(x, by - 30, 8, acc, 0.9f);
        g_glow(x, by - 25, 50, acc, 0.12f);
        break; }
    case PIC_SHRINE: {
        float p[] = { x - 12, by, x + 12, by, x + 9, by - 60, x - 9, by - 60 };
        g_poly(p, 4, BONE, 1);
        g_line(x - 16, by - 60, x + 16, by - 60, 3, BONE, 1);
        g_disc(x, by - 74, 11, BONE, 1);
        g_disc(x - 4, by - 75, 2.5f, INK, 1); g_disc(x + 4, by - 75, 2.5f, INK, 1);
        g_glow(x - 4, by - 75, 4, acc, 1); g_glow(x + 4, by - 75, 4, acc, 1);
        g_glow(x, by - 74, 50, acc, 0.22f);
        for (int s = -1; s <= 1; s += 2) {
            float cx = x + s * 34;
            g_rect((int)cx - 3, (int)by - 22, 6, 22, BONE, 1);
            float fl[] = { cx - 2.5f, by - 23, cx + 2.5f, by - 23, cx + f * 0.4f, by - 32 };
            g_poly(fl, 3, acc, 1);
            g_glow(cx, by - 26, 14, acc, 0.5f);
        }
        break; }
    case PIC_FIRE: {
        g_line(x - 26, by - 2, x + 26, by - 10, 5, BONE, 1);
        g_line(x - 26, by - 10, x + 26, by - 2, 5, BONE, 1);
        float fl[] = { x - 16, by - 10, x + 16, by - 10, x + 12, by - 30, x + 2 + f, by - 52, x - 8, by - 30 };
        g_poly(fl, 5, acc, 1);
        float in[] = { x - 7, by - 10, x + 7, by - 10, x + 1 - f * 0.5f, by - 30 };
        g_poly(in, 3, WARM, 1);
        g_glow(x, by - 24, 70, acc, 0.35f);
        if (frand() < 0.3f) spawn(P_EMBER, x + (frand() - .5f) * 16, by - 40, (frand() - .5f) * 10, -20 - frand() * 20, 1.5f, 1, acc);
        break; }
    case PIC_MERCHANT: {
        float tb[] = { x - 44, by - 26, x + 10, by - 26, x + 10, by - 30, x - 44, by - 30 };
        g_poly(tb, 4, BONE, 1);
        g_line(x - 40, by, x - 38, by - 26, 2, BONE, 1); g_line(x + 6, by, x + 4, by - 26, 2, BONE, 1);
        g_disc(x - 32, by - 34, 4, acc, 1); g_ring(x - 20, by - 35, 4, 5, 1.2f, BONE, 1); g_rect((int)x - 10, (int)by - 40, 6, 10, BONE, 1);
        float body[] = { x + 6, by, x + 40, by, x + 34, by - 46, x + 26, by - 78, x + 16, by - 82, x + 10, by - 50 };
        g_poly(body, 6, BONE, 1);
        g_ellipse(x + 20, by - 62, 5, 7, INK, 1);
        g_glow(x + 18, by - 63, 2.2f, acc, 1); g_glow(x + 22, by - 63, 2.2f, acc, 1);
        g_line(x + 36, by - 44, x + 48, by - 60, 2, BONE, 1);
        g_ring(x + 48, by - 66, 4, 5, 1.2f, BONE, 1);
        g_glow(x + 48, by - 66, 26, WARM, 0.4f); g_glow(x + 48, by - 66, 4, WARM, 1);
        break; }
    case PIC_WELL: {
        float body[] = { x - 30, by, x + 30, by, x + 30, by - 26, x - 30, by - 26 };
        g_poly(body, 4, BONE, 1);
        for (int k = 0; k < 3; k++) g_line(x - 30, by - 8 - k * 8.f, x + 30, by - 8 - k * 8.f, 1, INK, 0.6f);
        g_ellipse(x, by - 26, 30, 8, BONE, 1);
        g_ellipse(x, by - 26, 24, 5, INK, 1);
        g_glow(x, by - 26, 18, acc, 0.3f + 0.15f * sinf(T * 2));
        g_line(x - 26, by - 26, x - 26, by - 70, 2.4f, BONE, 1); g_line(x + 26, by - 26, x + 26, by - 70, 2.4f, BONE, 1);
        g_line(x - 30, by - 70, x + 30, by - 70, 2.4f, BONE, 1);
        g_line(x, by - 70, x, by - 40, 1, BONE, 0.7f);
        break; }
    case PIC_RUBBLE: {
        g_disc(x - 18, by - 12, 7, BONE, 1); g_line(x - 23, by - 13, x - 13, by - 13, 2, INK, 1);
        g_line(x - 26, by - 8, x - 44, by - 20, 3, BONE, 1);
        static const float R[] = { -10, 0, 20, 0, 18, -16, -6, -22, 12, 0, 40, 0, 36, -20, 18, -26, 0, -14, 26, -14, 24, -34, 6, -38 };
        for (int k = 0; k < 3; k++) { float p[8]; for (int q = 0; q < 4; q++) { p[q * 2] = x + R[k * 8 + q * 2]; p[q * 2 + 1] = by + R[k * 8 + q * 2 + 1]; } g_poly(p, 4, BONE, 1); g_outline(p, 4, 1, INK, 0.6f); }
        break; }
    case PIC_ORACLE: {
        float p[] = { x - 14, by, x + 14, by, x + 10, by - 40, x - 10, by - 40 };
        g_poly(p, 4, BONE, 1);
        g_line(x - 16, by - 40, x + 16, by - 40, 3, BONE, 1);
        g_disc(x, by - 56, 14, BONE, 1);
        float j[] = { x - 8, by - 46, x + 8, by - 46, x + 6, by - 40, x - 6, by - 40 };
        g_poly(j, 4, BONE, 1);
        g_disc(x - 5, by - 57, 3.5f, INK, 1); g_disc(x + 5, by - 57, 3.5f, INK, 1);
        g_glow(x - 5, by - 57, 5, acc, 0.8f + 0.2f * sinf(T * 3)); g_glow(x + 5, by - 57, 5, acc, 0.8f + 0.2f * sinf(T * 3));
        for (int k = 0; k < 4; k++) g_line(x - 6 + k * 4.f, by - 45, x - 6 + k * 4.f, by - 42, 1, INK, 1);
        break; }
    case PIC_GHOUL:
        for (int k = 0; k < 16; k++) { float cx = x - 40 + (k * 29 % 80), cy = by - (k % 4) * 3; g_ellipse(cx, cy, 5, 2.5f, BONE, 0.9f); g_glow(cx, cy, 6, acc, 0.2f); }
        art_monster(M_GHOUL, x, by - 6, 0, 0, 1);
        g_text("Z", (int)(x - 30 + sinf(T) * 3), (int)(by - 100 - fmodf(T * 6, 10)), 2, BONE, 0.7f);
        break;
    case PIC_CANDLES:
        for (int k = 0; k < 13; k++) {
            float an = k / 13.f * 6.283f + 0.3f, cx = x + cosf(an) * 58, cy = by - 14 + sinf(an) * 14;
            g_rect((int)cx - 3, (int)cy - 18, 6, 18, BONE, 1);
            if (k != 4) { float fl[] = { cx - 3, cy - 19, cx + 3, cy - 19, cx + sinf(T * 9 + k) * 1.5f, cy - 28 }; g_poly(fl, 3, acc, 1); g_glow(cx, cy - 22, 14, acc, 0.4f); }
        }
        break;
    }
}

static void draw_scene(float dt)
{
    if (bg_kind != 0) { art_background(bgbuf, acc, 0); bg_kind = 0; }
    memcpy(fb, bgbuf, sizeof(bgbuf));
    art_torches(T, acc);
    for (int i = 0; i < 3; i++) {
        Unit *h = &run.hero[i];
        float x = 190.f - h->slot * 70.f;
        art_hero(h->type, x, 262, T + i * 0.7f, 0, 1);
        char s[8]; snprintf(s, sizeof(s), "%d", h->hp);
        g_text_c(s, (int)x, 272, 2, h->hp * 3 < h->maxhp ? acc : BONE, 1);
    }
    draw_pic(sc.pic, 390, 262);
    draw_parts(dt);
    /* the words */
    g_rect(0, 0, SW, 132, INK, 0.75f);
    g_text(sc.title, 8, 8, 2, acc, 1);
    char s[32]; snprintf(s, sizeof(s), "GOLD %d", run.gold);
    g_text_r(s, SW - 8, 8, 2, BONE, 1);
    char txt[320];
    if (sc.nopt && sc.opt[sc.sel].detail[0]) snprintf(txt, sizeof(txt), "%s", sc.opt[sc.sel].detail);
    else snprintf(txt, sizeof(txt), "%s", sc.text);
    wrap_text(txt, 8, 34, 41, 2, BONE, 1, 18);
    g_rect(0, 294, SW, 1, col(120, 114, 100), 1);
    int step = sc.nopt > 4 ? 16 : 18;
    for (int i = 0; i < sc.nopt; i++) {
        int y = 300 + i * step;
        Opt *o = &sc.opt[i];
        if (i == sc.sel) { g_rect(0, y - 2, SW, 17, acc, 0.12f); tri_marker(12, y + 10, acc, 1); }
        g_text(o->label, 26, y, 2, !o->enabled ? DIMBONE : i == sc.sel ? BONE : MID, 1);
    }
}

/* ------------------------------------------------------------------ */
/* rewards and choosing skills                                         */
/* ------------------------------------------------------------------ */
static void reward_texts(const Reward *w, const char **kind, char *name, int nn, char *desc, int nd)
{
    switch (w->type) {
    case RW_SKILL:
        *kind = "NEW SKILL";
        snprintf(name, nn, "%s", SKILLS[w->skill].name);
        snprintf(desc, nd, "FOR THE %s: %s", CLASSES[run.cls[w->hero]].name, SKILLS[w->skill].desc);
        break;
    case RW_RELIC:
        *kind = "RELIC";
        snprintf(name, nn, "%s", RELICS[w->relic].name);
        snprintf(desc, nd, "%s", RELICS[w->relic].desc);
        break;
    case RW_GOLD:
        *kind = "GOLD";
        snprintf(name, nn, "%d GOLD", w->amount);
        snprintf(desc, nd, "SPEND IT AT THE MERCHANT, OR ON STRANGER THINGS");
        break;
    default:
        *kind = "CAMPFIRE";
        snprintf(name, nn, "REST");
        snprintf(desc, nd, "EVERY HERO HEALS 40%% OF THEIR HEALTH");
        break;
    }
}

static void draw_reward(float dt)
{
    draw_stage(dt, 0);
    g_rect(0, 0, SW, SH, INK, 0.72f);
    char head[48];
    if (reward_gold_note > 0) snprintf(head, sizeof(head), "+%d GOLD - CHOOSE A REWARD", reward_gold_note);
    else snprintf(head, sizeof(head), "CHOOSE A REWARD");
    g_text_c(head, SW / 2, 8, 2, acc, 1);
    for (int i = 0; i < 3; i++) {
        int x = 8 + i * 168, y = 30, w = 160, h = 236;
        int sel = i == rw_sel;
        g_rect(x, y, w, h, INK, 0.85f);
        if (sel) g_rect(x, y, w, h, acc, 0.08f);
        g_frame(x, y, w, h, sel ? BONE : col(90, 86, 76), 1);
        if (sel) g_frame(x + 1, y + 1, w - 2, h - 2, BONE, 0.5f);
        const char *kind; char name[32], desc[128];
        reward_texts(&rw[i], &kind, name, sizeof(name), desc, sizeof(desc));
        g_text_c(kind, x + w / 2, y + 10, 2, acc, 1);
        float cx = x + w / 2.f, cy = y + 62.f;
        if (rw[i].type == RW_SKILL) art_hero(run.cls[rw[i].hero], cx, cy + 28, T, 0, 0.55f);
        else if (rw[i].type == RW_RELIC) { g_glow(cx, cy, 30, acc, 0.35f); g_disc(cx, cy, 9, BONE, 1); g_disc(cx, cy, 4, acc, 1); g_ring(cx, cy, 14, 14, 1.2f, BONE, 0.6f); }
        else if (rw[i].type == RW_GOLD) { for (int k = 0; k < 9; k++) { float gx = cx - 18 + (k * 13 % 36), gy = cy + 12 - (k / 3) * 6; g_ellipse(gx, gy, 6, 3, BONE, 1); g_glow(gx, gy, 8, acc, 0.25f); } }
        else { g_line(cx - 14, cy + 16, cx + 14, cy + 10, 3, BONE, 1); g_line(cx - 14, cy + 10, cx + 14, cy + 16, 3, BONE, 1);
               float f = sinf(T * 9) * 2; float flp[] = { cx - 9, cy + 9, cx + 9, cy + 9, cx + 6, cy - 4, cx + f, cy - 18, cx - 6, cy - 4 }; g_poly(flp, 5, acc, 1); g_glow(cx, cy, 34, acc, 0.4f); }
        int ny = y + 98;
        if (g_text_w(name, 2) <= w - 12) { g_text_c(name, x + w / 2, ny, 2, BONE, 1); ny += 26; }
        else {
            char a1[32]; snprintf(a1, sizeof(a1), "%s", name);
            char *sp = strrchr(a1, ' ');
            if (sp) { *sp = 0; g_text_c(a1, x + w / 2, ny, 2, BONE, 1); g_text_c(sp + 1, x + w / 2, ny + 17, 2, BONE, 1); }
            ny += 43;
        }
        wrap_text(desc, x + 8, ny, 12, 2, MID, 1, 17);
    }
    char s[48];
    for (int i = 0; i < 3; i++) {
        Unit *h = &run.hero[i];
        hp_label(s, sizeof(s), h);
        int x = 8 + i * 168;
        g_text(s, x, 278, 2, h->hp * 2 < h->maxhp ? acc : BONE, 1);
        g_rect(x, 296, 156, 3, col(60, 56, 50), 1);
        g_rect(x, 296, 156 * h->hp / (h->maxhp ? h->maxhp : 1), 3, BONE, 1);
    }
    char rl[160] = "";
    for (int r = 0; r < NRELIC; r++) if (run.relic[r]) { if (rl[0]) strncat(rl, ", ", sizeof(rl) - strlen(rl) - 1); strncat(rl, RELICS[r].name, sizeof(rl) - strlen(rl) - 1); }
    if (rl[0]) wrap_text(rl, 8, 310, 41, 2, DIMBONE, 1, 16);
    g_text_c("LEFT/RIGHT: LOOK   A: TAKE", SW / 2, 362, 2, BONE, 0.8f);
}

static void skill_box_named(int k, int x, int y, int w, const Unit *u, int sel)
{
    skill_box(k, x, y, w, u, sel, 1);
    if (u->up[k]) g_text("+", x + 25 + g_text_w(SKILLS[u->skill[k]].name, 2) + 2, y + 6, 2, acc, 1);
}

static void draw_pick(float dt)
{
    if (bg_kind != 0) { art_background(bgbuf, acc, 0); bg_kind = 0; }
    memcpy(fb, bgbuf, sizeof(bgbuf));
    art_torches(T, acc);
    draw_parts(dt);
    g_rect(0, 0, SW, SH, INK, 0.7f);
    Unit *h = &run.hero[pick_hero];
    char t[64];
    if (pick_mode == PICK_REPLACE) {
        snprintf(t, sizeof(t), "TEACH %s TO THE %s", SKILLS[pick_skill].name, CLASSES[h->type].name);
        g_text_c(t, SW / 2, 20, 2, acc, 1);
        g_text_c(SKILLS[pick_skill].desc, SW / 2, 44, 2, BONE, 1);
        g_text_c("WHICH SKILL DOES IT REPLACE?", SW / 2, 236, 2, MID, 1);
    } else {
        snprintf(t, sizeof(t), "SHARPEN A SKILL: %s", CLASSES[h->type].name);
        g_text_c(t, SW / 2, 20, 2, acc, 1);
        g_text_c("+2 DAMAGE, OR +3 HEALING. ONCE PER SKILL.", SW / 2, 44, 2, BONE, 1);
        g_text_c("WHICH SKILL?", SW / 2, 236, 2, MID, 1);
    }
    art_hero(h->type, SW / 2, 200, T, 0, 1.1f);
    for (int k = 0; k < 4; k++) skill_box_named(k, 6 + k * 126, 262, 122, h, k == rep_sel);
    const char *d = SKILLS[h->skill[rep_sel]].desc;
    if (pick_mode == PICK_UPGRADE && h->up[rep_sel]) d = "ALREADY SHARPENED";
    else if (pick_mode == PICK_UPGRADE && SKILLS[h->skill[rep_sel]].dmax == 0 && SKILLS[h->skill[rep_sel]].heal == 0) d = "SHARPENING ONLY HELPS SKILLS THAT HIT OR HEAL";
    g_text_c(d, SW / 2, 306, 2, DIMBONE, 1);
    g_text_c(pick_mode == PICK_REPLACE ? (pick_from_reward ? "A: REPLACE   B: BACK" : "A: REPLACE   B: KEEP MY SKILLS") : "A: SHARPEN   B: BACK", SW / 2, 352, 2, BONE, 0.8f);
}

/* ------------------------------------------------------------------ */
/* the end of a run                                                    */
/* ------------------------------------------------------------------ */

static void draw_end(float dt)
{
    draw_stage(dt, 0);
    g_rect(0, 0, SW, SH, INK, 0.72f);
    if (end_won_flag) {
        g_text_c("THE BONE WYRM FALLS", SW / 2, 40, 3, acc, 1);
        g_text_c("THE EMBER CRYPT IS CLEAR", SW / 2, 74, 2, BONE, 1);
    } else if (end_abandoned) {
        g_text_c("YOU TURN BACK", SW / 2, 40, 3, acc, 1);
        g_text_c("HALF YOUR GOLD IS LOST ON THE WAY UP", SW / 2, 74, 2, BONE, 1);
    } else {
        g_text_c("YOUR PARTY HAS FALLEN", SW / 2, 40, 3, acc, 1);
        g_text_c("HALF THEIR GOLD MAKES IT HOME", SW / 2, 74, 2, BONE, 1);
    }
    char s[64];
    int y = 110;
    snprintf(s, sizeof(s), "ROOMS EXPLORED: %d OF %d", run.explored, run.nrooms); g_text_c(s, SW / 2, y, 2, MID, 1); y += 20;
    snprintf(s, sizeof(s), "ENEMIES DEFEATED: %d", run.kills); g_text_c(s, SW / 2, y, 2, MID, 1); y += 20;
    int nr = 0; for (int r = 0; r < NRELIC; r++) nr += run.relic[r];
    snprintf(s, sizeof(s), "RELICS FOUND: %d", nr); g_text_c(s, SW / 2, y, 2, MID, 1); y += 28;
    snprintf(s, sizeof(s), "GOLD BROUGHT HOME: %d", end_banked); g_text_c(s, SW / 2, y, 2, GOLDC, 1); y += 24;
    for (int c = NSTARTCLASS; c < NCLASS; c++)
        if (prof.unlocked[c] && !start_unlocked[c]) { snprintf(s, sizeof(s), "NEW HERO: THE %s", CLASSES[c].name); g_text_c(s, SW / 2, y, 2, GOLDC, 1); y += 20; }
    if (prof.danger > end_danger_before) { snprintf(s, sizeof(s), "THE CRYPT CHANGES: DANGER %d", prof.danger); g_text_c(s, SW / 2, y + 6, 2, acc, 1); y += 20; g_text_c("TOUGHER MONSTERS, RICHER TREASURE", SW / 2, y + 6, 2, MID, 1); }
    else if (end_danger_before > 0 && prof.danger == 0) g_text_c("THE CRYPT SETTLES", SW / 2, y + 6, 2, MID, 1);
    g_text_c("A: RETURN TO LANTERN HILL", SW / 2, 350, 2, BONE, 0.6f + 0.4f * sinf(T * 3));
}

static void on_battle_won(void)
{
    battle_finish(&run);
    if (run.b.hero_hits == 0) run.unlock_mask |= 1 << CL_BARD;
    if (in_boss_fight()) { run.unlock_mask |= 1 << CL_RANGER; finish_run(1, 0); return; }
    int g = fight_gold(&run) + event_fight_bonus;
    event_fight_bonus = 0;
    run.gold += g;
    int kind = run.rooms[run.cur].type == RT_ELITE && !run.override_on ? RWK_ELITE : RWK_FIGHT;
    if (run.rooms[run.cur].type == RT_TREASURE) kind = RWK_CHEST;   /* the mimic guarded the real loot */
    clear_room();
    save_now();
    open_rewards(kind, g);
}

static void on_battle_lost(void)
{
    finish_run(0, 0);
}

/* ------------------------------------------------------------------ */
/* menus                                                               */
/* ------------------------------------------------------------------ */
static void draw_pause(void)
{
    const char *OPT[4] = { "CONTINUE", "SOUND", state == S_TOWN ? "TITLE SCREEN" : "ABANDON RUN", state == S_TOWN ? "QUIT GAME" : "SAVE AND QUIT" };
    g_rect(0, 0, SW, SH, INK, 0.7f);
    g_rect(126, 90, 260, 180, INK, 0.95f);
    g_frame(126, 90, 260, 180, BONE, 1);
    g_text_c("PAUSED", SW / 2, 104, 3, acc, 1);
    for (int i = 0; i < 4; i++) {
        char s[32];
        if (i == 1) snprintf(s, sizeof(s), "SOUND: %s", audio_on ? "ON" : "OFF"); else snprintf(s, sizeof(s), "%s", OPT[i]);
        int y = 146 + i * 28;
        if (i == pause_sel) { g_rect(146, y - 5, 220, 24, acc, 0.15f); tri_marker(152, y + 9, acc, 1); }
        g_text_c(s, SW / 2, y, 2, i == pause_sel ? BONE : MID, 1);
    }
}

static void draw_help(void)
{
    static const char *L[] = {
        "ON THE MAP",
        "D-PAD     WALK TO THE NEXT ROOM",
        "X         SEARCH THE WALLS (ONCE)",
        "A         GO BACK INTO A ROOM",
        "IN A FIGHT",
        "A B X Y   USE THAT SKILL",
        "D-PAD     CHOOSE A TARGET, A CONFIRMS",
        "L1 / R1   INSPECT ANYONE",
        "",
        "START     PAUSE  -  SELECT+START QUIT",
        "IN TOWN: LEFT/RIGHT WALK, A ENTER",
    };
    g_rect(0, 0, SW, SH, INK, 0.88f);
    g_text_c("CONTROLS", SW / 2, 22, 3, acc, 1);
    for (int i = 0; i < (int)(sizeof(L) / sizeof(L[0])); i++) {
        int head = i == 0 || i == 4;
        g_text(L[i], head ? 40 : 52, 62 + i * 25, 2, head ? acc : BONE, 1);
    }
}

/* ------------------------------------------------------------------ */
/* moving on the map                                                   */
/* ------------------------------------------------------------------ */
static void trigger_room(void)
{
    Room *m = &run.rooms[run.cur];
    if (m->type == RT_MERCHANT) { scene_open(); return; }
    if (m->cleared) return;
    switch (m->type) {
    case RT_FIGHT: start_fight("", ""); {
            static const char *SUB[4] = { "SOMETHING STIRS", "BONES RATTLE IN THE DARK", "EYES IN THE SHADOWS", "THE AIR GOES COLD" };
            snprintf(intro_title, sizeof(intro_title), "AMBUSH");
            snprintf(intro_sub, sizeof(intro_sub), "%s", SUB[rnd(0, 3)]);
        } break;
    case RT_ELITE: start_fight("THE KILN", "AN ELITE BLOCKS THE WAY"); break;
    case RT_BOSS: start_fight("THE LAIR", "THE BONE WYRM AWAKENS"); break;
    default: scene_open(); break;
    }
}

static void map_update(float dt)
{
    if (moving_to < 0) return;
    move_t += dt;
    if (move_t >= 0.22f) {
        room_enter(&run, moving_to);
        moving_to = -1;
        save_now();
        trigger_room();
    }
}

static void map_press(int b)
{
    if (moving_to >= 0) return;
    int dir = b == B_UP ? 0 : b == B_DOWN ? 1 : b == B_LEFT ? 2 : b == B_RIGHT ? 3 : -1;
    if (dir >= 0) {
        int n = room_neighbour(&run, run.cur, dir);
        if (n < 0) { sfx(SFX_BACK); return; }
        moving_to = n; move_t = 0; sfx(SFX_STEP);
        return;
    }
    if (b == B_X) {
        int r = room_search(&run);
        if (r < 0) { say("YOU'VE ALREADY SEARCHED HERE"); sfx(SFX_BACK); }
        else if (r == 1) {
            say("A LOOSE STONE... A HIDDEN PASSAGE!"); sfx(SFX_HOLY);
            room_enter(&run, run.cur);   /* reveal the new doorway */
            save_now();
        } else if (rnd(1, 100) <= 30) { int g = rnd(3, 8); run.gold += g; char t[48]; snprintf(t, sizeof(t), "JUST DUST... AND %d GOLD", g); say(t); sfx(SFX_REWARD); save_now(); }
        else { say("NOTHING BUT DUST AND BONES"); sfx(SFX_TICK); save_now(); }
        return;
    }
    if (b == B_A) {
        Room *m = &run.rooms[run.cur];
        if (m->type == RT_MERCHANT || (!m->cleared && !room_is_fight(m->type) && m->type != RT_START)) { sfx(SFX_CONFIRM); trigger_room(); }
    }
}

/* ------------------------------------------------------------------ */
/* public                                                              */
/* ------------------------------------------------------------------ */
void ui_init(unsigned seed)
{
    static int drawn;
    if (!drawn) { heroes_init(); drawn = 1; }
    srand(seed);
    rng_seed(seed * 2654435761u + 1);
    state = S_TITLE; fade = 1; fade_to = 0;
    static Run probe;
    has_save = run_load(&probe, SAVE_FILE);
    if (!profile_load(&prof, PROFILE_FILE)) { profile_default(&prof); profile_store(); }
    title_sel = 0;
}

int ui_quit_requested(void) { return quit_req; }

static void pause_press(int b)
{
    if (b == B_UP) { pause_sel = (pause_sel + 3) % 4; sfx(SFX_TICK); }
    else if (b == B_DOWN) { pause_sel = (pause_sel + 1) % 4; sfx(SFX_TICK); }
    else if (b == B_B || b == B_START) { paused = 0; sfx(SFX_BACK); }
    else if (b == B_A) {
        if (pause_sel == 0) paused = 0;
        else if (pause_sel == 1) { audio_on = !audio_on; sfx(SFX_CONFIRM); }
        else if (pause_sel == 2) { paused = 0; if (state == S_TOWN) go(S_TITLE); else finish_run(0, 1); }
        else quit_req = 1;
    }
}

static void begin_new_run(void)
{
    run_new(&run, picked);
    run_apply_profile(&run, &prof);
    for (int c = 0; c < NCLASS; c++) start_unlocked[c] = prof.unlocked[c];
    prof.runs++; profile_store();
    save_now();
    moving_to = -1;
    go(S_MAP);
}

static void continue_run(void)
{
    if (!run_load(&run, SAVE_FILE)) { has_save = 0; say("THE SAVE COULDN'T BE READ"); return; }
    for (int c = 0; c < NCLASS; c++) start_unlocked[c] = prof.unlocked[c];
    moving_to = -1;
    go(S_MAP);
    pending_trigger = 1;
}

void ui_press(int b)
{
    if (b < 0 || b >= B_COUNT || held[b]) return;
    held[b] = 1;
    if (held[B_SELECT] && held[B_START]) { quit_req = 1; return; }
    if (b == B_SELECT) { sel_hold = 0; sel_combo = 0; return; }
    if (held[B_SELECT]) sel_combo = 1;
    if (help_on) return;
    if (pending_state >= 0) return;
    if (paused) { pause_press(b); return; }
    if (b == B_START && state != S_TITLE && !(state == S_PARTY && npicked == 3) && state != S_END && state != S_PARTY) { paused = 1; pause_sel = 0; sfx(SFX_TICK); return; }
    switch (state) {
    case S_TITLE:
        if (has_save && (b == B_UP || b == B_DOWN)) { title_sel ^= 1; sfx(SFX_TICK); }
        else if (b == B_A || b == B_START) {
            sfx(SFX_CONFIRM);
            if (has_save && title_sel == 0) continue_run();
            else { town_sel = 5; barracks_on = 0; go(S_TOWN); }
        }
        break;
    case S_PARTY: {
        int L[NCLASS], n = avail_list(L);
        if (b == B_LEFT) { ps_cursor = (ps_cursor + n - 1) % n; sfx(SFX_TICK); }
        else if (b == B_RIGHT) { ps_cursor = (ps_cursor + 1) % n; sfx(SFX_TICK); }
        else if ((b == B_A || b == B_START) && npicked == 3) { sfx(SFX_CONFIRM); begin_new_run(); }
        else if (b == B_A) {
            int p = is_picked(L[ps_cursor]);
            if (p) { for (int i = p - 1; i < npicked - 1; i++) picked[i] = picked[i + 1]; npicked--; sfx(SFX_BACK); }
            else if (npicked < 3) { picked[npicked++] = L[ps_cursor]; sfx(SFX_CONFIRM); }
        }
        else if (b == B_B && npicked > 0) { npicked--; sfx(SFX_BACK); }
        else if (b == B_B) go(S_TOWN);
        break; }
    case S_TOWN: town_press(b); break;
    case S_MAP: map_press(b); break;
    case S_BATTLE: battle_press(b); break;
    case S_SCENE:
        if (b == B_UP) { sc.sel = (sc.sel + sc.nopt - 1) % sc.nopt; sfx(SFX_TICK); }
        else if (b == B_DOWN) { sc.sel = (sc.sel + 1) % sc.nopt; sfx(SFX_TICK); }
        else if (b == B_A) { if (sc.opt[sc.sel].enabled) scene_choose(sc.opt[sc.sel].id); else sfx(SFX_BACK); }
        else if (b == B_B) {
            for (int i = 0; i < sc.nopt; i++) if (sc.opt[i].id == OP_LEAVE || sc.opt[i].id == OP_BACK) { scene_choose(sc.opt[i].id); return; }
        }
        break;
    case S_REWARD:
        if (b == B_LEFT) { rw_sel = (rw_sel + 2) % 3; sfx(SFX_TICK); }
        else if (b == B_RIGHT) { rw_sel = (rw_sel + 1) % 3; sfx(SFX_TICK); }
        else if (b == B_A) {
            if (rw[rw_sel].type == RW_SKILL) { sfx(SFX_CONFIRM); open_pick(PICK_REPLACE, rw[rw_sel].hero, rw[rw_sel].skill, 1, AFTER_MAP); }
            else { reward_take(&run, &rw[rw_sel], -1); sfx(SFX_REWARD); save_now(); go(S_MAP); }
        }
        break;
    case S_PICK:
        if (b == B_LEFT) { rep_sel = (rep_sel + 3) % 4; sfx(SFX_TICK); }
        else if (b == B_RIGHT) { rep_sel = (rep_sel + 1) % 4; sfx(SFX_TICK); }
        else if (b == B_B) {
            sfx(SFX_BACK);
            if (pick_mode == PICK_REPLACE && pick_from_reward) state = S_REWARD;
            else if (pick_mode == PICK_UPGRADE) { scene_open(); scene_choose(2); }
            else { save_now(); if (after_pick == AFTER_SCENE) { scene_open(); } else go(S_MAP); }
        }
        else if (b == B_A) {
            Unit *h = &run.hero[pick_hero];
            if (pick_mode == PICK_UPGRADE) {
                const Skill *sk = &SKILLS[h->skill[rep_sel]];
                if (h->up[rep_sel] || (sk->dmax == 0 && sk->heal == 0)) { sfx(SFX_BACK); return; }
                upgrade_skill(&run, pick_hero, rep_sel);
                clear_room();
            } else {
                h->skill[rep_sel] = pick_skill; h->up[rep_sel] = 0;
            }
            sfx(SFX_REWARD); save_now();
            if (after_pick == AFTER_SCENE) scene_open(); else go(S_MAP);
        }
        break;
    case S_END:
        if (b == B_A) { town_sel = 5; barracks_on = 0; go(S_TOWN); }
        break;
    }
}

void ui_release(int b)
{
    if (b < 0 || b >= B_COUNT || !held[b]) return;
    held[b] = 0;
    if (b == B_SELECT) { sel_hold = -1; help_on = 0; }
}

void ui_update(float dt)
{
    if (dt > 0.1f) dt = 0.1f;
    T += dt;
    if (sel_hold >= 0 && held[B_SELECT]) { sel_hold += dt; if (sel_hold > 0.6f && !sel_combo) help_on = 1; }
    if (fade_to > fade) {
        fade = fminf(fade_to, fade + dt * 4);
        if (fade >= 1 && pending_state >= 0) {
            state = pending_state; pending_state = -1; fade_to = 0;
            if (state == S_BATTLE) start_room();
            if (state == S_MAP && pending_trigger) { pending_trigger = 0; trigger_room(); }
            st_t = 0;
        }
    } else if (fade_to < fade) fade = fmaxf(fade_to, fade - dt * 3);
    if (shake > 0) shake = fmaxf(0, shake - dt * 1.6f);
    if (msg_t > 0 && state != S_BATTLE) msg_t -= dt;
    if (banner_t > 0) banner_t -= dt;
    if (state == S_MAP || state == S_BATTLE || state == S_REWARD || state == S_SCENE || state == S_PICK) sync_unlocks();
    if (paused || help_on) return;
    if (state == S_BATTLE && pending_state < 0) battle_update(dt);
    if (state == S_MAP) map_update(dt);
}

void ui_draw(uint32_t *frame)
{
    static float last_T = 0;
    float dt = T - last_T; last_T = T;
    if (dt < 0 || dt > 0.1f) dt = 0.033f;
    if (paused || help_on) dt = 0;
    g_target(frame);
    g_tf_reset(); g_alpha = 1;
    switch (state) {
    case S_TITLE: draw_title(dt); break;
    case S_PARTY: draw_party(dt); break;
    case S_MAP: draw_map(dt); break;
    case S_BATTLE: draw_battle(dt); break;
    case S_REWARD: draw_reward(dt); break;
    case S_PICK: draw_pick(dt); break;
    case S_SCENE: draw_scene(dt); break;
    case S_END: draw_end(dt); break;
    case S_TOWN: draw_town(dt); break;
    }
    draw_banner();
    if (paused) draw_pause();
    if (help_on) draw_help();
    if (fade > 0) g_rect(0, 0, SW, SH, INK, fade);
}

/* ------------------------------------------------------------------ */
/* for screenshots and tests                                           */
/* ------------------------------------------------------------------ */
static void instant(int s)
{
    state = s; fade = 0; fade_to = 0; pending_state = -1;
    if (s == S_BATTLE) start_room();
}

void ui_debug_start(const int cls[3], int which)
{
    run_new(&run, cls);
    int want = which == 0 ? RT_FIGHT : which == 1 ? RT_ELITE : which == 2 ? RT_BOSS : RT_FIGHT;
    for (int i = 0; i < run.nrooms; i++) if (run.rooms[i].type == want) { run.cur = i; break; }
    if (which == 3) { int best = -1; for (int i = 0; i < run.nrooms; i++) if (run.rooms[i].type == RT_FIGHT && (best < 0 || run.rooms[i].dist > run.rooms[best].dist)) best = i; run.cur = best; }
    snprintf(intro_title, sizeof(intro_title), "AMBUSH"); snprintf(intro_sub, sizeof(intro_sub), "SOMETHING STIRS");
    instant(S_BATTLE);
}

void ui_debug_state(int which)
{
    switch (which) {
    case 0: instant(S_TITLE); break;
    case 1: instant(S_PARTY); npicked = 2; picked[0] = 0; picked[1] = 1; ps_cursor = 3; break;
    case 2: rewards_roll(&run, rw, RWK_FIGHT); rw_sel = 0; reward_gold_note = 14; instant(S_REWARD); break;
    case 3: end_won_flag = 0; instant(S_END); break;
    case 4: paused = 1; break;
    case 5: help_on = 1; break;
    case 6: paused = 0; help_on = 0; break;
    case 8: instant(S_TOWN); break;
    case 9: instant(S_TOWN); barracks_on = 1; bar_sel = 1; break;
    case 10: instant(S_PARTY); npicked = 2; picked[0] = 0; picked[1] = 4; ps_cursor = 2; break;
    case 7: /* the map, partly explored */
        for (int i = 0; i < run.nrooms; i++) if (run.rooms[i].dist <= 2 && run.rooms[i].type != RT_SECRET) { room_enter(&run, i); if (room_is_fight(run.rooms[i].type)) run.rooms[i].cleared = 1; }
        room_enter(&run, 0); run.gold = 47;
        instant(S_MAP); break;
    }
}

void ui_debug_scene(int type, int variant)
{
    for (int i = 0; i < run.nrooms; i++) if (run.rooms[i].type == type) { run.cur = i; break; }
    run.rooms[run.cur].type = type; run.rooms[run.cur].variant = variant; run.rooms[run.cur].cleared = 0;
    if (run.gold < 50) run.gold = 50;
    fade = 0; fade_to = 0; pending_state = -1;
    scene_open();
}

void ui_debug_profile(int gold, int all)
{
    profile_default(&prof);
    prof.gold = gold;
    if (all) { for (int c = 0; c < NCLASS; c++) prof.unlocked[c] = 1; prof.hired[CL_RANGER] = prof.hired[CL_BARD] = prof.hired[CL_BONEWRIGHT] = 1; prof.up[UP_FORGE] = 1; prof.up[UP_CARTO] = 2; prof.danger = 1; }
}

void ui_debug_info(int *st, int *room, int *bstate) { *st = state; *room = run.explored; *bstate = bst; }
