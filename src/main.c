/*
 * treasurehunterg — desktop host shim.
 *
 * Identity and hooks, nothing else. The host itself is the framework's
 * (snesrecomp/runner/src/desktop/host_main.h): the pre-boot launcher, ROM
 * resolution and digest checks, config.ini and keybinds.ini, the window and
 * the SDL / OpenGL presenters, audio, gamepads, the in-game save-state
 * browser and rewind filmstrip, the OSD, the pacing clock, crash handlers and
 * the post-mortem report, mod packages, Generate & rebuild, and the netplay
 * barrier when the project is built with it. A fix there reaches this
 * project on a submodule pull; nothing in this file needs to change for it.
 *
 * This file used to BE the host -- a ~700-line copy made at scaffold time --
 * so every project scaffolded before a fix kept the bug. Two ports of the
 * same game, a week apart, had different hosts.
 *
 * Nothing here ever ships a ROM. The player supplies one; the host makes
 * that easy (launcher, then positional argument, then a copy beside the
 * executable, then the rom.cfg cache, then a file picker) and checks what it
 * is handed against the digests in rom_identity.txt.
 *
 * Grow this file only with what is specific to THIS title: a custom
 * presenter (prepare_frame / draw_frame), an SPC player, a pacing rule
 * (keep_pacing_debt), a Mods provider. See SnesDesktopHostGame for the
 * complete list of hooks and what each is for.
 */

#include "host_main.h"
#include "game_rtl.h"
#include "snesrecomp_rom_identity.h"  /* generated from rom_identity.txt */
#include "thg_widescreen.h"           /* the Widescreen setting (Phase 1 plumbing) */
#include "thg_motion.h"               /* smooth motion, camera part (Phase 5) */

static void ThgOnMachineReady(void) { ThgMotionOnMachineReady(); }
static void ThgOnShutdown(void) { ThgMotionOnShutdown(); }

#ifndef __ANDROID__
#define SDL_MAIN_HANDLED 1
#endif
#include "desktop/sdl_compat.h"
#ifdef __ANDROID__
/* SDLActivity loads libmain.so and dlsyms its SDL_main. */
#define main SDL_main
#endif

#ifndef SNES_GAME_VERSION
#define SNES_GAME_VERSION "dev"
#endif

static const SnesDesktopHostGame kGameHost = {
    .display_name        = "treasurehunterg",
    .window_title        = "treasurehunterg",
    .region              = SNESRECOMP_ROM_REGION,
    .rom_file            = SNESRECOMP_ROM_FILE,
    .expected_sha256_hex = SNESRECOMP_ROM_EXPECTED_SHA256,
    .expected_crc32_hex  = SNESRECOMP_ROM_EXPECTED_CRC32,
    .game_id             = SNESRECOMP_ROM_GAME_ID,
    .build_version       = SNES_GAME_VERSION,
    .game_info           = &kGameInfo,
    .num_players         = 1,
    /* Battery-backed SRAM shows the launcher's SAVES panel. Leave NULL for a
     * title without one. The path is exe-relative. */
    .sram_path           = "saves/save.srm",
        /* The in-game settings menu (Escape, or [Controller] SettingsGesture). The
         * host lists its own display/audio/system rows; the Widescreen row and its
         * shape come from the mod below. Without this the menu is not registered
         * at all and the Escape key does not open it. */
        .settings_menu       = 1,
        /* Picture filters (Phase 4): the host's SHADER row over the staged
         * assets/shaders presets, COLOUR FILTER + FILTER STRENGTH
         * (colour-blind filters), SMOOTHING, and the three SNES pixel-aspect
         * choices (4:3 / 8:7 / 1:1).  settings_preview adds the before/after
         * split for those rows.  Empty Shader (the default) presents the
         * original picture. */
        .shader_supported         = 1,
        .display_aspect_supported = 1,
        .smoothing_supported      = 1,
        .color_filter_supported   = 1,
        .settings_preview         = 1,
        /* The Widescreen capability and its mod: default off, whole-game scope
         * when on, original 4:3 when off. */
        .widescreen_supported = 1,
        .widescreen_mod      = ThgWidescreenMod,
        /* Load the saved Widescreen choice before the first frame. */
            .after_config        = ThgWidescreenAfterConfig,
            /* First widening path: let the framework's native PPU field carry the
             * widened width; THGPrepareFrame picks 256 off and the configured width on. */
            .native_widescreen   = 1,
            .prepare_frame       = ThgPrepareFrame,
            /* Smooth motion (src/thg_motion.c): camera in-betweens on screens
             * faster than 60 Hz.  Default off; the SMOOTH MOTION row in the
             * settings menu and thg_smooth_motion.txt. */
            .presentation_hz     = ThgMotionPresentationHz,
            .presentation_vsync  = ThgMotionPresentationVsync,
            .motion_record       = ThgMotionRecord,
            .motion_game_bytes   = THG_MOTION_GAME_BYTES,
            .motion_capture      = ThgMotionCapture,
            .present_scale       = ThgMotionPresentScale,
            .draw_frame_scaled   = ThgMotionDrawFrameScaled,
            .on_machine_ready    = ThgOnMachineReady,
            .on_shutdown         = ThgOnShutdown,
        };

#ifndef __ANDROID__
#undef main   /* desktop: keep plain main() even if SDL_main.h remapped it */
#endif
int main(int argc, char **argv)
{
    return snesrecomp_desktop_main(&kGameHost, argc, argv);
}
