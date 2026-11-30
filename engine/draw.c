#include "state.h"

#include <math.h>
#include <stdio.h>

#include "raylib.h"

static Color COL_GREEN = {61, 255, 106, 255};
static Color COL_TEXT = {217, 255, 230, 255};
static Color COL_MUTED = {125, 154, 132, 255};
static Color COL_RED = {255, 42, 42, 255};

static const float JET[][2] = {
    {0, -18},     {1.5f, -12.5f}, {2.3f, -7},   {5.2f, -2.2f}, {12, 2.6f},
    {12.4f, 6.8f}, {7.6f, 7.6f},   {3.2f, 5.8f}, {2.5f, 8.6f},  {6.2f, 12.6f},
    {5.1f, 16.4f}, {1.6f, 14.2f},  {1.2f, 17.4f}, {0, 15.4f},   {-1.2f, 17.4f},
    {-1.6f, 14.2f}, {-5.1f, 16.4f}, {-6.2f, 12.6f}, {-2.5f, 8.6f}, {-3.2f, 5.8f},
    {-7.6f, 7.6f}, {-12.4f, 6.8f}, {-12, 2.6f}, {-5.2f, -2.2f}, {-2.3f, -7},
    {-1.5f, -12.5f},
};
static const int JET_N = 26;

static Vector2 xform(float ox, float oy, float lx, float ly) {
  float c = cosf(g.jet.heading);
  float s = sinf(g.jet.heading);
  Vector2 p;
  p.x = ox + g.jet.x + lx * c - ly * s;
  p.y = oy + g.jet.y + lx * s + ly * c;
  return p;
}

static Vector2 field(int ox, int oy, float x, float y) {
  Vector2 p;
  p.x = (float)ox + x;
  p.y = (float)oy + y;
  return p;
}

static void draw_corner(int x, int y, int sx, int sy) {
  int s = 16;
  DrawLineEx((Vector2){(float)x, (float)(y + sy * s)}, (Vector2){(float)x, (float)y}, 1.25f, COL_GREEN);
  DrawLineEx((Vector2){(float)x, (float)y}, (Vector2){(float)(x + sx * s), (float)y}, 1.25f, COL_GREEN);
}

static void draw_grid(int ox, int oy) {
  int x, y;
  Color line = {61, 255, 106, 41};
  for (x = 0; x <= FIELD_W; x += 40) {
    DrawLine(ox + x, oy, ox + x, oy + FIELD_H, line);
  }
  for (y = 0; y <= FIELD_H; y += 40) {
    DrawLine(ox, oy + y, ox + FIELD_W, oy + y, line);
  }
}

static void draw_dashed_circle(int ox, int oy, float radius, Color color) {
  float dash = 5.0f;
  float gap = 7.0f;
  float period = dash + gap;
  float off = fmodf(g.time * 28.0f, period);
  float a;
  if (off < 0) off += period;
  for (a = 0; a < 6.28318530718f; a += 0.045f) {
    float along = a * radius + off;
    float m = fmodf(along, period);
    Vector2 p0, p1;
    if (m < 0) m += period;
    if (m >= dash) continue;
    p0 = field(ox, oy, g.jet.x + cosf(a) * radius, g.jet.y + sinf(a) * radius);
    p1 = field(ox, oy, g.jet.x + cosf(a + 0.045f) * radius, g.jet.y + sinf(a + 0.045f) * radius);
    DrawLineEx(p0, p1, 1.25f, color);
  }
}

static void draw_radar(int ox, int oy) {
  if (g.mode == RADAR_TRIANGLE) {
    Tri t = tri_verts();
    Vector2 a = field(ox, oy, t.ax, t.ay);
    Vector2 b = field(ox, oy, t.bx, t.by);
    Vector2 c = field(ox, oy, t.cx, t.cy);
    Color fill = {61, 255, 106, g.locked ? 41 : 18};
    Color edge = g.locked ? COL_GREEN : (Color){61, 255, 106, 140};
    V2 f, r;
    float sweep, cs, sn, dx, dy;
    DrawTriangle(a, b, c, fill);
    DrawLineEx(a, b, 1.25f, edge);
    DrawLineEx(b, c, 1.25f, edge);
    DrawLineEx(c, a, 1.25f, edge);
    sweep = sinf(g.time * 1.7f) * HALF_TRI;
    f = v_forward();
    r = v_right();
    cs = cosf(sweep);
    sn = sinf(sweep);
    dx = f.x * cs + r.x * sn;
    dy = f.y * cs + r.y * sn;
    DrawLineEx(a, field(ox, oy, g.jet.x + dx * RANGE_TRI, g.jet.y + dy * RANGE_TRI), 1.25f,
               (Color){61, 255, 106, 89});
    DrawText("TRI  500", ox + 36, oy + FIELD_H - 34, 16, COL_MUTED);
  } else if (g.mode == RADAR_CIRCLE) {
    Vector2 c = field(ox, oy, g.jet.x, g.jet.y);
    Color fill = {61, 255, 106, g.locked ? 31 : 13};
    Color edge = g.locked ? COL_GREEN : (Color){61, 255, 106, 178};
    DrawCircleV(c, RANGE_CIR, fill);
    draw_dashed_circle(ox, oy, RANGE_CIR, edge);
    DrawCircleLines((int)c.x, (int)c.y, RANGE_CIR * 0.5f, (Color){61, 255, 106, 64});
    DrawText("CIR  150", ox + 36, oy + FIELD_H - 34, 16, COL_MUTED);
  } else {
    float fx = sinf(g.seeker_angle);
    float fy = -cosf(g.seeker_angle);
    float alpha = 0.28f + 0.72f * g.pulse;
    float ex = g.jet.x + fx * RANGE_SEK;
    float ey = g.jet.y + fy * RANGE_SEK;
    float px = -fy;
    float py = fx;
    unsigned char a = (unsigned char)(clampf(alpha, 0, 1) * 255.0f);
    Color line = {61, 255, 106, a};
    char label[32];
    float next = g.mode == RADAR_SEEKER ? clampf(BEEP - g.seeker_t, 0, BEEP) : BEEP;
    DrawLineEx(field(ox, oy, g.jet.x, g.jet.y), field(ox, oy, ex, ey), g.locked ? 2.25f : 1.5f, line);
    DrawLineEx(field(ox, oy, ex - px * 7, ey - py * 7), field(ox, oy, ex + px * 7, ey + py * 7),
               g.locked ? 2.25f : 1.5f, line);
    snprintf(label, sizeof label, "SEK  %.1fs", next);
    DrawText(label, ox + 36, oy + FIELD_H - 34, 16, COL_MUTED);
  }
}

static void draw_jet(int ox, int oy) {
  int i;
  Vector2 center = xform((float)ox, (float)oy, 0, 2);
  Vector2 outline[26];
  for (i = 0; i < g.trail_n; i++) {
    unsigned char a = (unsigned char)(((i + 1) / (float)g.trail_n) * 0.35f * 255.0f);
    DrawRectangle((int)(ox + g.trail[i].x - 1.5f), (int)(oy + g.trail[i].y - 1.5f), 3, 3,
                  (Color){61, 255, 106, a});
  }
  for (i = 0; i < JET_N; i++) {
    Vector2 a = xform((float)ox, (float)oy, JET[i][0], JET[i][1]);
    Vector2 b = xform((float)ox, (float)oy, JET[(i + 1) % JET_N][0], JET[(i + 1) % JET_N][1]);
    DrawTriangle(center, a, b, COL_GREEN);
    outline[i] = a;
  }
  {
    static const float IN[][2] = {{0, 2}, {1.15f, 8}, {0.9f, 16.2f}, {-0.9f, 16.2f}, {-1.15f, 8}};
    Vector2 ic = xform((float)ox, (float)oy, 0, 8);
    for (i = 0; i < 5; i++) {
      Vector2 a = xform((float)ox, (float)oy, IN[i][0], IN[i][1]);
      Vector2 b = xform((float)ox, (float)oy, IN[(i + 1) % 5][0], IN[(i + 1) % 5][1]);
      DrawTriangle(ic, a, b, COL_TEXT);
    }
  }
  for (i = 0; i < 10; i++) {
    float a0 = (float)i / 10.0f * 6.28318530718f;
    float a1 = (float)(i + 1) / 10.0f * 6.28318530718f;
    Vector2 c = xform((float)ox, (float)oy, 0, -8.2f);
    Vector2 p0 = xform((float)ox, (float)oy, cosf(a0) * 1.45f, -8.2f + sinf(a0) * 3.1f);
    Vector2 p1 = xform((float)ox, (float)oy, cosf(a1) * 1.45f, -8.2f + sinf(a1) * 3.1f);
    DrawTriangle(c, p0, p1, BLACK);
  }
  if (g.locked) {
    Vector2 p0 = xform((float)ox, (float)oy, -1.1f, 15.2f);
    Vector2 p1 = xform((float)ox, (float)oy, 1.1f, 15.2f);
    Vector2 p2 = xform((float)ox, (float)oy, 1.1f, 18.4f);
    Vector2 p3 = xform((float)ox, (float)oy, -1.1f, 18.4f);
    DrawTriangle(p0, p1, p2, COL_TEXT);
    DrawTriangle(p0, p2, p3, COL_TEXT);
  }
  for (i = 0; i < JET_N; i++) {
    DrawLineEx(outline[i], outline[(i + 1) % JET_N], 1.0f, COL_TEXT);
  }
}

static void draw_bandit(int ox, int oy) {
  int i;
  float frac = clampf(g.jump / JUMP_EVERY, 0, 1);
  Vector2 c = field(ox, oy, g.bandit.x, g.bandit.y);
  for (i = 0; i < g.ghost_n; i++) {
    float life = g.ghosts[i].life;
    float rad = 4.0f + (0.5f - life) * 26.0f;
    unsigned char a = (unsigned char)(clampf(life, 0, 1) * 255.0f);
    DrawCircleLines((int)(ox + g.ghosts[i].x), (int)(oy + g.ghosts[i].y), rad, (Color){255, 42, 42, a});
  }
  DrawRing(c, 13.0f, 14.2f, -90.0f, -90.0f + frac * 360.0f, 32, (Color){255, 42, 42, 191});
  DrawCircleV(c, 5, COL_RED);
  if (g.locked) {
    DrawRectangleLines((int)c.x - 8, (int)c.y - 8, 16, 16, COL_GREEN);
  }
}

static void draw_parts(int ox, int oy) {
  int i;
  for (i = 0; i < g.part_n; i++) {
    float a = clampf(g.parts[i].life / g.parts[i].max, 0, 1);
    DrawRectangle((int)(ox + g.parts[i].x - 1.5f), (int)(oy + g.parts[i].y - 1.5f), 3, 3,
                  (Color){61, 255, 106, (unsigned char)(a * 255.0f)});
  }
}

static void draw_field_hud(int ox, int oy) {
  const char *state = g.locked ? "LOCK" : "SEARCH";
  char jump[32];
  int m = 12;
  snprintf(jump, sizeof jump, "JUMP %.1f", g.jump > 0 ? g.jump : 0);
  DrawText(state, ox + 36, oy + 12, 18, g.locked ? COL_GREEN : COL_MUTED);
  DrawText(jump, ox + FIELD_W - 36 - MeasureText(jump, 18), oy + 12, 18, COL_TEXT);
  if (g.banner_life > 0) {
    float a = clampf(g.banner_life / 0.25f, 0, 1);
    int tw = MeasureText("SPLASH", 42);
    DrawText("SPLASH", ox + FIELD_W / 2 - tw / 2, oy + FIELD_H / 2 - 28, 42,
             (Color){61, 255, 106, (unsigned char)(a * 255.0f)});
  }
  draw_corner(ox + m, oy + m, 1, 1);
  draw_corner(ox + FIELD_W - m, oy + m, -1, 1);
  draw_corner(ox + m, oy + FIELD_H - m, 1, -1);
  draw_corner(ox + FIELD_W - m, oy + FIELD_H - m, -1, -1);
}

void game_draw_field(int ox, int oy) {
  BeginScissorMode(ox, oy, FIELD_W, FIELD_H);
  DrawRectangle(ox, oy, FIELD_W, FIELD_H, BLACK);
  draw_grid(ox, oy);
  draw_radar(ox, oy);
  draw_parts(ox, oy);
  draw_bandit(ox, oy);
  draw_jet(ox, oy);
  draw_field_hud(ox, oy);
  EndScissorMode();
}
