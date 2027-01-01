/*
 * treasurehunterg — the Widescreen setting: storage, defaults and the apply
 * path. Phase 1 plumbing only; the widening itself is Phase 3 (see
 * thg_widescreen.h).
 */
#include "thg_widescreen.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "host_main.h"   /* snesrecomp_desktop_config_get/set, ..._set_widescreen */
#include "host_paths.h"  /* snesrecomp_exe_dir_path */

#define THG_WS_CONFIG_SECTION "Graphics"
#define THG_WS_CONFIG_KEY "Widescreen"
/* The shape lives beside the executable: the framework rewrites config.ini
 * from its own keys and would drop an extra one. Not a presentation value
 * yet -- Phase 3 reads it when it widens the picture. */
#define THG_WS_ASPECT_FILE "thg_widescreen.txt"

static int g_widescreen;                    /* 0: original 4:3, the default */
static int g_aspect = SNES_WIDESCREEN_FIT;

static int EqualsNoCase(const char *a, const char *b)
{
  if (!a || !b) return 0;
  for (; *a && *b; ++a, ++b) {
    char ca = *a, cb = *b;
    if (ca >= 'A' && ca <= 'Z') ca = (char)(ca - 'A' + 'a');
    if (cb >= 'A' && cb <= 'Z') cb = (char)(cb - 'A' + 'a');
    if (ca != cb) return 0;
  }
  return *a == 0 && *b == 0;
}

static int ParseBoolValue(const char *text)
{
  if (!text) return 0;
  if (!strcmp(text, "1") || EqualsNoCase(text, "true") ||
      EqualsNoCase(text, "on") || EqualsNoCase(text, "yes")) return 1;
  return 0;
}

/* The framework's shape choices (kSnesAspectChoices): Fit, 16:9, 21:9, 32:9.
 * Accepts those values, the host's row labels and a bare index. */
static int ParseAspect(const char *text)
{
  if (!text) return -1;
  if (!strcmp(text, "0") || EqualsNoCase(text, "Fit") || EqualsNoCase(text, "FIT") ||
      EqualsNoCase(text, "Fit to screen") || EqualsNoCase(text, "FIT WINDOW")) return SNES_WIDESCREEN_FIT;
  if (!strcmp(text, "1") || EqualsNoCase(text, "16:9")) return SNES_WIDESCREEN_16_9;
  if (!strcmp(text, "2") || EqualsNoCase(text, "21:9")) return SNES_WIDESCREEN_21_9;
  if (!strcmp(text, "3") || EqualsNoCase(text, "32:9")) return SNES_WIDESCREEN_32_9;
  return -1;
}

static const char *AspectName(int aspect)
{
  static const char *const names[4] = { "Fit", "16:9", "21:9", "32:9" };
  return (aspect >= 0 && aspect < 4) ? names[aspect] : "Fit";
}

static void LoadAspect(void)
{
  char path[1100], text[32] = "";
  if (!snesrecomp_exe_dir_path(THG_WS_ASPECT_FILE, path, sizeof path)) return;
  FILE *f = fopen(path, "r");
  if (!f) return;
  if (fscanf(f, "%31s", text) != 1) text[0] = 0;
  fclose(f);
  const int aspect = ParseAspect(text);
  if (aspect >= 0) g_aspect = aspect;
}

static int SaveAspect(void)
{
  char path[1100];
  if (!snesrecomp_exe_dir_path(THG_WS_ASPECT_FILE, path, sizeof path)) return 0;
  FILE *f = fopen(path, "w");
  if (!f) return 0;
  const int ok = fprintf(f, "%s\n", AspectName(g_aspect)) >= 0;
  return fclose(f) == 0 && ok;
}

void ThgWidescreenAfterConfig(void)
{
  char value[32] = "";
  g_widescreen = 0;
  /* A missing key is off: the plan's default, and a fresh install has none. */
  if (snesrecomp_desktop_config_get(THG_WS_CONFIG_SECTION, THG_WS_CONFIG_KEY,
                                   value, sizeof value) == 1)
    g_widescreen = ParseBoolValue(value);
  LoadAspect();

  /* Test overrides, not saved by themselves: the route matrix can force
   * either side without clicking the menu, and leaving them unset asserts the
   * default. A later change in the same session writes the live values, as it
   * would from the menu. */
  const char *override = getenv("THG_WS");
  if (override && *override) g_widescreen = ParseBoolValue(override);
  override = getenv("THG_WS_ASPECT");
  if (override && *override) {
    const int aspect = ParseAspect(override);
    if (aspect >= 0) g_aspect = aspect;
  }
}

void ThgWidescreenGet(struct SnesWidescreenSettings *out)
{
  if (!out) return;
  out->enabled = g_widescreen != 0;
  out->aspect = g_aspect;
  out->hud_anchored = 0;
}

void ThgPrepareFrame(int drawable_w, int drawable_h, int *frame_w, int *frame_h)
{
  SnesWidescreenSettings settings;
  ThgWidescreenGet(&settings);
  *frame_w = SnesWidescreenFrameWidth(&settings, drawable_w, drawable_h,
                                     256, 224, 1024);
  *frame_h = 224;
}

static void ModGet(void *context, SnesWidescreenSettings *out)
{
  (void)context;
  ThgWidescreenGet(out);
}

static int ModApply(void *context, const SnesWidescreenSettings *settings)
{
  (void)context;
  if (!settings) return 0;
  const int enabled = settings->enabled != 0;
  const int aspect = (settings->aspect >= 0 && settings->aspect < 4)
      ? settings->aspect : SNES_WIDESCREEN_FIT;

  char value[8];
  snprintf(value, sizeof value, "%d", enabled);
  if (snesrecomp_desktop_config_set(THG_WS_CONFIG_SECTION, THG_WS_CONFIG_KEY, value) != 1)
    return 0;
  g_widescreen = enabled;
  g_aspect = aspect;

  /* The host's own copy: the launcher seeds its page from it and any future
   * framework code reading g_config.widescreen directly must agree. */
  snesrecomp_desktop_set_widescreen(enabled);
  return 1;
}

static int ModSave(void *context)
{
  (void)context;
  snesrecomp_desktop_set_widescreen(g_widescreen);
  return SaveAspect();
}

static const char *ModError(void *context)
{
  (void)context;
  return "Unable to save the widescreen setting";
}

const struct SnesWidescreenMod *ThgWidescreenMod(void)
{
  static const SnesWidescreenMod mod = {
    .package_id = "treasurehunterg",
    .feature_id = "widescreen",
    .context = NULL,
    .hud_option = 0,            /* no HUD anchoring in Phase 1 */
    .get = ModGet,
    .apply = ModApply,
    .save = ModSave,
    .last_error = ModError,
  };
  return &mod;
}