/* Plays thousands of runs with a simple-minded player to check balance. */
#include "../game.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int ai_pick(Run *r, int a, int *target)
{
    Battle *b = &r->b;
    Unit *u = &b->u[a];
    int best = -1, bt = -1; float bscore = -1;
    for (int k = 0; k < 4; k++) {
        if (!skill_ready(u, k)) continue;
        int s = u->skill[k];
        const Skill *sk = &SKILLS[s];
        int T[4], n = skill_targets(r, a, s, T);
        if (!n) continue;
        for (int i = 0; i < n; i++) {
            int t = T[i];
            float sc = 0;
            if (sk->dmax > 0) {
                int lo, hi; skill_preview(r, a, s, t, &lo, &hi);
                float avg = (lo + hi) / 2.f;
                int nt = (sk->target == T_ALL_EN || sk->target == T_FRONT2) ? n : 1;
                sc = avg * nt;
                if (avg >= b->u[t].hp) sc += 6;        /* finish it */
                if (sk->cond == C_SCORCH || sk->cond == C_BLEED) sc += 2 * nt;
                if (sk->cond == C_CRACK) sc += 3;
                if (sk->cond == C_DAZE) sc += 2;
            }
            if (sk->heal) {
                int miss = b->u[t].maxhp - b->u[t].hp;
                if (sk->target == T_PARTY) { miss = 0; for (int j = 0; j < 3; j++) if (b->u[j].alive) miss += b->u[j].maxhp - b->u[j].hp; }
                float need = (float)miss;
                if (need > sk->heal * (sk->target == T_PARTY ? 3 : 1)) need = (float)sk->heal * (sk->target == T_PARTY ? 3 : 1);
                sc = need * 0.9f;
                if (b->u[t].hp * 3 < b->u[t].maxhp) sc += 4;
            }
            if (sk->cond == C_WARD || sk->special == 100) {
                /* is someone about to be hit? */
                int threat = 0;
                for (int m = FIRST_MON; m < NU; m++) if (b->u[m].alive && b->u[m].intent >= 0) {
                    const Move *mv = &MONS[b->u[m].type].mv[b->u[m].intent];
                    if (mv->dmax && (mv->target == MT_ALL || b->u[m].itarget == t || sk->target == T_PARTY)) threat += mv->dmax;
                }
                if (b->u[t].cond[C_WARD]) threat = 0;
                sc = threat * 0.6f;
            }
            if (sk->cond == C_KINDLE) sc = 3;
            if (sk->cond == C_TAUNT) sc = 2;
            if (sk->special == SP_CLEANSE) { int c = 0; for (int q = 0; q < 5; q++) c += b->u[t].cond[q] > 0; sc += c * 3; }
            if (sk->special == SP_SWAP) sc = 0.5f;
            if (sk->special == SP_SNARE) sc = b->snare ? 0 : 5;
            if (sk->special == SP_ROUSE) sc = 5;
            if (sk->special == SP_DIRGE) sc += 2;
            sc += (rand() % 100) / 100.f;
            if (sc > bscore) { bscore = sc; best = k; bt = t; }
        }
    }
    *target = bt;
    return best;
}

static int fight(Run *r)
{
    battle_start(r);
    for (int guard = 0; guard < 400; guard++) {
        int a;
        while ((a = battle_next_actor(r)) >= 0) {
            r->b.nev = 0;
            if (r->b.u[a].alive && !unit_skips_turn(r, a)) {
                if (a < FIRST_MON) {
                    int t, k = ai_pick(r, a, &t);
                    if (k >= 0) hero_act(r, a, r->b.u[a].skill[k], t);
                } else monster_act(r, a);
            }
            end_turn(r, a);
            compact_monsters(r);
            int res = battle_result(r);
            if (res) return res;
        }
        battle_new_round(r);
    }
    return -1;
}

static int do_fight(Run *r, int kind)
{
    int res = fight(r);
    if (res < 0) return 0;
    battle_finish(r);
    r->gold += fight_gold(r);
    Reward w[3]; rewards_roll(r, w, kind);
    int lowhp = 0; for (int h = 0; h < 3; h++) if (r->hero[h].hp * 2 < r->hero[h].maxhp) lowhp++;
    int pick = lowhp >= 2 ? 2 : rand() % 2;
    reward_take(r, &w[pick], rand() % 4);
    return 1;
}

int main(int argc, char **argv)
{
    int N = argc > 1 ? atoi(argv[1]) : 4000;
    srand(7); rng_seed(99);
    int wins = 0, died_elite = 0, died_boss = 0, died_fight = 0;
    long rounds = 0, fights = 0;
    int cwin[NCLASS] = { 0 }, cn[NCLASS] = { 0 };
    static Run run;
    for (int i = 0; i < N; i++) {
        int c[3];
        c[0] = rand() % NCLASS; do c[1] = rand() % NCLASS; while (c[1] == c[0]); do c[2] = rand() % NCLASS; while (c[2] == c[0] || c[2] == c[1]);
        run_new(&run, c);
        for (int k = 0; k < 3; k++) cn[c[k]]++;
        int order[MAXROOMS], n = 0, boss = -1;
        for (int d = 0; d < 12; d++) for (int k = 1; k < run.nrooms; k++) if (run.rooms[k].dist == d) { if (run.rooms[k].type == RT_BOSS) boss = k; else order[n++] = k; }
        int alive = 1;
        for (int j = 0; j < n && alive; j++) {
            run.cur = order[j];
            Room *m = &run.rooms[order[j]];
            int r0 = run.rounds;
            switch (m->type) {
            case RT_FIGHT: alive = do_fight(&run, RWK_FIGHT); if (!alive) died_fight++; fights++; break;
            case RT_ELITE: alive = do_fight(&run, RWK_ELITE); if (!alive) died_elite++; fights++; break;
            case RT_TREASURE: {
                if (m->variant) { run.override_on = 1; int cm[4] = { M_MIMIC, -1, -1, -1 }; memcpy(run.fight_comp_override, cm, sizeof(cm)); alive = do_fight(&run, RWK_FIGHT); run.override_on = 0; if (!alive) { died_fight++; break; } }
                Reward w[3]; rewards_roll(&run, w, RWK_CHEST); reward_take(&run, &w[1], rand() % 4); break; }
            case RT_CAMPFIRE: heal_party(&run, 40); break;
            case RT_MERCHANT: if (run.gold >= 60 && run.shop_relic >= 0) { run.gold -= 60; gain_relic(&run, run.shop_relic); } else if (run.gold >= 20) { run.gold -= 20; heal_party(&run, 30); } break;
            }
            rounds += run.rounds - r0;
        }
        if (alive && boss >= 0) { run.cur = boss; if (fight(&run) > 0) { wins++; for (int k = 0; k < 3; k++) cwin[c[k]]++; } else died_boss++; }
    }
    printf("win %.1f%%  fell: fights %.1f%% elite %.1f%% boss %.1f%%  avg rounds/fight %.1f\n", 100.0 * wins / N, 100.0 * died_fight / N, 100.0 * died_elite / N, 100.0 * died_boss / N, fights ? (double)rounds / fights : 0);
    for (int k = 0; k < NCLASS; k++) printf("%-11s in party: win %.1f%%\n", CLASSES[k].name, 100.0 * cwin[k] / (cn[k] ? cn[k] : 1));
    return 0;
}
