// Options menu (port menu) for Mushihimesama Bug Panic: opened by pressing and releasing SELECT alone. Same look as the
// shmup ports (black panel, thin gold frame, button icons on the right). Settings in ux0:data/bugpanic/options.txt.
// Bug Panic (user, 19-12-2026): no FRAME DELAY (casual game: the display uses vitaGL's 3 buffers), no HIGHSCORES /
// UNLOCK ALL for now. Rows: the LOCK ON / DIRECT button, the CHARGE BUTTON (held: charges at the right stick aim;
// released: throws; build 1d, user: any button, not only R), AIM SENSITIVITY (build 1e; 1f: SLOW / MEDIUM / FAST, AIM MODE removed), Default Setting, EXIT. Full control customisation later.
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <psp2/ctrl.h>
#include <psp2/io/fcntl.h>
#include "ds.h"
#include "font.h"

#define MENU_W 440
#define MENU_H 280
static int g_pw = MENU_W, g_ph = MENU_H;
#define PW g_pw
#define PH g_ph
void ov_size(int *w, int *h) { *w = PW; *h = PH; }
int ov_unlock_all(void) { return 0; }
// FRAME DELAY is not offered: the display keeps vitaGL's 3 buffers (the shmup ports' default "3V")
int ov_frame_delay(void) { return 2; }
const char *ov_frame_delay_name(void) { return "3 buffers (fixed)"; }
void ov_mark_applied(void) {}
int ov_test_custom_clear(void) { return 0; }
int ov_test_flag(const char *name) { (void)name; return 1; }
int ov_test_retina(void) { return 0; }
int ov_tate_rotate(void) { return 0; }
void ov_set_tate_rotate(int v) { (void)v; }

enum { A_LOCK, A_CHARGE, NACT };
static const uint32_t g_def_btn[NACT] = {SCE_CTRL_LTRIGGER, SCE_CTRL_RTRIGGER};
// Build 1f (user, 20-12-2026): AIM MODE STICK ONLY removed (unreliable: the stick passes through smaller tilts on
// its way back to the centre, so the throw fell short); the right stick always moves the aim cursor.
// AIM SENSITIVITY: SLOW / MEDIUM / FAST = build 1e's levels 5 / 6 / 7 (1-4 too slow, 8-10 too fast).
#define SENS_DEF 2
static int g_sens = SENS_DEF;   // 1 SLOW, 2 MEDIUM, 3 FAST
static const char *g_sens_name[4] = {"", "SLOW", "MEDIUM", "FAST"};
int ov_aim_sens(void) { return g_sens < 1 ? 1 : g_sens > 3 ? 3 : g_sens; }
// RETICLE COLOR (build 1h, user 21-12-2026: in the ice world the white reticle is hard to see). The game's DIRECT
// reticle is white, so it is tinted exactly.
#define NCOL 6
static int g_rcol;   // 0 WHITE (default)
static const char *g_col_name[NCOL] = {"WHITE", "RED", "YELLOW", "GREEN", "CYAN", "BLACK"};
static const float g_col_rgb[NCOL][3] = {{1, 1, 1}, {1, 0.15f, 0.15f}, {1, 0.95f, 0.1f}, {0.2f, 1, 0.2f}, {0.1f, 0.9f, 1}, {0, 0, 0}};
void ov_reticle_rgb(float *rgb) { int i = g_rcol >= 0 && g_rcol < NCOL ? g_rcol : 0; rgb[0] = g_col_rgb[i][0]; rgb[1] = g_col_rgb[i][1]; rgb[2] = g_col_rgb[i][2]; }
static uint32_t g_btn[NACT];
static const uint32_t ASSIGNABLE = SCE_CTRL_CROSS | SCE_CTRL_CIRCLE | SCE_CTRL_SQUARE | SCE_CTRL_TRIANGLE | SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER;
#define CFG GAME_DIR "/options.txt"
uint32_t ov_btn(int a) { return a >= 0 && a < NACT ? g_btn[a] : 0; }
static const struct { const char *name; uint32_t b; } g_names[] = {
  {"CROSS", SCE_CTRL_CROSS}, {"CIRCLE", SCE_CTRL_CIRCLE}, {"SQUARE", SCE_CTRL_SQUARE}, {"TRIANGLE", SCE_CTRL_TRIANGLE},
  {"L", SCE_CTRL_LTRIGGER}, {"R", SCE_CTRL_RTRIGGER}, {"NONE", 0}};
static const char *g_keys[NACT] = {"lock_direct", "charge_button"};
static const char *bname(uint32_t b) { for (unsigned i = 0; i < sizeof g_names / sizeof g_names[0]; i++) if (g_names[i].b == b) return g_names[i].name; return "NONE"; }
static void defaults(void) { memcpy(g_btn, g_def_btn, sizeof g_btn); g_sens = SENS_DEF; g_rcol = 0; }
// Test builds: "test_infinite_lives=on" in options.txt (not in the menu; written back as it was read; ignored in
// release builds), as in the Futari / Black Label ports. Used by mushi.c (-[reco death]).
static char g_tl[16];
int ov_test_lives(void) { return !PORT_RELEASE && !strcmp(g_tl, "on"); }
static void cfg_save(void) {
  SceUID fd = sceIoOpen(CFG, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0777); if (fd < 0) return;
  char o[256]; int n = 0;
  for (int a = 0; a < NACT; a++) n += snprintf(o + n, sizeof o - n, "%s=%s\n", g_keys[a], bname(g_btn[a]));
  n += snprintf(o + n, sizeof o - n, "aim_sensitivity=%s\nreticle_color=%s\n", g_sens_name[ov_aim_sens()], g_col_name[g_rcol]);
  if (g_tl[0]) n += snprintf(o + n, sizeof o - n, "test_infinite_lives=%s\n", g_tl);
  sceIoWrite(fd, o, n); sceIoClose(fd);
}
void ov_init(void) {
  defaults();
  char b[512] = {0}; SceUID fd = sceIoOpen(CFG, SCE_O_RDONLY, 0);
  if (fd >= 0) {
    sceIoRead(fd, b, sizeof b - 1); sceIoClose(fd);
    for (char *l = b; l && *l; ) {
      char k[32], v[32];
      if (sscanf(l, " %31[^=]=%31s", k, v) == 2) {
        if (!strcmp(k, "test_infinite_lives")) snprintf(g_tl, sizeof g_tl, "%s", v);
        if (!strcmp(k, "reticle_color")) { g_rcol = 0; for (int i = 0; i < NCOL; i++) if (!strcmp(v, g_col_name[i])) g_rcol = i; }
        if (!strcmp(k, "aim_sensitivity")) { g_sens = SENS_DEF; for (int i = 1; i <= 3; i++) if (!strcmp(v, g_sens_name[i])) g_sens = i; }
        for (int a = 0; a < NACT; a++) if (!strcmp(k, g_keys[a]))
          for (unsigned i = 0; i < sizeof g_names / sizeof g_names[0]; i++) if (!strcmp(v, g_names[i].name)) g_btn[a] = g_names[i].b;
      }
      l = strchr(l, '\n'); if (l) l++;
    }
  }
  dslog("controls: left stick = move, right stick = aim cursor, AIM SENSITIVITY %s, RETICLE COLOR %s, CHARGE BUTTON %s, LOCK ON / DIRECT %s, START = pause - SELECT opens the Options menu",
        g_sens_name[ov_aim_sens()], g_col_name[g_rcol], bname(g_btn[A_CHARGE]), bname(g_btn[A_LOCK]));
  if (g_tl[0]) dslog("test: infinite lives %s (options.txt test_infinite_lives=%s)", ov_test_lives() ? "ON" : "OFF", g_tl);
}

// ---- state ----
static int g_open, g_sel, g_wait, g_dirty = 1, g_changed;
enum { R_LOCK, R_CHARGE, R_SENS, R_COL, R_DEF, R_BACK, NROW };
int ov_is_open(void) { return g_open; }
void ov_open(void) { if (!g_open) { g_open = 1; g_sel = 0; g_wait = 0; g_dirty = 1; g_changed = 0; dslog("options menu: open"); } }
static void ov_close(void) { g_open = 0; g_wait = 0; if (g_changed) cfg_save(); dslog("options menu: closed%s", g_changed ? " (saved)" : ""); }
static void assign(int a, uint32_t b) {
  for (int o = 0; o < NACT; o++) if (o != a && g_btn[o] == b) g_btn[o] = 0;   // one button, one action
  g_btn[a] = b; g_changed = 1;
}
static void activate(int row) {
  if (row == R_LOCK || row == R_CHARGE) g_wait = 1;
  else if (row == R_SENS) { g_sens = g_sens % 3 + 1; g_changed = 1; dslog("controls: AIM SENSITIVITY %s", g_sens_name[g_sens]); }
  else if (row == R_COL) { g_rcol = (g_rcol + 1) % NCOL; g_changed = 1; dslog("controls: RETICLE COLOR %s", g_col_name[g_rcol]); }
  else if (row == R_DEF) { defaults(); g_changed = 1; }
  else if (row == R_BACK) ov_close();
  g_dirty = 1;
}
int ov_buttons(uint32_t held, uint32_t pressed) {
  if (!g_open) return 0;
  static int rep;
  if (g_wait && (held & SCE_CTRL_SELECT) && (pressed & SCE_CTRL_CROSS)) { assign(g_sel, 0); g_wait = 0; g_dirty = 1; return 1; }
  if (held & SCE_CTRL_SELECT) return 1;
  if (g_wait) {
    uint32_t b = pressed & ASSIGNABLE;
    if (b) { b &= -b; assign(g_sel, b); g_wait = 0; g_dirty = 1; }
    return 1;
  }
  uint32_t ud = held & (SCE_CTRL_UP | SCE_CTRL_DOWN);
  int step = 0;
  if (pressed & SCE_CTRL_UP) step = -1; else if (pressed & SCE_CTRL_DOWN) step = 1;
  else if (ud && ++rep > 20 && rep % 5 == 0) step = (held & SCE_CTRL_UP) ? -1 : 1;
  if (!ud) rep = 0;
  if (step) { g_sel = (g_sel + step + NROW) % NROW; g_dirty = 1; }
  if (g_sel == R_SENS && (pressed & (SCE_CTRL_LEFT | SCE_CTRL_RIGHT))) {   // left / right: one step down / up
    int d = (pressed & SCE_CTRL_RIGHT) ? 1 : -1; int n = g_sens + d;
    if (n >= 1 && n <= 3) { g_sens = n; g_changed = 1; g_dirty = 1; dslog("controls: AIM SENSITIVITY %s", g_sens_name[g_sens]); }
  }
  if (g_sel == R_COL && (pressed & (SCE_CTRL_LEFT | SCE_CTRL_RIGHT))) {
    g_rcol = (g_rcol + ((pressed & SCE_CTRL_RIGHT) ? 1 : NCOL - 1)) % NCOL; g_changed = 1; g_dirty = 1; dslog("controls: RETICLE COLOR %s", g_col_name[g_rcol]);
  }
  if (pressed & SCE_CTRL_CROSS) activate(g_sel);
  else if (pressed & SCE_CTRL_CIRCLE) { ov_close(); g_dirty = 1; }
  return 1;
}
#define ROW_Y0 62
#define ROW_H 28
static int row_y(int r) { return r < R_DEF ? ROW_Y0 + r * ROW_H : ROW_Y0 + R_DEF * ROW_H + 18 + (r - R_DEF) * ROW_H; }
void ov_touch(float px, float py) {
  if (!g_open || px < 0 || py < 0 || px >= PW || py >= PH) return;
  for (int r = 0; r < NROW; r++) if (py >= row_y(r) - 4 && py < row_y(r) + ROW_H - 4) {
    if (g_wait) return;
    g_sel = r; activate(r); return;
  }
}

// ---- drawing (CPU, RGBA) ----
static uint8_t *g_px;
static void put(int x, int y, int r, int g, int b, float a) {
  if (x < 0 || y < 0 || x >= PW || y >= PH || a <= 0) return;
  uint8_t *p = g_px + (y * PW + x) * 4; if (a > 1) a = 1;
  p[0] = p[0] + (r - p[0]) * a; p[1] = p[1] + (g - p[1]) * a; p[2] = p[2] + (b - p[2]) * a; p[3] = 255;
}
static float seg_d(float px, float py, float ax, float ay, float bx, float by) {
  float dx = bx - ax, dy = by - ay, t = ((px - ax) * dx + (py - ay) * dy) / (dx * dx + dy * dy);
  if (t < 0) t = 0; if (t > 1) t = 1; float ex = ax + t * dx - px, ey = ay + t * dy - py; return sqrtf(ex * ex + ey * ey);
}
// PlayStation-style button: dark disc with the coloured symbol (shoulder buttons: grey rounded key with the letter)
static void icon(int cx, int cy, uint32_t b) {
  if (b == SCE_CTRL_LTRIGGER || b == SCE_CTRL_RTRIGGER) {
    for (int y = cy - 11; y <= cy + 11; y++) for (int x = cx - 16; x <= cx + 16; x++) {
      float dx = fabsf(x - cx) - 10, dy = fabsf(y - cy) - 5, d = sqrtf(fmaxf(dx, 0) * fmaxf(dx, 0) + fmaxf(dy, 0) * fmaxf(dy, 0)) - 6;
      put(x, y, 200, 200, 205, 0.5f - d);
    }
    font_draw(g_px, PW, PH, PW * 4, b == SCE_CTRL_LTRIGGER ? "L" : "R", cx - 16, cy - 12, 32, 18, 0x303030FF, 1, 32, 1);
    return;
  }
  int r = 13, cr = 255, cg = 255, cb = 255;
  if (b == SCE_CTRL_CROSS) { cr = 120; cg = 160; cb = 255; } else if (b == SCE_CTRL_CIRCLE) { cr = 255; cg = 95; cb = 95; }
  else if (b == SCE_CTRL_SQUARE) { cr = 235; cg = 130; cb = 210; } else if (b == SCE_CTRL_TRIANGLE) { cr = 60; cg = 220; cb = 175; }
  for (int y = cy - r - 1; y <= cy + r + 1; y++) for (int x = cx - r - 1; x <= cx + r + 1; x++) {
    float d = sqrtf((x - cx) * (x - cx) + (y - cy) * (y - cy));
    put(x, y, 230, 230, 230, r + 0.5f - d);          // light rim
    put(x, y, 35, 35, 40, r - 1.5f - d);             // dark disc
    float s = 1e9f;
    if (b == SCE_CTRL_CROSS) s = fminf(seg_d(x, y, cx - 6, cy - 6, cx + 6, cy + 6), seg_d(x, y, cx - 6, cy + 6, cx + 6, cy - 6));
    else if (b == SCE_CTRL_CIRCLE) s = fabsf(d - 6.5f);
    else if (b == SCE_CTRL_SQUARE) { float ax = fabsf(x - cx), ay = fabsf(y - cy); s = fabsf(fmaxf(ax, ay) - 5.5f); }
    else if (b == SCE_CTRL_TRIANGLE) { float t0x = cx, t0y = cy - 7, t1x = cx - 7, t1y = cy + 5, t2x = cx + 7, t2y = cy + 5;
      s = fminf(seg_d(x, y, t0x, t0y, t1x, t1y), fminf(seg_d(x, y, t1x, t1y, t2x, t2y), seg_d(x, y, t2x, t2y, t0x, t0y))); }
    if (s < 1e8f) put(x, y, cr, cg, cb, 2.0f - s);
  }
}
// spaced capitals, like the original menus
static void text(const char *t, int x, int y, float size, uint32_t rgba, int spacing) {
  char c[2] = {0, 0};
  for (; *t; t++) {
    c[0] = *t; float w, h; font_measure(c, size, 1000, 1, &w, &h);
    if (*t == ' ') w = size * 0.45f;
    font_draw(g_px, PW, PH, PW * 4, c, x + 1, y + 2, 0, size, 0x00000090, 0, 1000, 1);   // shadow
    font_draw(g_px, PW, PH, PW * 4, c, x, y, 0, size, rgba, 0, 1000, 1);
    x += (int)w + spacing;
  }
}
static int text_w(const char *t, float size, int spacing) {   // width of text() output
  char c[2] = {0, 0}; int x = 0;
  for (; *t; t++) { c[0] = *t; float w, h; font_measure(c, size, 1000, 1, &w, &h); if (*t == ' ') w = size * 0.45f; x += (int)w + spacing; }
  return x - spacing;
}
static void frame_panel(void) {
  // black panel with a thin gold double frame and small rounded corners (Xbox 360 Futari menus)
  for (int y = 0; y < PH; y++) for (int x = 0; x < PW; x++) {
    float cx = fminf(x, PW - 1 - x), cy = fminf(y, PH - 1 - y);
    float e = (cx < 8 && cy < 8) ? 8 - sqrtf((8 - cx) * (8 - cx) + (8 - cy) * (8 - cy)) : fminf(cx, cy);   // distance to the edge
    uint8_t *p = g_px + (y * PW + x) * 4;
    // outside the rounded box: fully transparent (the bezel or the game shows through); the rounded edge is
    // antialiased (coverage from the distance), so no jagged or coloured remains at the corners
    float cov = e + 0.5f; if (cov <= 0) { p[0] = p[1] = p[2] = p[3] = 0; continue; } if (cov > 1) cov = 1;
    if (e < 0) e = 0;
    p[0] = p[1] = p[2] = 6; p[3] = 245;
    float shade = 0.75f + 0.25f * (1 - (float)y / PH);   // gold a bit brighter at the top
    if (e < 3.2f) { float k = e < 1 ? 0.55f : 1.0f; p[0] = 196 * k * shade; p[1] = 160 * k * shade; p[2] = 92 * k * shade; p[3] = 255; }
    else if (e >= 5 && e < 6.2f) { p[0] = 150 * shade; p[1] = 120 * shade; p[2] = 66 * shade; p[3] = 245; }
    p[3] = (uint8_t)(p[3] * cov + 0.5f);
  }
}
static void render_menu(void) {
  uint32_t W = 0xEDEDEDFF, Y = 0xFFE628FF, G = 0x9A9A9AFF;
  text("Options", 26, 20, 17, W, 1);
  static const char *lab[NROW] = {"LOCK ON / DIRECT", "CHARGE BUTTON", "AIM SENSITIVITY", "RETICLE COLOR", "Default Setting", "EXIT"};
  for (int r = 0; r < NROW; r++) {
    int y = row_y(r);
    text(lab[r], 26, y, 17, r == g_sel ? Y : W, 1);
    if (r == R_LOCK || r == R_CHARGE) {
      int ix = PW - 52;
      if (g_wait && r == g_sel) text("?", ix - 5, y, 17, Y, 0);
      else if (g_btn[r]) icon(ix, y + 10, g_btn[r]);
      else text("-", ix - 4, y, 17, G, 0);
    } else if (r == R_SENS) {
      char v[16]; snprintf(v, sizeof v, "< %s >", g_sens_name[ov_aim_sens()]);
      text(v, PW - 36 - text_w(v, 17, 1), y, 17, r == g_sel ? Y : W, 1);
    } else if (r == R_COL) {
      char v[16]; snprintf(v, sizeof v, "< %s >", g_col_name[g_rcol]);
      text(v, PW - 36 - text_w(v, 17, 1), y, 17, r == g_sel ? Y : W, 1);
    }
  }
  const char *help = g_wait ? "Press the button for this action (SELECT + X: none)" : (g_sel == R_SENS || g_sel == R_COL) ? "Left / Right or X: change   O: back" : g_sel <= R_CHARGE ? "X: change   O: back" : "X: OK   O: back";
  text(help, 26, PH - 34, 14, G, 1);
}
static void render(void) {
  if (!g_px) g_px = malloc(MENU_W * MENU_H * 4);
  frame_panel();
  render_menu();
}
const uint8_t *ov_pixels(int *w, int *h, int *dirty) {
  *dirty = 0;
  if (!g_open) { *w = PW; *h = PH; return NULL; }
  if (g_dirty) { render(); g_dirty = 0; *dirty = 1; }
  *w = PW; *h = PH;
  return g_px;
}
