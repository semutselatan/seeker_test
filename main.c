#include "engine/game.h"
#include "engine/sfx.h"

#include <stdio.h>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#define NOGDI
#define NOUSER
#endif
#include "raylib.h"

#define TOP_H 56
#define MID_H 70
#define BOT_H 78
#define SCOPE_W 800
#define SCOPE_H 600
#define WIN_W SCOPE_W
#define WIN_H (TOP_H + MID_H + SCOPE_H + BOT_H)

#define COL_BG    CLITERAL(Color){0, 0, 0, 255}
#define COL_PANEL CLITERAL(Color){12, 16, 13, 255}
#define COL_LINE  CLITERAL(Color){28, 61, 40, 255}
#define COL_FG    CLITERAL(Color){217, 255, 230, 255}
#define COL_MUTED CLITERAL(Color){125, 154, 132, 255}
#define COL_GREEN CLITERAL(Color){61, 255, 106, 255}
#define COL_INK   CLITERAL(Color){0, 0, 0, 255}

static Rectangle engage_rect(void) {
  return (Rectangle){16, (float)TOP_H + 28, (float)WIN_W - 32, 36};
}

static Rectangle mode_rect(int i) {
  float gap = 8;
  float margin = 12;
  float w = (WIN_W - margin * 2 - gap * 2) / 3.0f;
  float y = (float)TOP_H + MID_H + SCOPE_H + 8;
  return (Rectangle){margin + (w + gap) * (float)i, y, w, 62};
}

static Rectangle mute_rect(void) {
  return (Rectangle){(float)WIN_W - 56, 8, 40, 40};
}

static void format_score(char *num, int value) {
  if (value < 0) value = 0;
  if (value > 99) {
    num[0] = '9';
    num[1] = '9';
    num[2] = '+';
    num[3] = 0;
    return;
  }
  num[0] = (char)('0' + value / 10);
  num[1] = (char)('0' + value % 10);
  num[2] = 0;
}

static void draw_score(const char *label, int value, int x, int hot) {
  char num[8];
  int tw;
  format_score(num, value);
  DrawText(label, x, 8, 12, COL_MUTED);
  tw = MeasureText(num, 22);
  DrawText(num, x + 52 - tw, 24, 22, hot ? COL_GREEN : COL_FG);
}

static const char *status_line(const Hud *hud) {
  if (!hud->running) return "No stick. It chases only when the contact is inside the radar you pick.";
  if (hud->banner_on) return "Splash. Contact jumped.";
  if (hud->locked) return "Lock. The jet is turning onto the contact.";
  return "Search. The contact is outside this radar.";
}

static void draw_button(Rectangle r, const char *title, const char *detail, const char *key, int on) {
  Color fill = on ? COL_GREEN : COL_PANEL;
  Color ink = on ? COL_INK : COL_FG;
  Color sub = on ? (Color){0, 0, 0, 210} : COL_MUTED;
  DrawRectangleRec(r, fill);
  DrawRectangleLinesEx(r, 1, on ? COL_GREEN : COL_LINE);
  DrawText(title, (int)r.x + 8, (int)r.y + 8, 16, ink);
  DrawText(key, (int)(r.x + r.width - 18), (int)r.y + 8, 14, sub);
  DrawText(detail, (int)r.x + 8, (int)r.y + 32, 12, sub);
}

int main(void) {
  const Hud *hud;
  SetConfigFlags(FLAG_VSYNC_HINT);
  InitWindow(WIN_W, WIN_H, "Radar Test");
  InitAudioDevice();
  SetTargetFPS(60);
  game_init();
  sfx_init();

  while (!WindowShouldClose()) {
    Vector2 mouse = GetMousePosition();
    float dt = GetFrameTime();
    int i;

    if (IsKeyPressed(KEY_ONE)) game_set_mode(RADAR_TRIANGLE);
    if (IsKeyPressed(KEY_TWO)) game_set_mode(RADAR_CIRCLE);
    if (IsKeyPressed(KEY_THREE)) game_set_mode(RADAR_SEEKER);
    if (IsKeyPressed(KEY_M)) game_toggle_mute();
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(mouse, mute_rect())) {
      game_toggle_mute();
    }

    hud = game_hud();
    if (!hud->running) {
      if ((IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(mouse, engage_rect())) ||
          IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
        game_start();
      }
    }
    for (i = 0; i < 3; i++) {
      if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(mouse, mode_rect(i))) {
        game_set_mode((RadarMode)i);
      }
    }

    game_frame(dt);
    hud = game_hud();

    BeginDrawing();
    ClearBackground(COL_BG);
    DrawText("Radar Test", 16, 16, 28, COL_FG);
    draw_score("SPLASH", hud->score, WIN_W - 230, hud->banner_on);
    draw_score("BEST", hud->best, WIN_W - 140, 0);
    DrawRectangleRec(mute_rect(), COL_PANEL);
    DrawRectangleLinesEx(mute_rect(), 1, COL_LINE);
    DrawText(hud->muted ? "x" : "M", (int)mute_rect().x + 14, (int)mute_rect().y + 10, 20,
             hud->muted ? COL_MUTED : COL_FG);

    DrawText(status_line(hud), 16, TOP_H + 4, 14, COL_MUTED);
    if (!hud->running) {
      Rectangle er = engage_rect();
      DrawRectangleRec(er, COL_GREEN);
      DrawText("ENGAGE", WIN_W / 2 - MeasureText("ENGAGE", 20) / 2, (int)er.y + 8, 20, COL_INK);
    } else {
      char line[64];
      const char *tag = hud->locked ? "LOCK" : "SEARCH";
      snprintf(line, sizeof line, "%s  /  JUMP %.1fs", tag, hud->jump > 0 ? hud->jump : 0);
      DrawText(line, 16, TOP_H + 36, 16, hud->locked ? COL_GREEN : COL_MUTED);
    }

    game_draw_field(0, TOP_H + MID_H);

    draw_button(mode_rect(0), "TRIANGLE", "Long range, nose only", "1", hud->mode == RADAR_TRIANGLE);
    draw_button(mode_rect(1), "CIRCLE", "Short, all around", "2", hud->mode == RADAR_CIRCLE);
    draw_button(mode_rect(2), "SEEKER", "Beep line every second", "3", hud->mode == RADAR_SEEKER);
    EndDrawing();
  }

  sfx_shutdown();
  game_shutdown();
  CloseAudioDevice();
  CloseWindow();
  return 0;
}