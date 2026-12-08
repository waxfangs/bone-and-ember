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

int main(int argc, char **argv)
{
    int N = argc > 1 ? atoi(argv[1]) : 4000;
    srand(7); rng_seed(99);
    int wins = 0, died_at[NROOMS] = { 0 };
    int combos[4][3] = { { 0, 1, 2 }, { 0, 1, 3 }, { 0, 2, 3 }, { 1, 2, 3 } };
    int cwin[4] = { 0 }, cn[4] = { 0 };
    long rounds_room[NROOMS] = { 0 }, nroom[NROOMS] = { 0 };
    static Run run;
    for (int i = 0; i < N; i++) {
        int c = i % 4;
        run_new(&run, combos[c]);
        cn[c]++;
        int won = 1;
        for (run.room = 0; run.room < NROOMS; run.room++) {
            int r0 = run.rounds;
            int res = fight(&run);
            rounds_room[run.room] += run.rounds - r0; nroom[run.room]++;
            if (res < 0) { died_at[run.room]++; won = 0; break; }
            battle_finish(&run);
            if (run.room < NROOMS - 1) {
                Reward w[3]; rewards_roll(&run, w);
                int lowhp = 0; for (int h = 0; h < 3; h++) if (run.hero[h].hp * 2 < run.hero[h].maxhp) lowhp++;
                int pick = lowhp >= 2 ? 2 : rand() % 2;
                reward_take(&run, &w[pick], rand() % 4);
            }
        }
        if (won) { wins++; cwin[c]++; }
    }
    printf("win %.1f%%\n", 100.0 * wins / N);
    for (int k = 0; k < NROOMS; k++) printf("room %d: fell %5.1f%%  avg rounds %.1f\n", k + 1, 100.0 * died_at[k] / N, nroom[k] ? (double)rounds_room[k] / nroom[k] : 0);
    const char *nm[4] = { "K R P", "K R M", "K P M", "R P M" };
    for (int c = 0; c < 4; c++) printf("%s  win %.1f%%\n", nm[c], 100.0 * cwin[c] / cn[c]);
    return 0;
}
