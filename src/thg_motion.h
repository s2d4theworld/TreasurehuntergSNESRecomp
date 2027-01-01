/* Smooth motion for Treasure Hunter G (Phase 5, camera part).
 *
 * On a display faster than 60 Hz the host calls the title's draw_frame_scaled
 * between two shown fields; this file draws frame N's motion record again
 * with the camera back by (1 - alpha) of its last step, at k sub-pixel
 * phases, so a 1 px/frame scroll shows at 1/k px positions.  Nothing is
 * blended and nothing is invented: the picture is always frame N's own
 * content, moved.  At alpha = 1 the result is frame N (the host shows it).
 *
 * What moves: the BG layers' per-line scroll between the two records
 * (10-bit wrap); a layer only when both records show the same picture on the
 * line (mode 1, same maps / tile bases / screen enables / OBJSEL), neither
 * line is dark, and the step is at most kReach px.  A step bigger than that
 * is a cut (door, warp, map load).  Only when both records are the field
 * screen ($1800 = $0810: field engine on, no in-field menu) on a field
 * layout (BG1SC 0x78, BG2SC 0x7C); the map id ($1918) must match.
 * Sprites: each OAM entry is matched to the one entry of the previous
 * record with the same tile+attr word and a step within kReach; a unique
 * match moves by its step (a walk-cycle animation frame has no match and
 * stays where the game drew it; the camera-following hero has step 0).
 *
 * Presentation only: the hooks only read g_ram; the records are the host's
 * copies; the guest runs the same frames with the option on or off.
 * Default off; thg_smooth_motion.txt beside the executable keeps the choice.
 * Test aids (never saved): THG_MOTION=0/1, THG_MOTION_HZ=<hz> (headless runs
 * have no display refresh), THG_MOTION_K=<k>.
 */
#ifndef THG_MOTION_H
#define THG_MOTION_H

#include <stddef.h>
#include <stdint.h>

#include "snes_motion.h"

#define THG_MOTION_GAME_BYTES 16

#ifdef __cplusplus
extern "C" {
#endif

int ThgMotionRecord(void);
void ThgMotionCapture(SnesMotionRecord *record);
double ThgMotionPresentationHz(double refresh);
int ThgMotionPresentationVsync(void);
int ThgMotionPresentScale(int w, int h);
int ThgMotionDrawFrameScaled(uint8_t *dst, size_t pitch, const uint8_t *field,
                             int w, int h, int k, double alpha);
void ThgMotionOnMachineReady(void);
void ThgMotionOnShutdown(void);

#ifdef __cplusplus
}
#endif
#endif /* THG_MOTION_H */
