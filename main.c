/* Bone and Ember - a dungeon crawler for the TrimUI Brick.
 * SDL2 shell: screen, buttons, sound and saved settings. The game itself is in ui.c and game.c. */
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>
#include "gfx.h"
#include "ui.h"
#include "audio.h"

static const char *BNAME[B_COUNT] = { "up","down","left","right","a","b","x","y",
                                      "l1","r1","l2","r2","start","select","menu" };
static volatile int running = 1;
static int nintendo_labels = 1;
static int raw_btn[B_COUNT];
static int raw_l2_axis = 2, raw_r2_axis = 5;
static int hat_held[4];
static int trig_held[2];

static void on_signal(int s) { (void)s; running = 0; }

static void load_config(void)
{
    int def[B_COUNT] = { -1, -1, -1, -1, 1, 0, 3, 2, 4, 5, -1, -1, 7, 6, 8 };
    memcpy(raw_btn, def, sizeof(def));
    FILE *f = fopen("controls.cfg", "r");
    if (!f) return;
    char line[160];
    while (fgets(line, sizeof(line), f)) {
        char k[32], v[96];
        if (line[0] == '#' || sscanf(line, " %31[^= ] = %95[^\n]", k, v) != 2) continue;
        if (!strcmp(k, "labels")) nintendo_labels = !strncmp(v, "nintendo", 8);
        else if (!strcmp(k, "raw_l2_axis")) raw_l2_axis = atoi(v);
        else if (!strcmp(k, "raw_r2_axis")) raw_r2_axis = atoi(v);
        else if (!strncmp(k, "raw_", 4))
            for (int i = 0; i < B_COUNT; i++) if (!strcmp(k + 4, BNAME[i])) raw_btn[i] = atoi(v);
    }
    fclose(f);
}

static void load_settings(void)
{
    FILE *f = fopen("settings.txt", "r");
    if (!f) return;
    char k[32]; int v;
    while (fscanf(f, "%31s %d", k, &v) == 2) if (!strcmp(k, "sound")) audio_on = v;
    fclose(f);
}

static void save_settings(void)
{
    FILE *f = fopen("settings.tmp", "w");
    if (!f) return;
    fprintf(f, "sound %d\n", audio_on);
    fclose(f);
    rename("settings.tmp", "settings.txt");
}

static int swap_label(int b)
{
    if (!nintendo_labels) return b;
    switch (b) { case B_A: return B_B; case B_B: return B_A; case B_X: return B_Y; case B_Y: return B_X; }
    return b;
}

static int key_to_btn(SDL_Keycode k)
{
    switch (k) {
    case SDLK_UP: return B_UP;   case SDLK_DOWN: return B_DOWN;
    case SDLK_LEFT: return B_LEFT; case SDLK_RIGHT: return B_RIGHT;
    case SDLK_z: return B_A; case SDLK_x: return B_B; case SDLK_a: return B_X; case SDLK_s: return B_Y;
    case SDLK_q: return B_L1; case SDLK_w: return B_R1;
    case SDLK_RETURN: return B_START; case SDLK_BACKSPACE: return B_SELECT;
    case SDLK_ESCAPE: running = 0; return -1;
    }
    return -1;
}

static int cbutton_to_btn(int cb)
{
    switch (cb) {
    case SDL_CONTROLLER_BUTTON_DPAD_UP: return B_UP;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return B_DOWN;
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return B_LEFT;
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return B_RIGHT;
    case SDL_CONTROLLER_BUTTON_A: return swap_label(B_A);
    case SDL_CONTROLLER_BUTTON_B: return swap_label(B_B);
    case SDL_CONTROLLER_BUTTON_X: return swap_label(B_X);
    case SDL_CONTROLLER_BUTTON_Y: return swap_label(B_Y);
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return B_L1;
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return B_R1;
    case SDL_CONTROLLER_BUTTON_START: return B_START;
    case SDL_CONTROLLER_BUTTON_BACK: return B_SELECT;
    case SDL_CONTROLLER_BUTTON_GUIDE: return B_MENU;
    }
    return -1;
}

static void trigger(int which, int b, int value)
{
    if (value > 16000 && !trig_held[which]) { trig_held[which] = 1; ui_press(b); }
    else if (value < 8000 && trig_held[which]) { trig_held[which] = 0; ui_release(b); }
}

int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    signal(SIGTERM, on_signal);
    signal(SIGINT, on_signal);
    setvbuf(stdout, NULL, _IOLBF, 0);
    printf("Bone and Ember - prototype 5\n");
    load_config();
    load_settings();

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_JOYSTICK) != 0) {
        printf("SDL_Init failed: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GameControllerAddMappingsFromFile("gamecontrollerdb.txt");
    if (!audio_init()) printf("no sound: %s\n", SDL_GetError());

    SDL_Window *win = SDL_CreateWindow("Bone and Ember", SDL_WINDOWPOS_UNDEFINED, SDL_WINDOWPOS_UNDEFINED,
                                       1024, 768, SDL_WINDOW_FULLSCREEN_DESKTOP);
    if (!win) win = SDL_CreateWindow("Bone and Ember", 0, 0, 1024, 768, 0);
    if (!win) { printf("window failed: %s\n", SDL_GetError()); return 1; }
    SDL_ShowCursor(SDL_DISABLE);
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!ren) { printf("renderer failed: %s\n", SDL_GetError()); return 1; }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    SDL_Texture *tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, SW, SH);

    SDL_GameController *pad = NULL;
    SDL_Joystick *joy = NULL;
    printf("joysticks: %d\n", SDL_NumJoysticks());
    for (int i = 0; i < SDL_NumJoysticks(); i++) {
        printf("  %d: %s (mapped: %s)\n", i, SDL_JoystickNameForIndex(i), SDL_IsGameController(i) ? "yes" : "no");
        if (!pad && !joy) {
            if (SDL_IsGameController(i)) pad = SDL_GameControllerOpen(i);
            else joy = SDL_JoystickOpen(i);
        }
    }

    uint32_t *frame = malloc(SW * SH * 4);
    /* drawing every figure takes a moment: say so */
    g_target(frame);
    g_fill(INK);
    g_text_c("LIGHTING THE TORCHES...", SW / 2, SH / 2 - 7, 2, DIMBONE, 1);
    SDL_UpdateTexture(tex, NULL, frame, SW * 4);
    SDL_RenderClear(ren); SDL_RenderCopy(ren, tex, NULL, NULL); SDL_RenderPresent(ren);
    ui_init((unsigned)SDL_GetPerformanceCounter());
    Uint64 f = SDL_GetPerformanceFrequency(), last = SDL_GetPerformanceCounter();
    int sound_was = audio_on;
    double slow = 0; int frames = 0;

    while (running && !ui_quit_requested()) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
            case SDL_QUIT: running = 0; break;
            case SDL_KEYDOWN: if (!e.key.repeat) ui_press(key_to_btn(e.key.keysym.sym)); break;
            case SDL_KEYUP: ui_release(key_to_btn(e.key.keysym.sym)); break;
            case SDL_CONTROLLERBUTTONDOWN: ui_press(cbutton_to_btn(e.cbutton.button)); break;
            case SDL_CONTROLLERBUTTONUP: ui_release(cbutton_to_btn(e.cbutton.button)); break;
            case SDL_CONTROLLERAXISMOTION:
                if (e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT) trigger(0, B_L2, e.caxis.value);
                if (e.caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT) trigger(1, B_R2, e.caxis.value);
                break;
            case SDL_JOYBUTTONDOWN:
            case SDL_JOYBUTTONUP:
                if (pad) break;
                if (e.type == SDL_JOYBUTTONDOWN) printf("raw button %d down\n", e.jbutton.button);
                for (int b = 0; b < B_COUNT; b++)
                    if (raw_btn[b] == e.jbutton.button) { if (e.type == SDL_JOYBUTTONDOWN) ui_press(b); else ui_release(b); }
                break;
            case SDL_JOYHATMOTION:
                if (pad) break;
                {
                    Uint8 v = e.jhat.value;
                    int want[4] = { !!(v & SDL_HAT_UP), !!(v & SDL_HAT_DOWN), !!(v & SDL_HAT_LEFT), !!(v & SDL_HAT_RIGHT) };
                    for (int i = 0; i < 4; i++) {
                        if (want[i] && !hat_held[i]) { hat_held[i] = 1; ui_press(B_UP + i); }
                        if (!want[i] && hat_held[i]) { hat_held[i] = 0; ui_release(B_UP + i); }
                    }
                }
                break;
            case SDL_JOYAXISMOTION:
                if (pad) break;
                if (e.jaxis.axis == raw_l2_axis) trigger(0, B_L2, e.jaxis.value);
                if (e.jaxis.axis == raw_r2_axis) trigger(1, B_R2, e.jaxis.value);
                break;
            case SDL_CONTROLLERDEVICEADDED:
                if (!pad) { pad = SDL_GameControllerOpen(e.cdevice.which); if (pad && joy) { SDL_JoystickClose(joy); joy = NULL; } }
                break;
            }
        }
        Uint64 now = SDL_GetPerformanceCounter();
        float dt = (float)((double)(now - last) / (double)f);
        last = now;
        ui_update(dt);
        ui_draw(frame);
        if (audio_on != sound_was) { sound_was = audio_on; save_settings(); }

        SDL_UpdateTexture(tex, NULL, frame, SW * 4);
        int w, h; SDL_GetRendererOutputSize(ren, &w, &h);
        SDL_Rect dst;
        if (w * 3 > h * 4) { dst.h = h; dst.w = h * 4 / 3; } else { dst.w = w; dst.h = w * 3 / 4; }
        dst.x = (w - dst.w) / 2; dst.y = (h - dst.h) / 2;
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
        SDL_RenderClear(ren);
        SDL_RenderCopy(ren, tex, NULL, &dst);
        SDL_RenderPresent(ren);

        double spent = (double)(SDL_GetPerformanceCounter() - now) / (double)f;
        slow += spent; frames++;
        if (frames == 300) { printf("average frame %.1f ms\n", slow / frames * 1000); slow = 0; frames = 0; }
        if (spent < 0.033) SDL_Delay((Uint32)((0.033 - spent) * 1000));
    }

    save_settings();
    audio_close();
    free(frame);
    if (pad) SDL_GameControllerClose(pad);
    if (joy) SDL_JoystickClose(joy);
    SDL_DestroyTexture(tex);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    printf("bye\n");
    return 0;
}
