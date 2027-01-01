# treasurehunterg Recomp

![Treasure Hunter G title screen](docs/assets/cover.png)
![Treasure Hunter G English gameplay](docs/assets/gameplay.png)

A native recompilation of **treasurehunterg** (JPN), built on
[snesrecomp](https://github.com/RetroPortingToolKit/snesrecomp).

> **You must legally own a copy of the game.** No ROM data is distributed with
> this project, in the repository or in any release. The recompiled C is
> generated locally from your own copy and is never committed.

## Status

The port boots and runs. The game plays at its original 4:3 presentation with
all graphical tweaks off. Optional filters and smooth motion are available in
the in-game settings menu (Escape); every switch defaults off.

Visual checks of the optional filters and smooth motion passed on the
144 Hz desktop. Gameplay coverage through the smoke routes and first-field
checks is accepted.

## Shipped defaults

| Setting | Default |
|---|---|
| Shader | empty (no preset) |
| Colour filter | none |
| Smoothing (`LinearFiltering`) | off |
| Pixel shape (`DisplayAspect`) | 4:3 |
| `NoSpriteLimits` | 0 (original limits) |
| `FrameBlend` | 0 |
| Smooth motion (`thg_smooth_motion.txt`) | off |

With these defaults, the present path shows the original picture. Picture
filters and smooth motion change presentation only. They do not change
simulation, collision, AI, RNG or save data.

## Optional English translation (config switch)

The port supports Metalhawk's English Translation (Post Beta 2) for the
Japanese base ROM. The host verifies the Japanese ROM against `rom_identity.txt`,
pads the in-memory image to 4 MiB before code selection, and applies the patch to
that image at boot, before frame 1. No translation data, IPS patch, or translated
ROM ships in this repository or a release.

Setup:

1. Download "Treasure Hunter G" English Post Beta 2 from
   <https://www.romhacking.net/translations/490/> (`thghawkbeta2.zip`).
2. Extract `THG.IPS` into `<exe-dir>/translations/THG.IPS`.
3. Set `thg_translation.txt` beside the executable to `english` (default
   `japanese`), or choose TRANSLATION = ENGLISH in the in-game settings menu
   (Escape). The menu row shows "NEXT LAUNCH" when you change it.
4. Restart the game. `THG_TRANSLATION=english` overrides the file for testing.

The switch applies at boot for the whole session. It works for both a new game
and a loaded save; save states store guest state, not ROM text. A save state
made with one language does not match the other language at the text layers.

The patch uses the translation's own title credits and name-entry letter table.
Those surfaces carry the patch author's layout, so they differ from the Japanese
original. Japanese (the default) plays the original game.

Credit:
- "Treasure Hunter G" English Post Beta 2 by Metalhawk's Translations and
  obsolete translation, Romhacking.net translation 490
  (<https://www.romhacking.net/translations/490/>).
- Lone Wolf's Herman's Cave addendum (translation 5720) is not used; it targets
  earlier versions of the translation.

## Optional visual features

- Picture filters: SHADER presets (CRT soft, LCD grid, sharp, warm composite,
  HQ2x/HQ3x/HQ4x, xBRZ), COLOUR FILTER + FILTER STRENGTH, SMOOTHING,
  PIXEL SHAPE (4:3 / 8:7 / 1:1), and the settings PREVIEW split.
- Smooth motion (`src/thg_motion.c`): camera and OAM sprite in-betweens on
  displays faster than 60 Hz. Default off. The setting lives in
  `thg_smooth_motion.txt` beside the executable. Test aids: `THG_MOTION=0/1`,
  `THG_MOTION_HZ`, `THG_MOTION_K`. The framework disables the interpolation
  surface while a Shader is selected.

## Baseline gate

The baseline gate protects authenticity. Run it before a presentation change
and again after the change:

1. Capture fixed frames with every optional switch off: title, opening, menu,
   field, dungeon, battle. Use the original 4:3 geometry.
2. Record frame hashes, dispatch misses, S-CPU native share, and performance.
3. Re-run the same capture after the change with the same config.
4. Require bit-identical frames with all switches off, 0 dispatch misses, and
   unchanged WRAM at route checkpoints.

A presentation change that alters the off-state frame fails this gate. A
dispatch miss is a missing indirect code target; fix it before anything else.

## ROM identity

| | |
|---|---|
| File | `treasurehunterg.sfc` |
| Mapping | LoROM |
| Region | JPN (Japan) |
| Coprocessor | none |
| CRC32 | `3cceed49` |
| SHA-256 | `683f5755fdce9c073561d5907f9182884eb203d4e52f84488440dd8dd8223005` |

`tools/regen.sh` refuses to run against anything else, so a mismatched
revision fails immediately instead of producing subtly wrong output.

## RecompLauncher

`recomplauncher.json` at the repo root describes the setup-host flow for
[RecompLauncher](https://recomplauncher.com): it asks for the player's own
Japanese ROM, runs `--companion-build` to generate and compile the game, then
starts `build/TreasurehuntergSNESRecomp[.exe]` directly. A small title-owned
ABI shim (`src/recomp_launcher.h`, `src/codegen_host_link_shim.c/.h`) lets the
framework's headless codegen host build without adding the GUI launcher.

The setup packager stages every tracked file, so a new release that includes
`recomplauncher.json` carries it at the top of the zip next to the setup
executable.

## Build

```sh
git submodule update --init --recursive
bash tools/regen.sh --rom /path/to/treasurehunterg.sfc
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

The ROM does not have to live in the repository — keeping it on your own
drive is the better habit, and `SNESRECOMP_ROM` sets the path once for a
shell. Without either, `tools/regen.sh` finds `treasurehunterg.sfc` at the repo
root, then the path the setup wizard recorded in `rom.cfg`; `.gitignore`
blocks both from ever being committed.

`tools/regen.sh` verifies the ROM, generates `src/gen/*.c`, and re-syncs
`recomp/funcs.h`. Re-run it whenever you change anything under `recomp/`.

## Run

```sh
./build/TreasurehuntergSNESRecomp                     # launcher picks the ROM
./build/TreasurehuntergSNESRecomp /path/to/treasurehunterg.sfc # or name it and skip the launcher
```

With no ROM on the command line the build opens the recomp-ui launcher: a ROM
picker with a verification badge, plus display / audio / input settings. Your
choice is cached in `rom.cfg` beside the executable, so the next launch opens
on it and "Skip launcher on boot" makes it immediate. If the launcher is not
built in (`--no-recomp-ui`), the host falls back to a native file picker.

Either way the ROM is checked against the digests above before anything boots
— a dump that could not have produced this build is refused at the door rather
than mis-executing ten frames in.

## Layout

| Path | What lives here |
|---|---|
| `recomp/` | Analysis input: `bank*.cfg`, `symbols.toml`, generated `funcs.h` |
| `rom_identity.txt` | ROM digests — read by the build, `tools/regen.sh` and CI |
| `src/` | Title host code: `main.c`, `game_rtl.c`, `thg_motion.c`, `thg_translation.c`, `host_contract.c` |
| `src/gen/` | Generated C. Never committed — regenerate locally |
| `snesrecomp/` | Framework submodule (owns `lib/recomp-net`, `lib/retcomm-rbengine`) |
| `tools/` | `regen.sh` — the ROM → C pipeline |
| `scripts/` | `package_release.sh` — player-facing zip |
| `recomplauncher.json` | Setup-host manifest for RecompLauncher Easy Setup |
| `framework_pins.txt` | Exact framework commits this project pins |

## Working rules

1. Edit `recomp/` or `src/`, never `src/gen/`. Regenerate after analysis edits.
2. Resolve dispatch misses before any other work.
3. Never synthesise a result to pass uncovered code.
4. Run the baseline gate after any presentation change.
5. Keep the ROM, generated C, saves and states out of git and releases.

## Multiplayer

Single player.

## License

This project's own source is under the license in `LICENSE`. The framework
carries its own terms — see `snesrecomp/LICENSE` and
`snesrecomp/THIRD_PARTY_ATTRIBUTION.md`. Neither covers the game data, which
is not distributed here.
