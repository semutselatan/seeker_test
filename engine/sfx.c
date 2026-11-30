#include "sfx.h"
#include "state.h"

#include <math.h>
#include <string.h>

#include "raylib.h"

#define TONE_Q 8
#define SLOT_N 8

typedef struct {
  float wait;
  float freq;
  float dur;
  float gain;
  float slide;
  int kind;
  int on;
} Tone;

typedef struct {
  Sound snd;
  int used;
} Slot;

static Tone queue[TONE_Q];
static Slot slots[SLOT_N];
static int slot_i;
static int ready;

static void enqueue(float freq, float dur, int kind, float gain, float slide, float delay) {
  int i;
  if (g.muted) return;
  for (i = 0; i < TONE_Q; i++) {
    if (!queue[i].on) {
      queue[i].on = 1;
      queue[i].wait = delay;
      queue[i].freq = freq;
      queue[i].dur = dur;
      queue[i].kind = kind;
      queue[i].gain = gain;
      queue[i].slide = slide;
      return;
    }
  }
}

static void emit_now(const Tone *tn) {
  int rate = 44100;
  int n;
  int i;
  short *buf;
  float phase = 0;
  float f0;
  float f1;
  Wave wave;
  Sound snd;
  Slot *slot;

  if (!ready || !IsAudioDeviceReady()) return;
  n = (int)(tn->dur * (float)rate);
  if (n < 8) n = 8;
  buf = MemAlloc((unsigned)n * sizeof(short));
  if (!buf) return;
  f0 = tn->freq;
  f1 = f0 + tn->slide;
  if (f1 < 48.0f) f1 = 48.0f;
  for (i = 0; i < n; i++) {
    float u = (float)i / (float)n;
    float f = f0;
    float p, s, env, tsec, tail, amp;
    int v;
    if (tn->slide != 0 && f0 > 1.0f) f = f0 * expf(logf(f1 / f0) * u);
    p = phase - floorf(phase);
    if (tn->kind == 0) s = p < 0.5f ? 1.0f : -1.0f;
    else if (tn->kind == 1) s = 2.0f * p - 1.0f;
    else s = p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p;
    tsec = u * tn->dur;
    env = 1.0f;
    if (tsec < 0.012f) env = tsec / 0.012f;
    tail = tn->dur - tsec;
    if (tail < tn->dur * 0.65f) {
      float k = tail / (tn->dur * 0.65f);
      if (k < env) env = k;
    }
    if (env < 0) env = 0;
    amp = env * tn->gain * 0.32f * 28000.0f;
    v = (int)(s * amp);
    if (v > 32767) v = 32767;
    if (v < -32767) v = -32767;
    buf[i] = (short)v;
    phase += f / (float)rate;
  }

  memset(&wave, 0, sizeof wave);
  wave.frameCount = (unsigned)n;
  wave.sampleRate = (unsigned)rate;
  wave.sampleSize = 16;
  wave.channels = 1;
  wave.data = buf;
  snd = LoadSoundFromWave(wave);
  UnloadWave(wave);

  slot = &slots[slot_i];
  slot_i = (slot_i + 1) % SLOT_N;
  if (slot->used) {
    StopSound(slot->snd);
    UnloadSound(slot->snd);
  }
  slot->snd = snd;
  slot->used = 1;
  PlaySound(slot->snd);
}

void sfx_init(void) {
  memset(queue, 0, sizeof queue);
  memset(slots, 0, sizeof slots);
  ready = IsAudioDeviceReady();
}

void sfx_shutdown(void) {
  int i;
  for (i = 0; i < SLOT_N; i++) {
    if (slots[i].used) UnloadSound(slots[i].snd);
    slots[i].used = 0;
  }
  ready = 0;
}

void sfx_update(float dt) {
  int i;
  if (g.muted) {
    memset(queue, 0, sizeof queue);
    return;
  }
  for (i = 0; i < TONE_Q; i++) {
    if (!queue[i].on) continue;
    queue[i].wait -= dt;
    if (queue[i].wait <= 0) {
      emit_now(&queue[i]);
      queue[i].on = 0;
    }
  }
}

void sfx_beep(int contact) {
  if (contact) {
    enqueue(1040, 0.06f, 0, 0.07f, 0, 0);
    enqueue(1420, 0.07f, 0, 0.06f, 0, 0.09f);
  } else {
    enqueue(640, 0.055f, 0, 0.04f, 0, 0);
  }
}

void sfx_lock(void) {
  enqueue(520, 0.08f, 1, 0.045f, 380, 0);
}

void sfx_splash(void) {
  enqueue(220, 0.16f, 1, 0.07f, -140, 0);
  enqueue(880, 0.09f, 0, 0.05f, 0, 0);
}

void sfx_jump(void) {
  enqueue(180, 0.12f, 2, 0.055f, -90, 0);
}
