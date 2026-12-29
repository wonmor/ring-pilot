// The rules of the game. No Vita code here, so it can be tested on any computer.
#pragma once
#include <stdbool.h>

// Change these to change how the game feels.
#define SCREEN_W 960
#define SCREEN_H 544
#define GROUND_Y 500
#define PLANE_SPEED 380.0f     // pixels per second
#define START_SPEED 260.0f     // how fast the world comes at you
#define MAX_SPEED 620.0f
#define SPEED_GAIN 5.0f        // extra speed every second
#define RING_EVERY 1.25f       // seconds between rings
#define STORM_EVERY 1.7f       // seconds between storm clouds
#define HARDER_AFTER 45.0f     // seconds until there are twice as many storms
#define RING_RADIUS 44.0f
#define PLANE_RADIUS 15.0f
#define SHIELDS 3
#define SAFE_TIME 1.6f         // seconds you cannot be hit after a hit

#define MAX_RINGS 12
#define MAX_STORMS 24
#define MAX_SPARKS 64

typedef enum { TITLE, PLAYING, PAUSED, GAME_OVER } Mode;
typedef struct { bool on, taken; float x, y; } Ring;
typedef struct { bool on; float x, y, r, bob; } Storm;
typedef struct { float x, y, vx, vy, life; } Spark;
typedef struct { float x, y; bool start, pause; } Input;   // x and y from -1 to 1
typedef struct {
    Mode mode;
    float x, y, tilt, speed, time, distance, safe, ring_in, storm_in;
    int score, best, combo, shields;
    bool new_best;
    Ring rings[MAX_RINGS];
    Storm storms[MAX_STORMS];
    Spark sparks[MAX_SPARKS];
    unsigned seed;
    // Things that happened this frame, for sound
    bool got_ring, got_hit, ended;
} Game;

void game_init(Game *g, unsigned seed, int best);
void game_update(Game *g, Input in, float dt);
