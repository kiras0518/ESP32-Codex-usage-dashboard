#include "mascot.h"
#include "mascot_frames.h"
#include <string.h>

static_assert(MASCOT_BG == COL_BG, "COL_BG changed: rerun scripts/build_mascot.py");

// assets/mascot/frames.bin, linked in through board_build.embed_files.
extern const uint8_t FRAMES_BIN[] asm("_binary_assets_mascot_frames_bin_start");

static uint8_t frameAt(const MascotAnim& anim, uint32_t t) {
  t %= anim.totalMs;
  for (uint8_t i = 0; i < anim.count; i++) {
    if (t < anim.steps[i].ms) return anim.steps[i].frame;
    t -= anim.steps[i].ms;
  }
  return anim.steps[0].frame;
}

// Keep 9/16 of the pixel, the rest is background.
static uint16_t dim565(uint16_t c) {
  uint16_t r = ((c >> 11) * 9 + (COL_BG >> 11) * 7) >> 4;
  uint16_t g = (((c >> 5) & 63) * 9 + ((COL_BG >> 5) & 63) * 7) >> 4;
  uint16_t b = ((c & 31) * 9 + (COL_BG & 31) * 7) >> 4;
  return (r << 11) | (g << 5) | b;
}

uint32_t mascotAnimMs(MascotAnimId id) { return MASCOT_ANIMS[id].totalMs; }

void drawMascot(MascotAnimId id, uint32_t t, int ox, int oy, bool dim) {
  const MascotFrame& f = MASCOT_FRAMES[frameAt(MASCOT_ANIMS[id], t)];
  const uint8_t* px = FRAMES_BIN + f.offset + MASCOT_FRAME_HEADER;
  int x = ox + f.x, y = oy + f.y;
  if (!dim) {
    // Pixels are stored in the sprite's own byte order, so this is a row copy.
    spr.pushImage(x, y, f.w, f.h, (uint16_t*)px);
    return;
  }
  uint8_t line[UINT8_MAX * 2];
  for (int row = 0; row < f.h; row++) {
    for (int i = 0; i < f.w * 2; i += 2, px += 2) {
      uint16_t c = dim565(px[0] << 8 | px[1]);
      line[i] = c >> 8;
      line[i + 1] = c & 0xFF;
    }
    spr.pushImage(x, y + row, f.w, 1, (uint16_t*)line);
  }
}

bool mascotStill(const char* name, const uint8_t** data, size_t* len) {
  for (const MascotAnim& anim : MASCOT_ANIMS) {
    if (strcmp(anim.name, name) != 0) continue;
    const MascotFrame& f = MASCOT_FRAMES[anim.still];
    *data = FRAMES_BIN + f.offset;
    *len = MASCOT_FRAME_HEADER + (size_t)f.w * f.h * 2;
    return true;
  }
  return false;
}
