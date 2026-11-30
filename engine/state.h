#ifndef STATE_H
#define STATE_H

#include "game.h"
#include "tune.h"

typedef struct {
  float x, y;
} V2;

typedef struct {
  float x, y, life;
} Ghost;

typedef struct {
  float x, y, vx, vy, life, max;
} Particle;

typedef struct {
  float x, y, heading, speed;
} Jet;

typedef struct {
  Jet jet;
  V2 bandit;
  RadarMode mode;
  int running;
  int locked;
  int score;
  int best;
  int muted;
  float jump;
  float time;
  float acc;
  float seeker_angle;
  float seeker_t;
  int seeker_hold;
  float pulse;
  char banner[16];
  float banner_life;
  float chirp_cd;
  Ghost ghosts[MAX_GHOST];
  int ghost_n;
  V2 trail[MAX_TRAIL];
  int trail_n;
  float trail_acc;
  Particle parts[MAX_PART];
  int part_n;
} Game;

extern Game g;

float clampf(float v, float a, float b);
float ang_diff(float a, float b);
float heading_to(float x, float y, float tx, float ty);
float steer_toward(float current, float desired, float rate, float dt);
V2 v_forward(void);
V2 v_right(void);
float dist_bandit(void);

typedef struct {
  float ax, ay, bx, by, cx, cy;
} Tri;

Tri tri_verts(void);

#endif
