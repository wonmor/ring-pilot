#include "../src/game.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

static const float DT = 1 / 60.0f;
static Game fresh(unsigned seed) {
    Game g;
    game_init(&g, seed, 0);
    assert(g.mode == TITLE);
    game_update(&g, (Input){.start = true}, DT);
    assert(g.mode == PLAYING && g.shields == SHIELDS && g.score == 0);
    g.ring_in = g.storm_in = 1e9f;
    return g;
}

int main(void) {
    Game g = fresh(1);
    // Rings: a hit scores and builds the combo, a miss ends it
    for (int n = 1; n <= 6; n++) {
        g.rings[0] = (Ring){true, false, g.x + 5, g.y};
        int before = g.score;
        for (int i = 0; i < 3; i++) game_update(&g, (Input){0}, DT);
        assert(g.combo == n && g.score - before == 10 * (n < 5 ? n : 5));
    }
    g.rings[0] = (Ring){true, false, g.x + 5, g.y + RING_RADIUS + 5};
    for (int i = 0; i < 3; i++) game_update(&g, (Input){0}, DT);
    assert(g.combo == 0);

    // Moving forward into a ring counts too
    g.rings[0] = (Ring){true, false, g.x + 1, g.y};
    game_update(&g, (Input){.x = 1}, DT);
    assert(g.combo == 1);

    // Storms: one hit each, a safe moment after, then the end
    g = fresh(2);
    g.score = 70;
    for (int n = 1; n <= SHIELDS; n++) {
        g.safe = 0;
        g.storms[0] = (Storm){true, g.x, g.y, 40, 0};
        g.storms[1] = (Storm){true, g.x, g.y, 40, 0};
        game_update(&g, (Input){0}, DT);
        assert(g.got_hit && g.shields == SHIELDS - n);
    }
    assert(g.mode == GAME_OVER && g.ended && g.best == 70 && g.new_best);
    game_update(&g, (Input){.start = true}, DT);
    assert(g.mode == PLAYING && g.score == 0 && g.best == 70);

    // Pause stops everything
    game_update(&g, (Input){.pause = true}, DT);
    float d = g.distance;
    game_update(&g, (Input){.x = 1}, DT);
    assert(g.mode == PAUSED && g.distance == d);
    game_update(&g, (Input){.pause = true}, DT);
    assert(g.mode == PLAYING);

    // Simple pilots, 200 games each: a careful one should do far better than one who does nothing
    double idle = 0, careful = 0, seconds = 0;
    for (int seed = 1; seed <= 200; seed++)
        for (int kind = 0; kind < 2; kind++) {
            game_init(&g, seed * 7919u, 0);
            game_update(&g, (Input){.start = true}, DT);
            float t = 0;
            while (g.mode == PLAYING && t < 180) {
                Input in = {0};
                if (kind) {
                    float want = 270, near = 1e9f, push = 0;
                    for (int i = 0; i < MAX_RINGS; i++)
                        if (g.rings[i].on && !g.rings[i].taken && g.rings[i].x > g.x && g.rings[i].x < near) near = g.rings[i].x, want = g.rings[i].y;
                    for (int i = 0; i < MAX_STORMS; i++) {
                        float dx = g.storms[i].x - g.x, dy = g.y - g.storms[i].y;
                        if (g.storms[i].on && dx > -60 && dx < 230 && fabsf(dy) < g.storms[i].r + 45) push = dy >= 0 ? 1 : -1;
                    }
                    in.y = push ? push : (want - g.y) / 30;
                }
                game_update(&g, in, DT);
                assert(isfinite(g.x) && isfinite(g.y) && g.x >= 40 && g.y >= 40 && g.y <= GROUND_Y);
                t += DT;
            }
            if (kind) careful += g.score, seconds += t; else idle += g.score;
        }
    printf("average score: doing nothing %.0f, careful %.0f in %.0f s\n", idle / 200, careful / 200, seconds / 200);
    assert(careful > idle * 5);
    puts("all tests passed");
}
