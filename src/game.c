#include "game.h"
#include <math.h>
#include <string.h>

static float rnd(Game *g, float low, float high) {
    g->seed = g->seed * 1664525u + 1013904223u;
    return low + (high - low) * (float)(g->seed >> 8) / 16777216.0f;
}

static float clamp(float v, float low, float high) { return v < low ? low : v > high ? high : v; }

static void sparks(Game *g, float x, float y, int count) {
    for (int i = 0; i < MAX_SPARKS && count > 0; i++) {
        Spark *s = &g->sparks[i];
        if (s->life > 0) continue;
        float angle = rnd(g, 0, 6.283f), speed = rnd(g, 60, 260);
        *s = (Spark){x, y, cosf(angle) * speed, sinf(angle) * speed, rnd(g, 0.3f, 0.7f)};
        count--;
    }
}

static void start(Game *g) {
    int best = g->best;
    unsigned seed = g->seed;
    memset(g, 0, sizeof *g);
    g->best = best;
    g->seed = seed;
    g->mode = PLAYING;
    g->x = 200;
    g->y = 260;
    g->speed = START_SPEED;
    g->shields = SHIELDS;
    g->ring_in = 0.4f;
    g->storm_in = 2.5f;
}

void game_init(Game *g, unsigned seed, int best) {
    memset(g, 0, sizeof *g);
    g->seed = seed ? seed : 1;
    g->best = best;
    g->mode = TITLE;
    g->x = 200;
    g->y = 260;
    g->speed = START_SPEED;
}

static void add_ring(Game *g) {
    for (int i = 0; i < MAX_RINGS; i++)
        if (!g->rings[i].on) {
            g->rings[i] = (Ring){true, false, SCREEN_W + 60, rnd(g, 90, GROUND_Y - 80)};
            return;
        }
}

static void add_storm(Game *g) {
    float r = rnd(g, 30, 52), y = rnd(g, 70, GROUND_Y - 60);
    // Never put a cloud on top of a ring that is about to appear with it
    for (int i = 0; i < MAX_RINGS; i++)
        if (g->rings[i].on && g->rings[i].x > SCREEN_W - 200 && fabsf(g->rings[i].y - y) < r + RING_RADIUS + 30)
            y = g->rings[i].y > GROUND_Y / 2 ? g->rings[i].y - r - 110 : g->rings[i].y + r + 110;
    for (int i = 0; i < MAX_STORMS; i++)
        if (!g->storms[i].on) {
            g->storms[i] = (Storm){true, SCREEN_W + 80, y, r, rnd(g, 0, 6.283f)};
            return;
        }
}

static void hit(Game *g) {
    g->got_hit = true;
    g->combo = 0;
    g->safe = SAFE_TIME;
    sparks(g, g->x, g->y, 24);
    if (--g->shields > 0) return;
    g->ended = true;
    g->mode = GAME_OVER;
    if (g->score > g->best) {
        g->best = g->score;
        g->new_best = true;
    }
}

void game_update(Game *g, Input in, float dt) {
    g->got_ring = g->got_hit = g->ended = false;
    dt = clamp(dt, 0, 0.05f);
    if (g->mode == PAUSED) {
        if (in.pause || in.start) g->mode = PLAYING;
        return;
    }
    g->time += dt;
    for (int i = 0; i < MAX_SPARKS; i++) {
        Spark *s = &g->sparks[i];
        if (s->life <= 0) continue;
        s->life -= dt;
        s->x += s->vx * dt;
        s->y += s->vy * dt;
    }
    if (g->mode != PLAYING) {
        g->distance += START_SPEED * dt;
        if (in.start) start(g);
        return;
    }
    if (in.pause) {
        g->mode = PAUSED;
        return;
    }

    g->speed = clamp(g->speed + SPEED_GAIN * dt, 0, MAX_SPEED);
    g->distance += g->speed * dt;
    g->safe = clamp(g->safe - dt, 0, SAFE_TIME);
    float length = sqrtf(in.x * in.x + in.y * in.y);
    if (length > 1) { in.x /= length; in.y /= length; }
    float old_x = g->x;
    g->x = clamp(g->x + in.x * PLANE_SPEED * dt, 40, SCREEN_W * 0.7f);
    g->y = clamp(g->y + in.y * PLANE_SPEED * dt, 40, GROUND_Y - 20);
    g->tilt += (in.y * 0.45f - g->tilt) * clamp(dt * 10, 0, 1);

    if ((g->ring_in -= dt) <= 0) { add_ring(g); g->ring_in = RING_EVERY * START_SPEED / g->speed * rnd(g, 0.9f, 1.3f); }
    if ((g->storm_in -= dt) <= 0) { add_storm(g); g->storm_in = STORM_EVERY / (1 + g->time / HARDER_AFTER) * START_SPEED / g->speed * rnd(g, 0.7f, 1.3f); }

    for (int i = 0; i < MAX_RINGS; i++) {
        Ring *r = &g->rings[i];
        if (!r->on) continue;
        float before = r->x - old_x;
        r->x -= g->speed * dt;
        // Fly through the middle: the ring crosses the plane while the plane is inside it
        if (!r->taken && before >= 0 && r->x - g->x < 0) {
            if (fabsf(r->y - g->y) < RING_RADIUS) {
                r->taken = true;
                g->combo++;
                g->score += 10 * (g->combo < 5 ? g->combo : 5);
                g->got_ring = true;
                sparks(g, r->x, r->y, 10);
            } else {
                g->combo = 0;
            }
        }
        if (r->x < -80) r->on = false;
    }
    for (int i = 0; i < MAX_STORMS && g->mode == PLAYING; i++) {
        Storm *s = &g->storms[i];
        if (!s->on) continue;
        s->x -= g->speed * 1.1f * dt;
        s->bob += dt * 2;
        float dx = s->x - g->x, dy = s->y + sinf(s->bob) * 10 - g->y, reach = s->r * 0.85f + PLANE_RADIUS;
        if (g->safe <= 0 && dx * dx + dy * dy < reach * reach) hit(g);
        if (s->x < -100) s->on = false;
    }
}
