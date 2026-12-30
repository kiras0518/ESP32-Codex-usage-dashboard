#pragma once
// The mascot: animation frames embedded from assets/mascot/frames.bin, plus
// small effects drawn from rectangles on a grid of s x s screen pixels.
#include "ui.h"
#include "mascot_frames.h"

// Draws the frame of `id` at time t (ms, loops) with its cell's top-left corner
// at (ox, oy). `dim` fades it towards the background.
void drawMascot(MascotAnimId id, uint32_t t, int ox, int oy, bool dim = false);
uint32_t mascotAnimMs(MascotAnimId id);
// One still frame (8-byte header + pixels, see scripts/build_mascot.py) for the
// settings page. False if no animation has that name.
bool mascotStill(const char* name, const uint8_t** data, size_t* len);

struct R8 {
  int8_t x, y, w, h;
};

inline void gr(const GuyFrame& f, int x, int y, int w, int h, uint16_t c) {
  spr.fillRect(f.ox + x * f.s, f.oy + y * f.s, w * f.s, h * f.s, c);
}

// Speech bubble with "!" or "?"
inline void bubble(const GuyFrame& f, int bx, int by, char ch) {
  gr(f, bx + 1, by, 8, 10, C_BUB);
  gr(f, bx, by + 1, 10, 8, C_BUB);
  gr(f, bx + 1, by + 10, 2, 2, C_BUB);
  static const R8 BANG[] = {{4, 2, 2, 4}, {4, 7, 2, 2}};
  static const R8 QUEST[] = {{4, 2, 2, 1}, {3, 3, 1, 1}, {6, 3, 1, 2}, {5, 5, 1, 1}, {4, 6, 1, 1}, {4, 8, 1, 1}};
  if (ch == '!') {
    for (const R8& r : BANG) gr(f, bx + r.x, by + r.y, r.w, r.h, C_BODY);
  } else {
    for (const R8& r : QUEST) gr(f, bx + r.x, by + r.y, r.w, r.h, C_BODY);
  }
}

// Thought bubble with three dots lighting up in turn
inline void thought(const GuyFrame& f, int bx, int by, uint32_t t) {
  gr(f, bx, by + 12, 2, 2, C_MID);
  gr(f, bx + 3, by + 8, 3, 3, C_MID);
  gr(f, bx + 7, by, 14, 8, C_BUB);
  gr(f, bx + 6, by + 1, 16, 6, C_BUB);
  for (int i = 0; i < 3; i++) gr(f, bx + 9 + i * 4, by + 3, 2, 2, (int)((t / 350) % 4) > i ? C_BODY : C_FAINT);
}

inline void zzz(const GuyFrame& f, int bx, int by, uint32_t t) {
  for (int i = 0; i < 3; i++) {
    float ph = fmodf(t / 1400.0f + i / 3.0f, 1.0f);
    int x = bx + lroundf(ph * 6), y = by - lroundf(ph * 14);
    uint16_t c = ph > 0.75f ? C_FAINT : C_MID;
    gr(f, x, y, 4, 1, c);
    gr(f, x + 2, y + 1, 1, 1, c);
    gr(f, x + 1, y + 2, 1, 1, c);
    gr(f, x, y + 3, 4, 1, c);
  }
}

inline void spark(const GuyFrame& f, int x, int y, uint32_t t, int k) {
  if ((t / 260 + k) % 2) {
    gr(f, x, y - 1, 1, 3, C_WARN);
    gr(f, x - 1, y, 3, 1, C_WARN);
  } else {
    gr(f, x, y, 1, 1, C_WARN);
  }
}

inline void sweatDrop(const GuyFrame& f, int x, int y) {
  gr(f, x, y, 1, 1, C_DROP);
  gr(f, x - 1, y + 1, 3, 2, C_DROP);
}

// Jump height for a hop every `period` ms (negative = up)
inline int hop(uint32_t t, uint32_t period, int height) {
  float ph = (t % period) / (float)period;
  return -lroundf(fmaxf(0, sinf(ph * TWO_PI)) * height);
}
