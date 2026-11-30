#include "state.h"
#include "sfx.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

Game g;

float clampf(float v, float a, float b) {
  if (v < a) return a;
  if (v > b) return b;
  return v;
}

float ang_diff(float a, float b) {
  return atan2f(sinf(a - b), cosf(a - b));
}

float heading_to(float x, float y, float tx, float ty) {
  return atan2f(tx - x, -(ty - y));
}

float steer_toward(float current, float desired, float rate, float dt) {
  float diff = ang_diff(desired, current);
  float max = rate * dt;
  return current + clampf(diff, -max, max);
}

V2 v_forward(void) {
  V2 f;
  f.x = sinf(g.jet.heading);
  f.y = -cosf(g.jet.heading);
  return f;
}

V2 v_right(void) {
  V2 r;
  r.x = cosf(g.jet.heading);
  r.y = sinf(g.jet.heading);
  return r;
}

float dist_bandit(void) {
  float dx = g.bandit.x - g.jet.x;
  float dy = g.bandit.y - g.jet.y;
  return sqrtf(dx * dx + dy * dy);
}

Tri tri_verts(void) {
  V2 f = v_forward();
  V2 r = v_right();
  float spread = tanf(HALF_TRI) * RANGE_TRI;
  Tri t;
  t.ax = g.jet.x;
  t.ay = g.jet.y;
  t.bx = g.jet.x + f.x * RANGE_TRI + r.x * spread;
  t.by = g.jet.y + f.y * RANGE_TRI + r.y * spread;
  t.cx = g.jet.x + f.x * RANGE_TRI - r.x * spread;
  t.cy = g.jet.y + f.y * RANGE_TRI - r.y * spread;
  return t;
}

static int swept_over(float prev, float next, float aim) {
  float delta = ang_diff(next, prev);
  float to_aim = ang_diff(aim, prev);
  if (delta < 0) delta += 6.28318530718f;
  if (to_aim < 0) to_aim += 6.28318530718f;
  return to_aim <= delta + 0.04f;
}

static const char *BEST_PATH = "radar-best.txt";

static void load_best(void) {
  FILE *f = fopen(BEST_PATH, "r");
  int n = 0;
  if (!f) return;
  if (fscanf(f, "%d", &n) == 1 && n > 0) g.best = n;
  fclose(f);
}

static void save_best(void) {
  FILE *f = fopen(BEST_PATH, "w");
  if (!f) return;
  fprintf(f, "%d\n", g.best);
  fclose(f);
}

static void push_ghost(float x, float y) {
  if (g.ghost_n >= MAX_GHOST) {
    memmove(&g.ghosts[0], &g.ghosts[1], (size_t)(MAX_GHOST - 1) * sizeof(Ghost));
    g.ghost_n = MAX_GHOST - 1;
  }
  g.ghosts[g.ghost_n].x = x;
  g.ghosts[g.ghost_n].y = y;
  g.ghosts[g.ghost_n].life = 0.5f;
  g.ghost_n += 1;
}

static void push_part(float x, float y, float vx, float vy, float life) {
  Particle *p;
  if (g.part_n >= MAX_PART) {
    memmove(&g.parts[0], &g.parts[1], (size_t)(MAX_PART - 1) * sizeof(Particle));
    g.part_n = MAX_PART - 1;
  }
  p = &g.parts[g.part_n++];
  p->x = x;
  p->y = y;
  p->vx = vx;
  p->vy = vy;
  p->life = life;
  p->max = 0.6f;
}

static V2 place_bandit(void) {
  int i;
  for (i = 0; i < 16; i++) {
    float x = 48.0f + ((float)rand() / (float)RAND_MAX) * (FIELD_W - 96.0f);
    float y = 48.0f + ((float)rand() / (float)RAND_MAX) * (FIELD_H - 96.0f);
    float dx = x - g.jet.x;
    float dy = y - g.jet.y;
    if (sqrtf(dx * dx + dy * dy) > 160.0f) {
      V2 p;
      p.x = x;
      p.y = y;
      return p;
    }
  }
  return (V2){120.0f, 90.0f};
}

static void relocate(int sound) {
  V2 p;
  push_ghost(g.bandit.x, g.bandit.y);
  p = place_bandit();
  g.bandit = p;
  g.jump = JUMP_EVERY;
  g.seeker_hold = 0;
  if (sound) sfx_jump();
}

static void burst(float x, float y) {
  int n = 18;
  int i;
  for (i = 0; i < n; i++) {
    float a = ((float)i / (float)n) * 6.28318530718f + ((float)rand() / (float)RAND_MAX) * 0.2f;
    float sp = 40.0f + ((float)rand() / (float)RAND_MAX) * 140.0f;
    float life = 0.35f + ((float)rand() / (float)RAND_MAX) * 0.25f;
    push_part(x, y, cosf(a) * sp, sinf(a) * sp, life);
  }
}

static int in_triangle(void) {
  Tri t = tri_verts();
  float px = g.bandit.x;
  float py = g.bandit.y;
  float v0x = t.cx - t.ax;
  float v0y = t.cy - t.ay;
  float v1x = t.bx - t.ax;
  float v1y = t.by - t.ay;
  float v2x = px - t.ax;
  float v2y = py - t.ay;
  float dot00 = v0x * v0x + v0y * v0y;
  float dot01 = v0x * v1x + v0y * v1y;
  float dot02 = v0x * v2x + v0y * v2y;
  float dot11 = v1x * v1x + v1y * v1y;
  float dot12 = v1x * v2x + v1y * v2y;
  float denom = dot00 * dot11 - dot01 * dot01;
  float inv, u, v;
  if (fabsf(denom) < 1e-6f) return 0;
  inv = 1.0f / denom;
  u = (dot11 * dot02 - dot01 * dot12) * inv;
  v = (dot00 * dot12 - dot01 * dot02) * inv;
  return u >= 0 && v >= 0 && u + v <= 1.0f;
}

static int radar_on(void) {
  if (g.mode == RADAR_TRIANGLE) return in_triangle();
  if (g.mode == RADAR_CIRCLE) return dist_bandit() <= RANGE_CIR;
  return g.seeker_hold;
}

static int outward(void) {
  V2 f = v_forward();
  if (g.jet.x < 72 && f.x < 0.05f) return 1;
  if (g.jet.x > FIELD_W - 72 && f.x > -0.05f) return 1;
  if (g.jet.y < 64 && f.y < 0.05f) return 1;
  if (g.jet.y > FIELD_H - 64 && f.y > -0.05f) return 1;
  return 0;
}

static void step(float dt) {
  int see;
  V2 f;
  g.time += dt;
  g.chirp_cd = clampf(g.chirp_cd - dt, 0, 10);
  if (g.chirp_cd < 0) g.chirp_cd = 0;
  g.pulse -= dt * 1.35f;
  if (g.pulse < 0) g.pulse = 0;
  g.banner_life -= dt;
  if (g.banner_life < 0) g.banner_life = 0;

  g.jump -= dt;
  if (g.jump <= 0) relocate(1);

  if (g.mode == RADAR_SEEKER) {
    float aim = heading_to(g.jet.x, g.jet.y, g.bandit.x, g.bandit.y);
    int in_range = dist_bandit() <= RANGE_SEK;
    g.seeker_t += dt;
    if (!g.seeker_hold) {
      float prev = g.seeker_angle;
      int on_line;
      g.seeker_angle += SWEEP * dt;
      on_line = in_range && fabsf(ang_diff(aim, g.seeker_angle)) <= 0.14f;
      if (in_range && (on_line || swept_over(prev, g.seeker_angle, aim))) {
        g.seeker_hold = 1;
        g.seeker_angle = aim;
        g.pulse = 1;
        sfx_beep(1);
        g.seeker_t = 0;
      }
    } else if (!in_range) {
      g.seeker_hold = 0;
    } else {
      g.seeker_angle = aim;
    }
    if (g.seeker_t >= BEEP) {
      g.seeker_t -= BEEP;
      g.pulse = 1;
      sfx_beep(g.seeker_hold);
    }
  } else {
    g.seeker_hold = 0;
  }

  see = radar_on();
  if (see && !g.locked && g.mode != RADAR_SEEKER && g.chirp_cd == 0) {
    sfx_lock();
    g.chirp_cd = 0.35f;
  }
  g.locked = see;

  {
    float want = g.locked ? CHASE : CRUISE;
    float k = dt * 3.2f;
    if (k > 1) k = 1;
    g.jet.speed += (want - g.jet.speed) * k;
  }

  if (g.locked) {
    float desired = heading_to(g.jet.x, g.jet.y, g.bandit.x, g.bandit.y);
    g.jet.heading = steer_toward(g.jet.heading, desired, TURN_LOCK, dt);
  } else if (outward()) {
    float inward = heading_to(g.jet.x, g.jet.y, FIELD_W / 2.0f, FIELD_H / 2.0f);
    g.jet.heading = steer_toward(g.jet.heading, inward, TURN_EDGE, dt);
  } else {
    g.jet.heading += SEARCH_YAW * dt;
  }

  f = v_forward();
  g.jet.x = clampf(g.jet.x + f.x * g.jet.speed * dt, 16, FIELD_W - 16);
  g.jet.y = clampf(g.jet.y + f.y * g.jet.speed * dt, 16, FIELD_H - 16);

  if (g.locked && dist_bandit() <= HIT_R) {
    g.score += 1;
    if (g.score > g.best) {
      g.best = g.score;
      save_best();
    }
    snprintf(g.banner, sizeof g.banner, "SPLASH");
    g.banner_life = 0.9f;
    burst(g.bandit.x, g.bandit.y);
    sfx_splash();
    relocate(0);
    g.locked = 0;
  }

  g.trail_acc += dt;
  if (g.trail_acc > 0.045f) {
    g.trail_acc = 0;
    if (g.trail_n >= MAX_TRAIL) {
      memmove(&g.trail[0], &g.trail[1], (size_t)(MAX_TRAIL - 1) * sizeof(V2));
      g.trail_n = MAX_TRAIL - 1;
    }
    g.trail[g.trail_n].x = g.jet.x;
    g.trail[g.trail_n].y = g.jet.y;
    g.trail_n += 1;
  }

  {
    int i;
    for (i = 0; i < g.ghost_n; i++) g.ghosts[i].life -= dt;
    i = 0;
    while (i < g.ghost_n) {
      if (g.ghosts[i].life <= 0) {
        memmove(&g.ghosts[i], &g.ghosts[i + 1], (size_t)(g.ghost_n - i - 1) * sizeof(Ghost));
        g.ghost_n -= 1;
      } else {
        i += 1;
      }
    }
    for (i = 0; i < g.part_n; i++) {
      Particle *p = &g.parts[i];
      p->life -= dt;
      p->x += p->vx * dt;
      p->y += p->vy * dt;
      p->vx *= 1.0f - dt * 1.8f;
      p->vy *= 1.0f - dt * 1.8f;
    }
    i = 0;
    while (i < g.part_n) {
      if (g.parts[i].life <= 0) {
        memmove(&g.parts[i], &g.parts[i + 1], (size_t)(g.part_n - i - 1) * sizeof(Particle));
        g.part_n -= 1;
      } else {
        i += 1;
      }
    }
  }
}

void game_init(void) {
  memset(&g, 0, sizeof g);
  g.jet.x = 400;
  g.jet.y = 508;
  g.jet.heading = 0;
  g.jet.speed = CRUISE;
  g.bandit.x = 400;
  g.bandit.y = 268;
  g.mode = RADAR_TRIANGLE;
  g.jump = JUMP_EVERY;
  g.seeker_angle = -0.9f;
  g.seeker_t = 0.15f;
  srand((unsigned)time(NULL));
  load_best();
}

void game_shutdown(void) {}

void game_start(void) {
  g.running = 1;
}

void game_set_mode(RadarMode mode) {
  if (g.mode == mode) return;
  g.mode = mode;
  g.seeker_hold = 0;
  if (mode == RADAR_SEEKER) {
    g.seeker_t = 0;
    g.pulse = 0;
  }
}

void game_toggle_mute(void) {
  g.muted = !g.muted;
}

void game_frame(float dt) {
  int guard = 0;
  sfx_update(dt);
  if (!g.running) {
    g.time += dt;
    return;
  }
  if (dt > 0.05f) dt = 0.05f;
  g.acc += dt;
  while (g.acc >= STEP_DT && guard < 5) {
    step(STEP_DT);
    g.acc -= STEP_DT;
    guard += 1;
  }
  if (guard >= 5) g.acc = 0;
}

const Hud *game_hud(void) {
  static Hud hud;
  hud.mode = g.mode;
  hud.locked = g.locked;
  hud.score = g.score;
  hud.best = g.best;
  hud.jump = g.jump;
  hud.banner_on = g.banner_life > 0;
  hud.running = g.running;
  hud.muted = g.muted;
  return &hud;
}
