// Ring Pilot: drawing, buttons, sound and the saved best score. The rules are in game.c.
#include <math.h>
#include <psp2/audioout.h>
#include <psp2/ctrl.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vita2d.h>

#include "font.h"
#include "game.h"

#define SAVE_DIR "ux0:data/ring-pilot"
#define SAVE_FILE SAVE_DIR "/best.txt"
#define WHITE RGBA8(255, 255, 255, 255)

// ---------------------------------------------------------------- sound
// Two simple tones, mixed on their own thread so the picture never waits for them.
static volatile float ring_pitch;
static volatile int play_ring, play_hit;

static int sound_thread(SceSize size, void *arg) {
    (void)size;
    (void)arg;
    static short out[512];
    int port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_BGM, 512, 48000, SCE_AUDIO_OUT_MODE_MONO);
    if (port < 0) return sceKernelExitDeleteThread(0);
    float ring = 0, hit = 0, phase = 0, pitch = 0, low = 0;
    unsigned noise = 1;
    for (;;) {
        if (play_ring) { play_ring = 0; ring = 1; pitch = ring_pitch; }
        if (play_hit) { play_hit = 0; hit = 1; }
        for (int i = 0; i < 512; i++) {
            float v = 0;
            if (ring > 0.001f) {
                phase += (ring > 0.6f ? pitch : pitch * 1.5f) / 48000;
                phase -= (int)phase;
                v += sinf(phase * 6.2832f) * ring * 0.35f;
                ring *= 0.99985f;
            }
            if (hit > 0.001f) {
                noise = noise * 1664525u + 1013904223u;
                low += ((float)(noise >> 16) / 32768 - 1 - low) * 0.12f;
                v += low * hit * 0.9f;
                hit *= 0.9998f;
            }
            out[i] = (short)(fmaxf(-1, fminf(1, v)) * 30000);
        }
        sceAudioOutOutput(port, out);
    }
}

// ---------------------------------------------------------------- shapes
static vita2d_color_vertex *points(int n) { return vita2d_pool_memalign(n * sizeof(vita2d_color_vertex), sizeof(vita2d_color_vertex)); }
static vita2d_color_vertex vertex(float x, float y, unsigned color) { return (vita2d_color_vertex){x, y, 0.5f, color}; }

static void fan(const float *xy, int n, float x, float y, float angle, unsigned color) {
    vita2d_color_vertex *v = points(n);
    if (!v) return;
    float c = cosf(angle), s = sinf(angle);
    for (int i = 0; i < n; i++) v[i] = vertex(x + xy[i * 2] * c - xy[i * 2 + 1] * s, y + xy[i * 2] * s + xy[i * 2 + 1] * c, color);
    vita2d_draw_array(SCE_GXM_PRIMITIVE_TRIANGLE_FAN, v, n);
}

static void arc(float x, float y, float rx, float ry, float thick, float from, float to, unsigned color) {
    enum { STEPS = 20 };
    vita2d_color_vertex *v = points(STEPS * 2 + 2);
    if (!v) return;
    for (int i = 0; i <= STEPS; i++) {
        float a = from + (to - from) * i / STEPS, c = cosf(a), s = sinf(a);
        v[i * 2] = vertex(x + c * rx, y + s * ry, color);
        v[i * 2 + 1] = vertex(x + c * (rx + thick), y + s * (ry + thick), color);
    }
    vita2d_draw_array(SCE_GXM_PRIMITIVE_TRIANGLE_STRIP, v, STEPS * 2 + 2);
}

static void hills(float shift, float base, float height, float wide, unsigned top, unsigned bottom) {
    enum { STEPS = 60 };
    vita2d_color_vertex *v = points(STEPS * 2 + 2);
    if (!v) return;
    for (int i = 0; i <= STEPS; i++) {
        float x = SCREEN_W * (float)i / STEPS, w = (x + shift) / wide;
        v[i * 2] = vertex(x, base - height * (0.5f + 0.35f * sinf(w) + 0.15f * sinf(w * 2.7f)), top);
        v[i * 2 + 1] = vertex(x, SCREEN_H, bottom);
    }
    vita2d_draw_array(SCE_GXM_PRIMITIVE_TRIANGLE_STRIP, v, STEPS * 2 + 2);
}

// ---------------------------------------------------------------- text
static vita2d_texture *small_font, *big_font;

static float text_width(bool big, const char *s) {
    float w = 0;
    for (; *s; s++) w += (big ? big_glyphs : small_glyphs)[*s - 32].advance;
    return w;
}

static void text(bool big, float x, float y, unsigned color, const char *s) {
    for (; *s; s++) {
        const Glyph *g = &(big ? big_glyphs : small_glyphs)[*s - 32];
        vita2d_draw_texture_tint_part(big ? big_font : small_font, x - 2, y, g->x, g->y, g->w, big ? BIG_H : SMALL_H, color);
        x += g->advance;
    }
}

static void centered(bool big, float y, unsigned color, const char *s) {
    float x = (int)((SCREEN_W - text_width(big, s)) / 2);
    text(big, x + (big ? 3 : 1), y + (big ? 3 : 1), RGBA8(20, 20, 60, 150), s);
    text(big, x, y, color, s);
}

// ---------------------------------------------------------------- the picture
static void draw_ring(const Ring *r, bool front) {
    float grow = r->taken ? 6 : 0;
    unsigned color = r->taken ? RGBA8(130, 240, 160, 255) : front ? RGBA8(255, 205, 70, 255) : RGBA8(205, 145, 35, 255);
    float from = front ? -1.5708f : 1.5708f;
    arc(r->x, r->y, 16 + grow / 2, RING_RADIUS + grow, 8, from, from + 3.1416f, color);
}

static void draw_storm(const Storm *s, float time) {
    float x = s->x, y = s->y + sinf(s->bob) * 10, r = s->r;
    static const float blobs[][3] = {{-0.62f, 0.18f, 0.5f}, {0.62f, 0.18f, 0.5f}, {-0.2f, -0.22f, 0.62f}, {0.28f, -0.12f, 0.58f}, {0, 0.25f, 0.6f}};
    for (int layer = 0; layer < 2; layer++)
        for (int i = 0; i < 5; i++)
            vita2d_draw_fill_circle(x + blobs[i][0] * r, y + blobs[i][1] * r - layer * 4, blobs[i][2] * r - layer * 3, layer ? RGBA8(88, 90, 118, 255) : RGBA8(52, 52, 78, 255));
    if (sinf(time * 9 + s->x * 0.02f) > 0.2f) {
        static const float bolt[] = {4, 0, -10, 20, -1, 20, -7, 40, 12, 14, 3, 14};
        fan(bolt, 6, x, y + r * 0.45f, 0, RGBA8(255, 235, 110, 255));
    }
}

static void draw_plane(const Game *g) {
    if (g->mode == GAME_OVER || (g->safe > 0 && sinf(g->safe * 32) > 0.3f)) return;
    float x = g->x, y = g->y + (g->mode == TITLE ? sinf(g->time * 2) * 12 : 0), a = g->tilt;
    static const float tail[] = {-26, -2, -33, -16, -26, -16, -15, -3};
    static const float body[] = {-29, -3, 10, -7, 25, -2, 29, 1, 22, 5, -10, 6, -29, 1};
    static const float glass[] = {7, -6, 11, -11, 17, -10, 22, -3};
    static const float wing[] = {6, 1, -5, 1, -17, 15, -10, 15};
    fan(tail, 4, x, y, a, RGBA8(226, 66, 58, 255));
    fan(body, 7, x, y, a, RGBA8(246, 246, 250, 255));
    fan(glass, 4, x, y, a, RGBA8(90, 190, 240, 255));
    fan(wing, 4, x, y, a, RGBA8(226, 66, 58, 255));
    float spin = 4 + 8 * fabsf(sinf(g->time * 60)), nx = x + 30 * cosf(a) - sinf(a), ny = y + 30 * sinf(a) + cosf(a);
    vita2d_draw_line(nx + sinf(a) * spin, ny - cosf(a) * spin, nx - sinf(a) * spin, ny + cosf(a) * spin, RGBA8(60, 60, 80, 255));
}

static void draw(const Game *g) {
    vita2d_color_vertex *v = points(4);
    if (v) {
        unsigned top = RGBA8(44, 70, 146, 255), low = RGBA8(250, 172, 128, 255);
        v[0] = vertex(0, 0, top); v[1] = vertex(SCREEN_W, 0, top); v[2] = vertex(0, 460, low); v[3] = vertex(SCREEN_W, 460, low);
        vita2d_draw_array(SCE_GXM_PRIMITIVE_TRIANGLE_STRIP, v, 4);
        vita2d_draw_rectangle(0, 460, SCREEN_W, SCREEN_H - 460, low);
    }
    vita2d_draw_fill_circle(700, 330, 64, RGBA8(255, 206, 150, 110));
    vita2d_draw_fill_circle(700, 330, 48, RGBA8(255, 232, 184, 255));
    hills(g->distance * 0.12f, 470, 120, 170, RGBA8(140, 106, 150, 255), RGBA8(190, 130, 140, 255));
    hills(g->distance * 0.35f, 500, 80, 120, RGBA8(86, 74, 130, 255), RGBA8(64, 56, 104, 255));
    hills(g->distance * 1.0f, 540, 40, 90, RGBA8(42, 42, 84, 255), RGBA8(28, 28, 60, 255));

    for (int i = 0; i < MAX_RINGS; i++) if (g->rings[i].on) draw_ring(&g->rings[i], false);
    draw_plane(g);
    for (int i = 0; i < MAX_RINGS; i++) if (g->rings[i].on) draw_ring(&g->rings[i], true);
    for (int i = 0; i < MAX_STORMS; i++) if (g->storms[i].on) draw_storm(&g->storms[i], g->time);
    for (int i = 0; i < MAX_SPARKS; i++)
        if (g->sparks[i].life > 0)
            vita2d_draw_rectangle(g->sparks[i].x - 2, g->sparks[i].y - 2, 5, 5, RGBA8(255, 226, 120, (int)(255 * fminf(1, g->sparks[i].life * 3))));

    char line[64];
    if (g->mode == TITLE) {
        centered(true, 60, WHITE, "Ring Pilot");
        centered(false, 380, WHITE, "Fly through the rings. Keep away from the storms.");
        centered(false, 420, RGBA8(255, 225, 130, 255), "Press X to start");
        if (g->best) { snprintf(line, sizeof line, "Best: %d", g->best); centered(false, 160, WHITE, line); }
        return;
    }
    snprintf(line, sizeof line, "%d", g->score);
    text(false, 24, 16, WHITE, line);
    if (g->combo > 1) {
        snprintf(line, sizeof line, "x%d", g->combo < 5 ? g->combo : 5);
        text(false, 24, 48, RGBA8(255, 225, 130, 255), line);
    }
    for (int i = 0; i < SHIELDS; i++)
        vita2d_draw_fill_circle(SCREEN_W - 34 - i * 32, 34, 11, i < g->shields ? RGBA8(120, 230, 160, 255) : RGBA8(20, 20, 60, 110));
    if (g->mode == PAUSED) {
        centered(true, 180, WHITE, "Paused");
        centered(false, 290, WHITE, "Press Start to go on");
    } else if (g->mode == GAME_OVER) {
        centered(true, 130, WHITE, "Game over");
        snprintf(line, sizeof line, g->new_best ? "New best: %d" : "Score: %d", g->score);
        centered(false, 250, RGBA8(255, 225, 130, 255), line);
        centered(false, 300, WHITE, "Press X to fly again");
    }
}

// ---------------------------------------------------------------- best score
static int load_best(void) {
    char text[16] = {0};
    SceUID f = sceIoOpen(SAVE_FILE, SCE_O_RDONLY, 0);
    if (f < 0) return 0;
    sceIoRead(f, text, sizeof text - 1);
    sceIoClose(f);
    int best = atoi(text);
    return best > 0 ? best : 0;
}

static void save_best(int best) {
    char text[16];
    int n = snprintf(text, sizeof text, "%d", best);
    sceIoMkdir("ux0:data", 0777);
    sceIoMkdir(SAVE_DIR, 0777);
    SceUID f = sceIoOpen(SAVE_FILE, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0777);
    if (f < 0) return;
    sceIoWrite(f, text, n);
    sceIoClose(f);
}

static float stick(unsigned char v) {
    float f = (v - 127.5f) / 127.5f;
    return fabsf(f) < 0.2f ? 0 : f;
}

int main(void) {
    vita2d_init();
    vita2d_set_vblank_wait(1);
    vita2d_set_clear_color(RGBA8(28, 28, 60, 255));
    small_font = vita2d_load_PNG_file("app0:assets/small.png");
    big_font = vita2d_load_PNG_file("app0:assets/big.png");
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    SceUID sound = sceKernelCreateThread("sound", sound_thread, 0x10000100, 0x4000, 0, 0, NULL);
    if (sound >= 0) sceKernelStartThread(sound, 0, NULL);

    static Game game;
    game_init(&game, (unsigned)sceKernelGetProcessTimeWide() ^ 0x5bd1e995u, load_best());
    unsigned before = 0;
    SceUInt64 last = sceKernelGetProcessTimeWide();
    for (;;) {
        SceCtrlData pad = {0};
        sceCtrlPeekBufferPositive(0, &pad, 1);
        unsigned pressed = pad.buttons & ~before;
        before = pad.buttons;
        Input in = {stick(pad.lx), stick(pad.ly), pressed & SCE_CTRL_CROSS, pressed & SCE_CTRL_START};
        if (pad.buttons & SCE_CTRL_LEFT) in.x = -1;
        if (pad.buttons & SCE_CTRL_RIGHT) in.x = 1;
        if (pad.buttons & SCE_CTRL_UP) in.y = -1;
        if (pad.buttons & SCE_CTRL_DOWN) in.y = 1;

        SceUInt64 now = sceKernelGetProcessTimeWide();
        game_update(&game, in, (now - last) / 1000000.0f);
        last = now;
        if (game.got_ring) { ring_pitch = 520 + 70 * (game.combo < 8 ? game.combo : 8); play_ring = 1; }
        if (game.got_hit) play_hit = 1;
        if (game.ended && game.new_best) save_best(game.best);

        vita2d_wait_rendering_done();   // the last frame's shapes must be drawn before their memory is reused
        vita2d_start_drawing();
        vita2d_clear_screen();
        draw(&game);
        vita2d_end_drawing();
        vita2d_common_dialog_update();
        vita2d_swap_buffers();
    }
}
