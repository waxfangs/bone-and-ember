/* Bone and Ember - sound effects synthesized on the fly through SDL audio:
 * filtered noise for hits and fire, sine sweeps for thumps, plucked strings for
 * the little lute phrases, bells for holy light and wards. */
#include "audio.h"
#include <SDL.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <stddef.h>

#define SR 22050
#define NV 24

int audio_on = 1;
static SDL_AudioDeviceID dev;

enum { V_NOISE, V_SWEEP, V_BELL, V_PLUCK, V_CLICKS };
typedef struct {
    int on, kind;
    float t, delay, dur, amp, decay;
    float f0, f1, ph, c0, c1, y, cl;
    float ks[1100]; int ksn, ksp;
    unsigned seed;
} Voice;
static Voice vs[NV];

static float nrand(unsigned *s) { *s = *s * 1664525u + 1013904223u; return (float)((*s >> 9) & 0x7FFF) / 16383.5f - 1.f; }

static Voice *grab(void)
{
    int best = 0; float bt = -1;
    for (int i = 0; i < NV; i++) { if (!vs[i].on) return &vs[i]; if (vs[i].t > bt) { bt = vs[i].t; best = i; } }
    return &vs[best];
}

static void add(int kind, float delay, float amp, float decay, float f0, float f1, float dur)
{
    Voice *v = grab();
    memset(v, 0, offsetof(Voice, ks));
    v->on = 1; v->kind = kind; v->delay = delay; v->amp = amp; v->decay = decay;
    v->f0 = f0; v->f1 = f1; v->dur = dur > 0 ? dur : (decay > 0 ? 6.f / decay : 1);
    v->c0 = f0; v->c1 = f1;
    v->seed = (unsigned)rand() | 1u;
    if (kind == V_PLUCK) {
        v->ksn = (int)(SR / f0); if (v->ksn > 1099) v->ksn = 1099; if (v->ksn < 2) v->ksn = 2;
        for (int i = 0; i < v->ksn; i++) v->ks[i] = nrand(&v->seed);
        v->ksp = 0;
    }
}
static void noise(float d, float amp, float decay, float c0, float c1, float dur) { add(V_NOISE, d, amp, decay, c0, c1, dur); }
static void sweep(float d, float amp, float decay, float f0, float f1, float dur) { add(V_SWEEP, d, amp, decay, f0, f1, dur); }
static void bell(float d, float amp, float decay, float f) { add(V_BELL, d, amp, decay, f, f, 0); }
static void pluck(float d, float amp, float f) { add(V_PLUCK, d, amp, 2.2f, f, f, 1.6f); }
static void clicks(float d, float amp, float dur) { add(V_CLICKS, d, amp, 3, 0, 0, dur); }

static float note(int semis_from_a4) { return 440.f * powf(2.f, semis_from_a4 / 12.f); }

static void cb(void *ud, Uint8 *stream, int len)
{
    (void)ud;
    Sint16 *out = (Sint16 *)stream;
    int n = len / 2;
    const float dt = 1.f / SR;
    for (int i = 0; i < n; i++) {
        float mix = 0;
        for (int k = 0; k < NV; k++) {
            Voice *v = &vs[k];
            if (!v->on) continue;
            if (v->delay > 0) { v->delay -= dt; continue; }
            float t = v->t, env = v->amp * expf(-v->decay * t) * (t < 0.002f ? t / 0.002f : 1), s = 0;
            float p = v->dur > 0 ? t / v->dur : 0; if (p > 1) p = 1;
            switch (v->kind) {
            case V_NOISE: { float c = v->c0 + (v->c1 - v->c0) * p; v->y += c * (nrand(&v->seed) - v->y); s = v->y * 2.2f; break; }
            case V_SWEEP: { float f = v->f0 * powf(v->f1 / v->f0, p); v->ph += f * dt; s = sinf(v->ph * 6.2831853f); break; }
            case V_BELL: v->ph += v->f0 * dt; s = sinf(v->ph * 6.2831853f) + 0.35f * sinf(v->ph * 2.76f * 6.2831853f) * expf(-t * 6); break;
            case V_PLUCK: {
                int a = v->ksp, b = (v->ksp + 1) % v->ksn;
                s = v->ks[a];
                v->ks[a] = (v->ks[a] + v->ks[b]) * 0.5f * 0.997f;
                v->ksp = b;
                env = v->amp * (t > v->dur - 0.2f ? fmaxf(0, (v->dur - t) / 0.2f) : 1);
                break; }
            case V_CLICKS:
                if (nrand(&v->seed) > 0.996f) v->cl = 1;
                v->cl *= 0.965f;
                s = nrand(&v->seed) * v->cl;
                break;
            }
            mix += s * env;
            v->t += dt;
            if (v->t > v->dur) v->on = 0;
        }
        mix *= 0.55f;
        mix = mix / (1 + fabsf(mix));   /* soft clip */
        out[i] = (Sint16)(mix * 30000);
    }
}

int audio_init(void)
{
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) return 0;
    SDL_AudioSpec want, have;
    memset(&want, 0, sizeof(want));
    want.freq = SR; want.format = AUDIO_S16SYS; want.channels = 1; want.samples = 512; want.callback = cb;
    dev = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (!dev) return 0;
    SDL_PauseAudioDevice(dev, 0);
    return 1;
}

void audio_close(void) { if (dev) SDL_CloseAudioDevice(dev); dev = 0; }

void sfx(int id)
{
    if (!dev || !audio_on) return;
    SDL_LockAudioDevice(dev);
    switch (id) {
    case SFX_HIT:     noise(0, .5f, 30, .3f, .1f, 0); sweep(0, .6f, 22, 160, 55, .14f); break;
    case SFX_CRIT:    noise(0, .65f, 16, .6f, .15f, 0); sweep(0, .8f, 12, 230, 45, .24f); bell(0, .14f, 18, 1800); break;
    case SFX_BLOCK:   bell(0, .28f, 14, 900); bell(0, .18f, 18, 1347); noise(0, .2f, 60, .8f, .8f, 0); break;
    case SFX_SLASH:   noise(0, .32f, 9, .04f, .45f, .18f); break;
    case SFX_KNIFE:   noise(0, .22f, 14, .3f, .8f, .12f); noise(.08f, .2f, 14, .3f, .8f, .12f); break;
    case SFX_FIRE:    noise(0, .38f, 5, .08f, .2f, .45f); sweep(0, .12f, 6, 300, 110, .35f); clicks(0, .12f, .35f); break;
    case SFX_HOLY:    bell(0, .22f, 3.5f, note(3)); bell(.03f, .16f, 4, note(10)); bell(.06f, .1f, 5, note(15)); break;
    case SFX_HEAL:    pluck(0, .32f, note(0)); pluck(.08f, .28f, note(7)); pluck(.16f, .22f, note(12)); break;
    case SFX_WARD:    bell(0, .2f, 8, 1200); bell(0, .12f, 10, 1800); break;
    case SFX_DEATH:   clicks(0, .45f, .5f); sweep(0, .3f, 7, 130, 40, .32f); noise(.05f, .15f, 6, .06f, .02f, .5f); break;
    case SFX_TICK:    bell(0, .1f, 70, 2100); break;
    case SFX_CONFIRM: pluck(0, .3f, note(-5)); pluck(.04f, .25f, note(2)); break;
    case SFX_BACK:    pluck(0, .26f, note(-12)); break;
    case SFX_BITE:    noise(0, .4f, 40, .5f, .2f, 0); noise(.06f, .35f, 40, .5f, .2f, 0); break;
    case SFX_BUFF:    sweep(0, .14f, 5, 300, 620, .25f); bell(.1f, .1f, 10, 900); break;
    case SFX_WIN:     pluck(0, .34f, note(-12)); pluck(.13f, .32f, note(-9)); pluck(.26f, .32f, note(-5)); pluck(.39f, .36f, note(0));
                      pluck(.39f, .2f, note(-12)); bell(.39f, .08f, 2, note(12)); break;
    case SFX_REWARD:  pluck(0, .3f, note(-5)); pluck(.1f, .3f, note(0)); pluck(.2f, .28f, note(3)); break;
    case SFX_LOSE:    pluck(0, .34f, note(-12)); pluck(.25f, .32f, note(-16)); pluck(.5f, .32f, note(-19)); pluck(.75f, .36f, note(-24)); sweep(.75f, .3f, 1.5f, 70, 40, 1.4f); break;
    case SFX_BOSS:    sweep(0, .7f, 1.6f, 80, 34, 1.4f); noise(0, .3f, 2, .04f, .02f, 1.4f); clicks(.2f, .15f, .8f); break;
    case SFX_SONG:    pluck(0, .26f, note(3)); pluck(.07f, .24f, note(7)); pluck(.14f, .24f, note(10)); pluck(.21f, .2f, note(15)); break;
    case SFX_COIN:    bell(0, .14f, 22, 2400); bell(.06f, .12f, 22, 3100); bell(.12f, .1f, 26, 2700); break;
    case SFX_STEP:    noise(0, .25f, 28, .2f, .15f, 0); noise(.32f, .22f, 28, .2f, .15f, 0); break;
    }
    SDL_UnlockAudioDevice(dev);
}
