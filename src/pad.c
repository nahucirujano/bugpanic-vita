// Physical controls for Mushihimesama Bug Panic 1.0.7 (twin-stick, touch-only on the iPhone).
// The game reads two touch sticks of its own (-[EAGLView touchesBegan/Moved/Ended:] -> gameSceneControlTouch*,
// 0x1b1934 / 0x1b2510 / 0x1b2a78): left stick (move Reco) centred at (75,245) in landscape points, taken by a touch
// within 90 points of it (FIXED: centre stays there; FREE / AUTO-CORRECT: the centre is where the finger lands); right
// stick (aim; holding it fills CHARGE, releasing it throws the seed) at about (405,245); the LOCK ON / DIRECT icon at
// about (163,300) and Pause at about (455,17) (positions measured on the touchHLE screenshots, 480x320).
// The port does not write any game variable: it adds "virtual fingers" to the real touches (input.c), so the game's own
// stick code (dead zone, JOYSTICK option, speed, charge) does everything as on the iPhone.
//   Left stick  -> a finger on the left stick, moved from the centre by the stick deflection.
//   Right stick -> a finger on the right stick; when the stick goes back to the centre the finger is lifted at the last
//                  aimed position (the throw keeps the aim).
//   AIM MODE: CURSOR + BUTTON (default: the stick moves the aim, R charges and throws) or STICK ONLY (as the iPhone).
//   LOCK / DIRECT button (default L): tap on the icon.   START: tap on Pause.
// Scene number: int behind the pointer slot BP_SEQ_SLOT (ds.h): 9 = gameplay (the only scene where -[EAGLView
// touchesBegan:] calls gameSceneControlTouchBegan).
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>
#include "objc.h"

#define G(a) (g_base + (a) - g_vmbase)
#define LSTICK_X 75.0f
#define LSTICK_Y 245.0f
#define RSTICK_X 405.0f
#define RSTICK_Y 245.0f
#define STICK_R  45.0f     // finger offset at full deflection (points); to be checked against the game's stick radius
#define DEAD     0.22f     // Vita stick dead zone (fraction of full deflection)
#define ICON_LOCK_X 163.0f
#define ICON_LOCK_Y 300.0f
#define PAUSE_X 455.0f
#define PAUSE_Y 17.0f
#define RESUME_X 240.0f
#define RESUME_Y 121.0f

static uint32_t g_frame;
static int g_physical = 1;
static int g_pause_mode;           // START tapped Pause: the pointer drives the pause menu, the sticks are not sent
int pad_scene(void) {
  if (!g_base) return -1;
  uint32_t p = *(volatile uint32_t *)G(BP_SEQ_SLOT);
  if (p < g_base || p + 4 > g_base + g_vmsize) return -1;
  return *(volatile int32_t *)(uintptr_t)p;
}
int pad_in_play(void) { int s = pad_scene(); return s == 9 && !g_pause_mode; }
int pad_run_active(void) { int s = pad_scene(); return s == 9 || s == 0x21; }   // gameplay (and Bug Battle's scene)
int pad_game_paused(void) { return g_pause_mode && pad_scene() == 9; }
int pad_can_pause(void) { return pad_in_play(); }
int pad_layout(void) { return 2; }
int pad_idle_in_run(void) { return 0; }
int pad_pointer_mode(void) { return 1; }   // the pointer itself is limited in input.c (d-pad only during play)
int pad_physical(void) { return g_physical; }
void pad_set_physical(int p) {
  if (p == g_physical) return;
  g_physical = p;
  // (build 1c: touching the screen with a stick tilted switched the mode every frame: 43000 log lines)
  static int n; static uint32_t t0; uint32_t now = sceKernelGetProcessTimeLow() / 1000000;
  if (now != t0) { t0 = now; n = 0; }
  if (n++ < 2) dslogv("controls: %s", p ? "physical" : "touch screen");
}
void pad_orient_changed(void) {}
void pad_set_focus_delay(int arcade) { (void)arcade; }
void pad_set_autoshot(int on) { (void)on; }
int pad_autoshot_on(void) { return 0; }
void pad_patch_code(void) { dslog("controls: Bug Panic sticks = virtual touches (left stick move, right stick aim/charge), no code patches"); }

// ---- virtual fingers (read by input.c every touch poll) ----
#define VF_LEFT 0x10010
#define VF_RIGHT 0x10011
#define VF_TAP 0x10012
static struct { int down; float x, y; } g_vl, g_vr;
static int g_tap_frames; static float g_tap_x, g_tap_y;
static void tap(float x, float y, const char *why) { g_tap_x = x; g_tap_y = y; g_tap_frames = 4; dslogv("controls: %s -> tap (%d,%d)", why, (int)x, (int)y); }
int pad_fingers(float *x, float *y, int *id, int max) {
  int n = 0;
  if (g_vl.down && n < max) { x[n] = g_vl.x; y[n] = g_vl.y; id[n++] = VF_LEFT; }
  if (g_vr.down && n < max) { x[n] = g_vr.x; y[n] = g_vr.y; id[n++] = VF_RIGHT; }
  if (g_tap_frames > 0 && n < max) { x[n] = g_tap_x; y[n] = g_tap_y; id[n++] = VF_TAP; g_tap_frames--; }
  return n;
}
// a real touch while paused: the player uses the touch screen for the pause menu
void pad_touch_seen(void) { if (g_pause_mode) { g_pause_mode = 0; dslogv("controls: pause menu used by touch"); } }
void pad_request_pause(void) {
  if (pad_scene() != 9 || g_pause_mode) return;
  tap(PAUSE_X, PAUSE_Y, "START = Pause"); g_pause_mode = 1;
}
// x released on the pause menu with the pointer (input.c): Resume or World Map leave the pause menu
void pad_pointer_tap(float x, float y) {
  if (!g_pause_mode) return;
  if (fabsf(x - RESUME_X) < 75 && fabsf(y - RESUME_Y) < 22) { g_pause_mode = 0; dslogv("controls: Resume (pointer)"); }
}

static float stick(int v) { float f = (v - 128) / 127.0f; return f < -1 ? -1 : f > 1 ? 1 : f; }
// Left stick -> finger on the move stick: offset proportional to the tilt (up to STICK_R).
static void left_finger(float ax, float ay, float *lx, float *ly, int *lift) {
  float m = sqrtf(ax * ax + ay * ay);
  if (m > 1) { ax /= m; ay /= m; m = 1; }
  if (*lift) { *lift = 0; g_vl.down = 0; return; }
  if (m > DEAD) {
    if (!g_vl.down) { g_vl.down = 1; g_vl.x = LSTICK_X; g_vl.y = LSTICK_Y; *lx = g_vl.x; *ly = g_vl.y; return; }   // begins at the centre
    float k = (m - DEAD) / (1 - DEAD);
    g_vl.x = LSTICK_X + ax / m * k * STICK_R; g_vl.y = LSTICK_Y + ay / m * k * STICK_R;
    *lx = g_vl.x; *ly = g_vl.y;
  } else if (g_vl.down) { g_vl.x = *lx; g_vl.y = *ly; *lift = 1; }
}
// Right stick -> finger on the aim stick. The game throws the seed at 3 x the finger's distance from where the touch
// began (gameSceneControlTouchMoved, game+0x1b29bc: target = Reco + 3 x offset, clamped to the 480x320 screen); on
// the iPhone the finger can travel far beyond the stick's ring.
// AIM MODE (Options menu):
//  CURSOR + BUTTON (default, build 1e; user 19-12-2026): the right stick MOVES the aim point (slow with a small
//   tilt, fast at full tilt; AIM SENSITIVITY 1-10 sets the speed); with the stick at rest the aim stays where it is,
//   relative to Reco (as the finger on the iPhone). The port draws the game's DIRECT reticle there, half transparent.
//   Each press of the CHARGE BUTTON (default R) is a new touch: down at the stick centre for one frame (the game
//   measures the range from where the touch began), then at the aim; the aim keeps moving with the stick while the
//   button is held, so the reticle can sweep over enemies to mark them (a big enemy is marked up to 3 times by
//   keeping the reticle on it); releasing the button throws. No need to centre the stick between throws.
//   (build 1d's "position" aiming mapped the whole 0-600 range onto the stick travel: too sensitive, user 19-12-2026)
//  (STICK ONLY, as the iPhone, was removed in build 1f, user 20-12-2026: on the way back to the centre the stick
//   passes through smaller tilts, so short throws fell short. The touch screen stick works as on the iPhone.)
// Reco's position on the screen: the same values the game uses there: player = *(id *)*(0x31acdc), -mx / -my (16.16
// fixed), minus the scroll *(int *)*(0x31ab94), *(int *)*(0x31ab98).
#define P_SLOT 0x31acdcu
#define SCROLL_X_SLOT 0x31ab94u
#define SCROLL_Y_SLOT 0x31ab98u
static int in_game(uint32_t p) { return p >= g_base && p + 4 <= g_base + g_vmsize && !(p & 3); }   // a slot in the game's image
static int heap_ok(uint32_t p) { return p >= 0x80000000u && p < 0xe0000000u && !(p & 3); }
static int g_reco_ok; static float g_reco_x, g_reco_y;
static void reco_read(void) {
  g_reco_ok = 0;
  if (!g_base) return;
  uint32_t p = *(volatile uint32_t *)G(P_SLOT); if (!in_game(p)) return;
  uint32_t obj = *(volatile uint32_t *)(uintptr_t)p; if (!heap_ok(obj) || !heap_ok(*(volatile uint32_t *)(uintptr_t)obj)) return;
  uint32_t sx = *(volatile uint32_t *)G(SCROLL_X_SLOT), sy = *(volatile uint32_t *)G(SCROLL_Y_SLOT);
  if (!in_game(sx) || !in_game(sy)) return;
  static SEL smx, smy; if (!smx) { smx = sel_registerName("mx"); smy = sel_registerName("my"); }
  IMP fx = msg_lookup((id)(uintptr_t)obj, smx), fy = msg_lookup((id)(uintptr_t)obj, smy); if (!fx || !fy) return;
  int32_t mx = (int32_t)(intptr_t)((id (*)(id, SEL))fx)((id)(uintptr_t)obj, smx);
  int32_t my = (int32_t)(intptr_t)((id (*)(id, SEL))fy)((id)(uintptr_t)obj, smy);
  g_reco_x = (mx >> 16) - *(volatile int32_t *)(uintptr_t)sx; g_reco_y = (my >> 16) - *(volatile int32_t *)(uintptr_t)sy;
  g_reco_ok = g_reco_x > -100 && g_reco_x < 580 && g_reco_y > -100 && g_reco_y < 420;
  static int benched;   // build 1m: cost of a message through the port vs a direct call, once (gl.c slowdown check)
  if (DS_VERBOSE && !benched && g_reco_ok) {   // (test builds only)
    benched = 1; const int N = 4000; volatile int32_t sink = 0; extern void ios_objc_msgSend(void); extern void gfx_set_msg_cost(double);
    id o = (id)(uintptr_t)obj; id (*direct)(id, SEL) = (id (*)(id, SEL))fx, (*viamsg)(id, SEL) = (id (*)(id, SEL))(uintptr_t)ios_objc_msgSend;
    uint64_t t0 = sceKernelGetProcessTimeWide();
    for (int i = 0; i < N; i++) sink += (int32_t)(intptr_t)direct(o, smx);
    uint64_t t1 = sceKernelGetProcessTimeWide();
    for (int i = 0; i < N; i++) sink += (int32_t)(intptr_t)viamsg(o, smx);
    uint64_t t2 = sceKernelGetProcessTimeWide();
    double c = ((double)(t2 - t1) - (double)(t1 - t0)) / N; if (c < 0) c = 0; (void)sink;
    gfx_set_msg_cost(c);
    extern double ic_bench(id, SEL, uint32_t (*)(id, SEL)); extern void gfx_set_ic_cost(double);   // build 1n
    gfx_set_ic_cost(ic_bench(o, smx, (uint32_t (*)(id, SEL))fx));
  }
  static int n; if (n < 3) { n++; dslog("aim: Reco on screen at (%d,%d) (mx %#x my %#x)", (int)g_reco_x, (int)g_reco_y, mx, my); }
}
static float g_tx, g_ty;   // cursor aim: target offset from Reco (screen points)
static float g_aim_x, g_aim_y;   // finger offset from the stick centre (points)
static int g_reticle_on;
// On-screen sticks and the port's reticle (build 1f, user 20-12-2026): the game's touch stick of a side is hidden
// while that side is played with the Vita's physical stick, and shown again as soon as the touch screen is touched on
// that half of the screen (the game's FREE mode puts the stick where the touch begins, so the half, not the stick's
// corner, is the zone). The port's reticle is hidden after a throw by touch until the right stick or the CHARGE
// BUTTON is used again. Only drawing is affected: the touches reach the game unchanged.
static int g_phys_l, g_phys_r, g_touch_aim;
void pad_touch_at(float x, float y) {
  (void)y;
  if (x < 240) g_phys_l = 0; else { g_phys_r = 0; g_touch_aim = 1; }
}
int pad_hide_stick(int right) { return pad_in_play() && (right ? g_phys_r : g_phys_l); }
// Throw point while charging with the CHARGE BUTTON (build 1j: gl.c tints the game's charge reticle drawn there).
static int g_btn_charge;
int pad_charge_point(float *x, float *y) {
  if (!g_btn_charge || !g_vr.down || !g_reco_ok || !pad_in_play()) return 0;
  float X = g_reco_x + g_tx, Y = g_reco_y + g_ty;
  if (X < 0) X = 0; if (X > 480) X = 480; if (Y < 0) Y = 0; if (Y > 320) Y = 320;
  *x = X; *y = Y; return 1;
}
int pad_reticle(float *x, float *y, float *a) {
  if (!g_reticle_on || !g_reco_ok) return 0;
  float X = g_reco_x + g_tx, Y = g_reco_y + g_ty;
  if (X < 0) X = 0; if (X > 480) X = 480; if (Y < 0) Y = 0; if (Y > 320) Y = 320;   // as the game clamps its target
  *x = X; *y = Y; *a = 0.5f; return 1;
}
static void cursor_move(float ax, float ay, float dt) {
  extern int ov_aim_sens(void);
  static const float speed[3] = {280, 370, 490};   // SLOW / MEDIUM / FAST, points per second at full tilt (build 1e levels 5 / 6 / 7)
  float m = sqrtf(ax * ax + ay * ay);
  if (m > 1) { ax /= m; ay /= m; m = 1; }
  if (m > DEAD) {
    float k = (m - DEAD) / (1 - DEAD), sp = speed[ov_aim_sens() - 1] * k * k;   // square: fine control near the centre
    g_tx += ax / m * sp * dt; g_ty += ay / m * sp * dt;
  }
  float r = sqrtf(g_tx * g_tx + g_ty * g_ty); if (r > 600) { g_tx *= 600 / r; g_ty *= 600 / r; }
  if (g_reco_ok) {   // keep the target on the screen (the game clamps it there anyway)
    if (g_reco_x + g_tx < 0) g_tx = -g_reco_x; if (g_reco_x + g_tx > 480) g_tx = 480 - g_reco_x;
    if (g_reco_y + g_ty < 0) g_ty = -g_reco_y; if (g_reco_y + g_ty > 320) g_ty = 320 - g_reco_y;
  }
}
static void right_cursor(float ax, float ay, int btn, float dt, int *lift) {
  cursor_move(ax, ay, dt);
  g_aim_x = g_tx / 3; g_aim_y = g_ty / 3;
  if (*lift) { *lift = 0; g_vr.down = 0; return; }
  if (btn) {
    if (!g_vr.down) { g_vr.down = 1; g_vr.x = RSTICK_X; g_vr.y = RSTICK_Y; return; }   // the touch begins at the centre
    g_vr.x = RSTICK_X + g_aim_x; g_vr.y = RSTICK_Y + g_aim_y;
  } else if (g_vr.down) { g_vr.x = RSTICK_X + g_aim_x; g_vr.y = RSTICK_Y + g_aim_y; *lift = 1; }   // released: throw
}
void pad_update(uint32_t b, int lx, int ly, int rx, int ry) {
  g_frame++;
  int sc = pad_scene();
  static int last_sc = -2;
  if (sc != last_sc) {
    dslog("game: scene %d%s", sc, sc == 9 ? " (gameplay: sticks on)" : "");
    if (sc == 9 && last_sc != 9) { g_tx = 0; g_ty = -90; }   // new play: the aim starts a little ahead of Reco
    last_sc = sc; if (sc != 9) g_pause_mode = 0;
  }
  static uint32_t prev; uint32_t pr = b & ~prev; prev = b;
  static uint64_t t_last; uint64_t now = sceKernelGetProcessTimeWide();
  float dt = t_last ? (now - t_last) / 1e6f : 1 / 60.0f; t_last = now; if (dt > 0.05f) dt = 0.05f;
  extern uint32_t ov_btn(int);
  static float llx, lly; static int llift, rlift;
  g_reticle_on = 0;
  if (sc != 9 || g_pause_mode) {
    if (g_vl.down || g_vr.down) { g_vl.down = g_vr.down = 0; llift = rlift = 0; }
    return;
  }
  int sel = (b & SCE_CTRL_SELECT) != 0;
  left_finger(stick(lx), stick(ly), &llx, &lly, &llift);
  uint32_t cb = ov_btn(1);
  int chg = cb && (b & cb) && !sel;
  { float m = hypotf(stick(lx), stick(ly)); if (m > DEAD) g_phys_l = 1; }
  { float m = hypotf(stick(rx), stick(ry)); if (m > DEAD || chg) { g_phys_r = 1; g_touch_aim = 0; } }
  reco_read();
  right_cursor(stick(rx), stick(ry), chg, dt, &rlift);
  g_btn_charge = chg;
  g_reticle_on = !g_vr.down && !g_touch_aim;   // while charging the game draws its own reticle; hidden after a touch throw
  uint32_t lk = ov_btn(0);
  if (lk && (pr & lk) && !sel) tap(ICON_LOCK_X, ICON_LOCK_Y, "LOCK ON / DIRECT");
  static int n; if ((g_vl.down || g_vr.down) && n < 6) { n++; dslogv("controls: sticks -> left %s (%d,%d) right %s (%d,%d)", g_vl.down ? "down" : "up",
      (int)g_vl.x, (int)g_vl.y, g_vr.down ? "down" : "up", (int)g_vr.x, (int)g_vr.y); }
}
void pad_resume(void) {
  if (!g_pause_mode) return;
  tap(RESUME_X, RESUME_Y, "START / circle = RESUME"); g_pause_mode = 0;
}
