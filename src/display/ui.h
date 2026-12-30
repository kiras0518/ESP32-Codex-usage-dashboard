#pragma once

#include <TFT_eSPI.h>
#include <stdint.h>
#include "../config/config.h"

// Minimal drawing contract used by mascot.h. The original ui.h came from the
// Claude Buddy firmware and pulled in that app's entire state model; this
// project only needs the sprite, poses, and mascot palette.
extern TFT_eSprite g_spr;
extern TFT_eSprite& spr;

struct GuyFrame {
    int ox;
    int oy;
    int s;
};

static constexpr uint16_t C_BODY  = COL_ACCENT;
static constexpr uint16_t C_BUB   = COL_TEXT;
static constexpr uint16_t C_MID   = COL_MUTED;
static constexpr uint16_t C_FAINT = COL_TRACK;
static constexpr uint16_t C_WARN  = COL_WARNING;
static constexpr uint16_t C_DROP  = COL_DROP;
