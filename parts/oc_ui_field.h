/* SPDX-License-Identifier: GPL-3.0-only
 * Copyright (C) 2026 Yakov Khalinsky */
/* OVERVIEW's field view: the Flow Field itself, drawn on the panel.
 *
 * The sim's stage (640 x 720) is mapped onto the body of the screen:
 * every particle a pixel, the soloists - the ones whose crossings
 * sing the lead - a 2 x 2 block, so the eye can follow the voices
 * through the stream. The header keeps the port's idiom (the
 * transport, the tempo or EXT, the selected track, knocked out of
 * the lit bar) and the footer keeps the screen's hints.
 *
 * Pure C, like the rest of the drawing kit: the caller hands over
 * the points, in sim coordinates, and the mapping lives here so the
 * host test can hold it. */
#ifndef OC_UI_FIELD_H_
#define OC_UI_FIELD_H_

#include <stdint.h>
#include "oc_ui_gfx.h"

#ifdef __cplusplus
extern "C" {
#endif

/* a particle's place, in the sim's coordinates (640 x 720) */
typedef struct {
    int16_t x, y;
    uint8_t solo;
} ui_field_pt_t;

typedef struct {
    uint8_t playing;            /* the transport is running */
    uint8_t ext;                /* an external clock is followed */
    uint8_t sel;                /* the selected track, 0..2 */
    int16_t tempo;              /* the internal clock's tempo */
    const char *footer;         /* the hints, or 0 */
    const ui_field_pt_t *pts;   /* the particles, sim coordinates */
    uint32_t npts;
} ui_field_t;

/* the sim's stage, and the body's rectangle it maps onto */
#define UI_FIELD_SIM_W 640
#define UI_FIELD_SIM_H 720

/* the tracks the header names (the same count oc_ui_overview.h has:
 * the two OVERVIEW parts agree on it, so the define is identical) */
#define UI_LANES 3u

/* sim coordinates -> panel coordinates (the body's top-left is
 * (0, UI_BODY_Y); the stage's far corner lands on the body's last
 * pixel) */
void ui_field_map(int32_t sim_x, int32_t sim_y, int16_t *px, int16_t *py);

void ui_field_draw(oc_gfx_t *g, const ui_field_t *f);

#ifdef __cplusplus
}
#endif

#endif
