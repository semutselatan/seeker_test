#ifndef GAME_H
#define GAME_H

typedef enum { RADAR_TRIANGLE = 0, RADAR_CIRCLE = 1, RADAR_SEEKER = 2 } RadarMode;

typedef struct {
  RadarMode mode;
  int locked;
  int score;
  int best;
  float jump;
  int banner_on;
  int running;
  int muted;
} Hud;

void game_init(void);
void game_shutdown(void);
void game_start(void);
void game_set_mode(RadarMode mode);
void game_toggle_mute(void);
void game_frame(float dt);
const Hud *game_hud(void);
void game_draw_field(int ox, int oy);

#endif
