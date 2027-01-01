/* Smooth motion for Treasure Hunter G — camera-only in-betweens.
 * See thg_motion.h for what moves, what cuts and the test aids. */
#include "thg_motion.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "common_rtl.h"      /* g_ram */
#include "host_main.h"       /* snesrecomp_desktop_request_clock_reset */
#include "host_paths.h"      /* snesrecomp_exe_dir_path */
#include "snes/ppu.h"        /* SnesRenderRegisters */
#include "snes_motion.h"
#include "snes_settings_menu.h"

#ifdef _WIN32
#include <windows.h>
#endif

enum { kReach = 16 };        /* larger steps are cuts (doors, warps, map loads) */

static int s_on;             /* the option */
static int s_env = -1;       /* THG_MOTION override, -1 none */
static double s_refresh;     /* last display refresh the host reported */
static double s_hz_env;      /* THG_MOTION_HZ */
static int s_k_env;          /* THG_MOTION_K */

static uint16_t W(uint32_t a) { return (uint16_t)(g_ram[a] | g_ram[a + 1] << 8); }

/* The record's title data. */
typedef struct ThgMotion {
  uint16_t map;      /* $1918 current map id */
  uint16_t state;    /* $1800 screen state */
  uint8_t field;     /* mode 1 on the field layout (BG1SC 0x78, BG2SC 0x7C) */
  uint8_t cut;       /* 1: no motion across this picture */
} ThgMotion;
_Static_assert(sizeof(ThgMotion) <= THG_MOTION_GAME_BYTES, "THG_MOTION_GAME_BYTES");

static int Active(void) { return s_env >= 0 ? s_env : s_on; }

int ThgMotionRecord(void) { return Active(); }

void ThgMotionCapture(SnesMotionRecord *r)
{
  ThgMotion *m = (ThgMotion *)r->game;
  if (!m) return;
  m->map = W(0x1918);
  m->state = W(0x1800);
  const SnesRenderRegisters *g = &r->regs[kSnesMotionLines / 2];
  m->field = (uint8_t)((g->bgmode & 7) == 1 && g->bgXsc[0] == 120 && g->bgXsc[1] == 124);
  /* The field screen is $0810: bit 4 the field engine, bit 2 the in-field
   * menu overlay.  Title, name entry, menus and battles are cuts. */
  m->cut = (uint8_t)(m->state != 0x0810 || (m->state & 0x04) != 0);
}

/* ---- planning a picture between two records ---------------------------- */

typedef struct Plan {
  double c;                                  /* half an output pixel, source px */
  float mx[kSnesMotionLines][4], my[kSnesMotionLines][4];
  uint8_t line[kSnesMotionLines];
  /* OAM entries (0..127) matched by tile+attr word and a small step, and how
   * far each is put back.  An entry is matched only when the previous record
   * has exactly one candidate; a walk-cycle animation frame has none. */
  float sx[128], sy[128];
  uint8_t sprite[128];
  int moved, sprites_moved;
  const char *cut;                           /* why nothing moves, or NULL */
} Plan;

static int Wrap10(int d) { return ((d + 512) & 1023) - 512; }
static int Wrap8(int d) { return ((d + 128) & 255) - 128; }
static int Abs(int v) { return v < 0 ? -v : v; }

/* The OAM x (0..511) / y (0..255) of entry s. */
static void OamXY(const uint16_t *oam, const uint8_t *high_oam, int s,
                  int *x, int *y)
{
  const int sh = (s & 3) * 2;
  *x = (oam[2 * s] & 0xFF) | (int)(((high_oam[s >> 2] >> sh) & 1) << 8);
  *y = oam[2 * s] >> 8;
}

static int Dark(const SnesRenderRegisters *g)
{
  return (g->inidisp & 0x80) || !(g->inidisp & 0x0F);
}

static int SamePicture(const SnesRenderRegisters *a, const SnesRenderRegisters *b)
{
  return a->bgmode == b->bgmode && !memcmp(a->bgXsc, b->bgXsc, 4) &&
         a->bgTileAdr == b->bgTileAdr &&
         a->screenEnabled[0] == b->screenEnabled[0] &&
         a->screenEnabled[1] == b->screenEnabled[1] && a->obsel == b->obsel;
}

/* Fill the plan for a picture at alpha between p and n.  1 when something moves. */
static int MakePlan(const SnesMotionRecord *n, const SnesMotionRecord *p,
                    double alpha, unsigned k, Plan *pl)
{
  memset(pl, 0, sizeof *pl);
  pl->c = 0.5 / (double)k;
  const double back = 1.0 - alpha;
  const ThgMotion *gn = (const ThgMotion *)n->game;
  const ThgMotion *gp = (const ThgMotion *)p->game;
  if (!gn || !gp) { pl->cut = "no data"; return 0; }
  if (gn->cut || gp->cut) { pl->cut = "screen"; return 0; }
  if (gn->map != gp->map) { pl->cut = "map"; return 0; }
  if (!gn->field || !gp->field) { pl->cut = "layout"; return 0; }
  if (n->width != p->width) { pl->cut = "width"; return 0; }
  for (unsigned y = 0; y < kSnesMotionLines; y++) {
    const SnesRenderRegisters *rn = &n->regs[y], *rp = &p->regs[y];
    if ((rn->bgmode & 7) == 7 || (rp->bgmode & 7) == 7) {
      memset(pl, 0, sizeof *pl);
      pl->cut = "mode 7";
      return 0;
    }
    if (Dark(rn) || Dark(rp) || !SamePicture(rn, rp)) continue;
    const int mode = rn->bgmode & 7;
    const int layers = mode == 0 ? 4 : mode == 1 ? 3 : 2;
    for (int l = 0; l < layers; l++) {
      const int dx = Wrap10(rn->hScroll[l] - rp->hScroll[l]);
      const int dy = Wrap10(rn->vScroll[l] - rp->vScroll[l]);
      if ((!dx && !dy) || Abs(dx) > kReach || Abs(dy) > kReach) continue;
      pl->mx[y][l] = (float)(back * dx);
      pl->my[y][l] = (float)(back * dy);
      pl->line[y] = 1;
      pl->moved = 1;
    }
  }
  /* Sprites: match each OAM entry of n to the one entry of p with the same
   * tile+attr word and a position within kReach.  Only a unique match moves;
   * a walk-cycle frame has no match and stays where the game drew it. */
  {
    const uint16_t *on = n->oam[kSnesMotionLines / 2];
    const uint8_t *ohn = n->high_oam[kSnesMotionLines / 2];
    const uint16_t *op = p->oam[kSnesMotionLines / 2];
    const uint8_t *ohp = p->high_oam[kSnesMotionLines / 2];
    if (on && ohn && op && ohp) {
      for (int s = 0; s < 128; s++) {
        int xn, yn;
        OamXY(on, ohn, s, &xn, &yn);
        if (yn >= 0xE0) continue;                /* hidden entry */
        const uint16_t word = on[2 * s + 1];
        int found = 0, count = 0, fx = 0, fy = 0;
        for (int t = 0; t < 128; t++) {
          if (op[2 * t + 1] != word) continue;
          int xp, yp;
          OamXY(op, ohp, t, &xp, &yp);
          if (yp >= 0xE0) continue;
          const int dx = Wrap8((xn & 0xFF) - (xp & 0xFF));
          const int dy = Wrap8(yn - yp);
          if (Abs(dx) > kReach || Abs(dy) > kReach) continue;
          if (++count > 1) break;
          found = 1;
          fx = dx;
          fy = dy;
        }
        if (count != 1 || !found || (!fx && !fy)) continue;
        pl->sx[s] = (float)(back * fx);
        pl->sy[s] = (float)(back * fy);
        pl->sprite[s] = 1;
        pl->sprites_moved++;
      }
    }
  }
  if (!pl->moved && !pl->sprites_moved) { pl->cut = "still"; return 0; }
  return 1;
}

/* OAM entry moved back by m px: position - floor(fx + c + m). */
static void OamFn(void *context, const SnesMotionRecord *record,
                  const SnesMotionPhase *ph, unsigned first_y,
                  uint16_t oam[256], uint8_t high_oam[32])
{
  (void)record;
  (void)first_y;
  const Plan *pl = (const Plan *)context;
  for (int s = 0; s < 128; s++) {
    if (!pl->sprite[s]) continue;
    const int sh = (s & 3) * 2;
    int x = (oam[2 * s] & 0xFF) | (int)(((high_oam[s >> 2] >> sh) & 1) << 8);
    int y = oam[2 * s] >> 8;
    x = (x - (int)floor(ph->fx + pl->c + pl->sx[s])) & 0x1FF;
    y = (y - (int)floor(ph->fy + pl->c + pl->sy[s])) & 0xFF;
    oam[2 * s] = (uint16_t)((x & 0xFF) | y << 8);
    high_oam[s >> 2] = (uint8_t)((high_oam[s >> 2] & ~(1u << sh)) |
                                 (unsigned)(x >> 8) << sh);
  }
}

/* Layer moved back by m px, sampled at the output pixel's centre:
 * scroll + floor(fx + c - m). */
static void LineFn(void *context, const SnesMotionRecord *record,
                   const SnesMotionPhase *ph, unsigned y,
                   SnesRenderRegisters *regs)
{
  (void)record;
  const Plan *pl = (const Plan *)context;
  if (!pl->line[y]) return;
  for (int l = 0; l < 4; l++) {
    if (pl->mx[y][l] != 0)
      regs->hScroll[l] = (uint16_t)(regs->hScroll[l] +
          (int)floor(ph->fx + pl->c - pl->mx[y][l]));
    if (pl->my[y][l] != 0)
      regs->vScroll[l] = (uint16_t)(regs->vScroll[l] +
          (int)floor(ph->fy + pl->c - pl->my[y][l]));
  }
}

typedef struct Cost { unsigned calls, drawn, sprites, planfail; double ms, max_ms; } Cost;
static Cost s_cost;

static double NowMs(void)
{
#ifdef _WIN32
  static LARGE_INTEGER f;
  LARGE_INTEGER c;
  if (!f.QuadPart) QueryPerformanceFrequency(&f);
  QueryPerformanceCounter(&c);
  return (double)c.QuadPart * 1000.0 / (double)f.QuadPart;
#else
  return 0.0;
#endif
}

/* Draw the picture at alpha into a k-times surface.  0: the host shows frame N. */
static int DrawAt(uint8_t *dst, size_t pitch, int w, int h, unsigned k,
                  double alpha)
{
  const SnesMotionRecord *n = SnesMotionLatest();
  const SnesMotionRecord *p = SnesMotionPrevious();
  if (!n || n->refused || n->width != w || n->height != h) return 0;
  if (!p || p->refused) return 0;
  if (alpha > 1) alpha = 1;
  if (alpha < 0) alpha = 0;
  static Plan s_plan;
  s_cost.calls++;
  if (!MakePlan(n, p, alpha, k, &s_plan)) { s_cost.planfail++; return 0; }
  const SnesMotionTransform t = { LineFn, OamFn, NULL };
  const double t0 = NowMs();
  const int ok = SnesMotionRender(n, k, &t, &s_plan, dst, pitch, NULL);
  const double ms = NowMs() - t0;
  s_cost.drawn += ok != 0;
  s_cost.sprites += (unsigned)s_plan.sprites_moved;
  s_cost.ms += ms;
  if (ms > s_cost.max_ms) s_cost.max_ms = ms;
  return ok;
}

/* ---- the host's presentation hooks ------------------------------------- */

static double Refresh(void) { return s_hz_env > 0 ? s_hz_env : s_refresh; }

double ThgMotionPresentationHz(double refresh)
{
  if (refresh > 0) s_refresh = refresh;
  if (!Active()) return 0;
  const double r = Refresh();
  return r >= 65 ? r : 0;   /* a 60 Hz screen already shows every frame once */
}

int ThgMotionPresentationVsync(void) { return Active(); }

/* k from the refresh: the alpha grid is refresh / 60.0988 steps per frame. */
static int ScaleFor(double r)
{
  if (r < 65) return 1;
  if (r < 100) return 4;    /* 75-90 Hz: alpha on fifths, few presents */
  if (r < 130) return 2;    /* 120 Hz: alpha 0.5 */
  if (r < 200) return 3;    /* 144-165 Hz */
  return 4;                 /* 240 Hz: alpha on quarters */
}

int ThgMotionPresentScale(int w, int h)
{
  (void)w; (void)h;
  static int dbg = -1;
  if (dbg < 0) { const char *e = getenv("THG_MOTION_DEBUG"); dbg = e && *e ? 1 : 0; }
  if (!Active()) { if (dbg) fprintf(stderr, "[motion] scale: inactive\n"); return 1; }
  if (s_k_env >= 1 && s_k_env <= kSnesMotionMaxScale) return s_k_env;
  const int k = ScaleFor(Refresh());
  if (dbg) fprintf(stderr, "[motion] scale: refresh=%.3f k=%d\n", Refresh(), k);
  return k;
}

int ThgMotionDrawFrameScaled(uint8_t *dst, size_t pitch, const uint8_t *field,
                             int w, int h, int k, double alpha)
{
  (void)field;
  static int dbg = -1;
  if (dbg < 0) { const char *e = getenv("THG_MOTION_DEBUG"); dbg = e && *e ? 1 : 0; }
  if (dbg) fprintf(stderr, "[motion] scaled k=%d alpha=%.3f w=%d h=%d active=%d\n", k, alpha, w, h, Active());
  if (!Active() || alpha >= 1 || k < 2) return 0;
  return DrawAt(dst, pitch, w, h, (unsigned)k, alpha);
}

/* ---- the option -------------------------------------------------------- */

static const char *const kNames[2] = { "off", "on" };
static const char *const kChoices[2] = { "OFF", "ON" };

static int OptGet(void *ud) { (void)ud; return s_on; }
static void OptSet(void *ud, int value)
{
  (void)ud;
  if (value < 0 || value > 1) return;
  s_on = value;
  snesrecomp_desktop_request_clock_reset();
  char path[1100];
  if (!snesrecomp_exe_dir_path("thg_smooth_motion.txt", path, sizeof path)) return;
  FILE *f = fopen(path, "wb");
  if (!f) { fprintf(stderr, "[motion] cannot write %s\n", path); return; }
  fprintf(f, "%s\n", kNames[value]);
  fclose(f);
}

void ThgMotionOnMachineReady(void)
{
  char path[1100], word[32] = "";
  if (snesrecomp_exe_dir_path("thg_smooth_motion.txt", path, sizeof path)) {
    FILE *f = fopen(path, "r");
    if (f) {
      if (fscanf(f, "%31s", word) == 1) s_on = !strcmp(word, "on");
      fclose(f);
    }
  }
  /* THG_MOTION=0/1 overrides the option; THG_MOTION_HZ=<hz> stands in for the
   * display refresh (headless runs have none); THG_MOTION_K=<k> forces k. */
  const char *e = getenv("THG_MOTION");
  if (e && *e) s_env = atoi(e) != 0;
  e = getenv("THG_MOTION_HZ");
  if (e && *e) s_hz_env = atof(e);
  e = getenv("THG_MOTION_K");
  if (e && *e) s_k_env = atoi(e);
  SnesSettingItem it;
  memset(&it, 0, sizeof it);
  it.kind = kSnesSetting_Choice;
  it.label = "SMOOTH MOTION";
  it.choices = kChoices;
  it.count = 2;
  it.get = OptGet;
  it.set = OptSet;
  it.help = "ON A SCREEN FASTER THAN 60 HZ, DRAWS PICTURES BETWEEN FRAMES SO WALKING GLIDES. "
            "ADDS ONE FRAME OF INPUT LAG; RUN-AHEAD 1 CANCELS IT. NOT WITH A SHADER.";
  snes_settings_menu_add(&it);
}

void ThgMotionOnShutdown(void)
{
  if (s_cost.calls || s_cost.planfail)
    fprintf(stderr, "{\"thg_motion\":{\"calls\":%u,\"drawn\":%u,\"sprites\":%u,\"planfail\":%u,\"mean_ms\":%.3f,\"max_ms\":%.3f}}\n",
            s_cost.calls, s_cost.drawn, s_cost.sprites, s_cost.planfail,
            s_cost.drawn ? s_cost.ms / s_cost.drawn : 0.0, s_cost.max_ms);
}
