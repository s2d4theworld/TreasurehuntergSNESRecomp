#ifndef THG_WIDESCREEN_H
#define THG_WIDESCREEN_H

/*
 * treasurehunterg — the Widescreen setting (Phase 1 plumbing only).
 *
 * The framework's desktop host lists a WIDESCREEN row, and a WIDESCREEN SHAPE
 * row while it is on, from a title's SnesWidescreenMod
 * (snesrecomp/runner/src/desktop/host_main.c: RegisterHostSettings). This is
 * treasurehunterg's declaration of that setting: the host owns the row, the
 * choices and the live call; this file owns where the value lives and what a
 * change means for this title.
 *
 * - Default: OFF. A missing key is off, so a fresh install plays the original
 *   4:3 picture.
 * - Scope: the whole game when on, original 4:3 when off. There is no
 *   field-only mode (GRAPHICS_PLAN.md).
 * - The widening itself is NOT here. This title's picture is 256x224 and the
  *   framework widens a field only when the title owns a native widescreen
   *   compositor; the THG map/background/cull work is Phase 3. This file keeps
  *   the setting that work will read (enabled + shape) and the live/restart
  *   path around it; until Phase 3 lands, apply() records the choice and the
  *   picture stays the native 4:3, which is also what "off" restores. Turning
  *   the setting on must never change gameplay, audio, saves or the 4:3
  *   baseline.
 *
 * The enabled value is the framework's own [Graphics] Widescreen key, so the
 * launcher (if a build has one), the config file and this setting cannot
 * disagree. The shape is kept beside the executable because the framework's
 * config writer rewrites the file from its known keys and would drop an
 * extra one; the shape is a Phase 3 input, not a live presentation value.
 */

#include "widescreen_mod.h"

/* Called after config.ini (+config.local.ini) is parsed and before the
 * launcher or the first frame: load the saved choice. */
void ThgWidescreenAfterConfig(void);
void ThgWidescreenGet(struct SnesWidescreenSettings *out);

/* This frame's widened PPU width, or 256 when Widescreen is off. */
void ThgPrepareFrame(int drawable_w, int drawable_h, int *frame_w, int *frame_h);

/* The host's mod declaration for the in-game settings menu. */
const struct SnesWidescreenMod *ThgWidescreenMod(void);

#endif