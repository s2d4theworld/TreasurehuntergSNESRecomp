/*
 * treasurehunterg — optional English translation (config switch).
 *
 * Translation: "Treasure Hunter G" English Post Beta 2 by Metalhawk's
 * Translations and obsolete translation, Romhacking.net translations/490.
 * The patch file (THG.IPS from that submission) is supplied by the player.
 * This source contains no translation data, ROM bytes or patch bytes.
 *
 * The switch lives in thg_translation.txt beside the executable:
 *   japanese  (default, original ROM image)
 *   english   (apply THG.IPS to the loaded image at boot)
 * THG_TRANSLATION=english overrides the file for testing.
 *
 * prepare_rom pads the loaded image to 4 MiB before program-source selection,
 * so the IPS expansion banks fit without changing image size later.
 * on_machine_ready applies the full IPS through a guarded edit: source
 * verification, changed-span invalidation, and native code for every routine
 * whose bytes do not change. The on-disk ROM stays read-only.
 * The setting takes effect on the next launch, not live in the menu. Both
 * new games and loaded saves use the translated image; save states store
 * guest state, not ROM text.
 */

#include "thg_translation.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common_cpu_infra.h"
#include "host_main.h"
#include "host_paths.h"
#include "program_sources.h"
#include "snes/snes.h"
#include "snes_settings_menu.h"

#define THG_TRANSLATION_FILE "thg_translation.txt"
#define THG_TRANSLATION_PATCH "translations/THG.IPS"

static const char *const kNames[2] = { "japanese", "english" };
static const char *const kChoices[2] = { "JAPANESE", "ENGLISH" };

static int s_choice;   /* 0: original Japanese, 1: English patch */
static int s_running;  /* value in effect this session */

static void LoadChoice(void)
{
  char path[1100], word[32] = "";
  if (snesrecomp_exe_dir_path(THG_TRANSLATION_FILE, path, sizeof path)) {
    FILE *f = fopen(path, "r");
    if (f) {
      if (fscanf(f, "%31s", word) == 1) {
        s_choice = !strcmp(word, "english") || !strcmp(word, "en") ||
                   !strcmp(word, "1") || !strcmp(word, "on");
      }
      fclose(f);
    }
  }
  const char *env = getenv("THG_TRANSLATION");
  if (env && *env) {
    s_choice = !strcmp(env, "english") || !strcmp(env, "en") ||
               !strcmp(env, "1") || !strcmp(env, "on");
  }
}

/* Pad the in-memory cartridge to the translated image's 4 MiB before
 * SnesInit and program-source selection, so expansion banks exist without
 * forcing interpreter-only program sources. The on-disk ROM stays untouched. */
int ThgTranslationPrepareRom(uint8_t **rom, size_t *size, const char *path)
{
  (void)path;
  LoadChoice();
  if (!s_choice || !rom || !*rom || !size || *size >= 0x400000u) return 1;
  uint8_t *bigger = (uint8_t *)realloc(*rom, 0x400000u);
  if (!bigger) {
    fprintf(stderr, "[translation] cannot pad the loaded image to 4 MiB\n");
    return 1;
  }
  memset(bigger + *size, 0, 0x400000u - *size);
  *rom = bigger;
  *size = 0x400000u;
  return 1;
}

static int OptGet(void *ud) { (void)ud; return s_choice; }
static int RunGet(void *ud) { (void)ud; return s_running; }

static void OptSet(void *ud, int value)
{
  (void)ud;
  if (value < 0 || value > 1) return;
  s_choice = value;
  char path[1100];
  if (!snesrecomp_exe_dir_path(THG_TRANSLATION_FILE, path, sizeof path)) return;
  FILE *f = fopen(path, "wb");
  if (!f) {
    fprintf(stderr, "[translation] cannot write %s\n", path);
    return;
  }
  fprintf(f, "%s\n", kNames[value]);
  fclose(f);
}

static size_t ReadU24(const uint8_t *p)
{
  return ((size_t)p[0] << 16) | ((size_t)p[1] << 8) | (size_t)p[2];
}

static size_t ReadU16(const uint8_t *p)
{
  return ((size_t)p[0] << 8) | (size_t)p[1];
}

/* Apply THG.IPS to the loaded cartridge image through one guarded edit. */
static int ApplyIps(const char *path, uint8_t *image, size_t image_size)
{
  FILE *f = fopen(path, "rb");
  if (!f) {
    fprintf(stderr, "[translation] patch not found: %s\n", path);
    return 0;
  }
  if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return 0; }
  long raw_len = ftell(f);
  if (raw_len < 8 || fseek(f, 0, SEEK_SET) != 0) { fclose(f); return 0; }
  size_t len = (size_t)raw_len;
  uint8_t *buf = (uint8_t *)malloc(len);
  if (!buf || fread(buf, 1, len, f) != len) {
    free(buf);
    fclose(f);
    return 0;
  }
  fclose(f);

  if (memcmp(buf, "PATCH", 5) != 0) {
    fprintf(stderr, "[translation] %s: not an IPS patch\n", path);
    free(buf);
    return 0;
  }

  SnesImageEdit edit;
  if (!snes_image_edit_begin(&edit, image, image_size, "thg translation")) {
    fprintf(stderr, "[translation] cannot prepare guarded image edit\n");
    free(buf);
    return 0;
  }

  size_t p = 5, applied = 0, skipped = 0;
  /* RHDN 490 is a headered IPS (512-byte copier header). The host strips
   * that header from the loaded image, so shift every record down 512;
   * records inside the header are ignored. */
  const size_t header = 512;
  int ok = 1;
  while (p + 3 <= len && memcmp(buf + p, "EOF", 3) != 0) {
    if (p + 5 > len) { ok = 0; break; }
    size_t off = ReadU24(buf + p);
    size_t size = ReadU16(buf + p + 3);
    p += 5;
    int in_header = off < header;
    if (!in_header) off -= header;
    if (size == 0) {
      if (p + 3 > len) { ok = 0; break; }
      size_t rle_size = ReadU16(buf + p);
      p += 2;
      if (rle_size == 0) rle_size = 65536;
      uint8_t value = buf[p++];
      if (in_header) continue;
      if (off <= image_size && rle_size <= image_size - off) {
        memset(edit.data + off, value, rle_size);
        applied += rle_size;
      } else {
        skipped += rle_size;
      }
    } else {
      if (size > len - p) { ok = 0; break; }
      const uint8_t *data = buf + p;
      p += size;
      if (in_header) continue;
      if (off <= image_size && size <= image_size - off) {
        memcpy(edit.data + off, data, size);
        applied += size;
      } else {
        skipped += size;
      }
    }
  }
  free(buf);
  if (!ok) {
    fprintf(stderr, "[translation] %s: truncated or corrupt IPS\n", path);
    snes_image_edit_cancel(&edit);
    return 0;
  }
  if (!snes_image_edit_commit(&edit)) {
    fprintf(stderr, "[translation] guarded image edit conflict\n");
    return 0;
  }
  fprintf(stderr,
      "[translation] Metalhawk's English Translation (Post Beta 2) applied: "
      "%zu bytes written, %zu expansion bytes skipped\n",
      applied, skipped);
  return 1;
}

void ThgTranslationOnMachineReady(void)
{
  LoadChoice();
  s_running = s_choice;

  if (s_choice && g_snes && g_snes->cart) {
    uint8_t *image = (uint8_t *)g_snes->cart->rom;
    size_t size = (size_t)g_snes->cart->romImageSize;
    char patch[1100];
    if (!snesrecomp_exe_dir_path(THG_TRANSLATION_PATCH, patch, sizeof patch) ||
        !ApplyIps(patch, image, size)) {
      if (snesrecomp_exe_dir_path("THG.IPS", patch, sizeof patch))
        ApplyIps(patch, image, size);
    }
  }

  SnesSettingItem it;
  memset(&it, 0, sizeof it);
  it.kind = kSnesSetting_Choice;
  it.label = "TRANSLATION";
  it.choices = kChoices;
  it.count = 2;
  it.get = OptGet;
  it.set = OptSet;
  it.restart = 1;
  it.running = RunGet;
  it.help = "JAPANESE (ORIGINAL) OR ENGLISH BY METALHAWK (RHDN 490). "
            "ENGLISH NEEDS translations/THG.IPS BESIDE THE EXE AND TAKES EFFECT NEXT LAUNCH.";
  snes_settings_menu_add(&it);
}
