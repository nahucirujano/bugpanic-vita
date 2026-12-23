// Build 5c: native sprite quads (Black Label only).
// -[iphoneOT OtRenderWithResolution:propotion:] (0xb424) walks the ordering table and turns every sprite into two
// triangles with game+0xf96c(sprite): 0xf5e4 rotates and scales the four corners (sine table, angle & 0x1ff),
// rejects sprites outside the screen and works out u/v; then 0xf514 is called 6 times to append one 16-byte vertex
// {s16 x, s16 y, u32 colour, float u, float v} to the buffer 0x1d61560 (count at 0x1d61550). Stage 3 draws up to
// 1500 sprites per frame (5b log): about 10 calls per sprite. sf_sprite does the same work in one C function, with
// the same single-precision operations in the same order (no fused or reordered maths), so the vertices are
// bit-identical. In one frame in 8 (not the profiled ones) each sprite is also drawn by the original code and the 96
// bytes are compared; the first difference switches the native path off for the rest of the session (logged).
// Build 5d: 5c compared 13.9 million sprites on the Vita without a difference; the comparison of the quads is off.
// -[iphoneOT SetSpriteData:] (game+0xbb9c, one call per sprite, 3 Objective-C messages each) is native too
// (ssd_native.h, checked in an ARM emulator against the game's code), with its own comparison in one frame in 8.
#include <psp2/kernel/processmgr.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include "ds.h"
#include "objc.h"
#define G(a) (g_base + (a) - g_vmbase)
#define F(p, o) (*(const float *)((p) + (o)))
#define I32(p, o) (*(const int32_t *)((p) + (o)))

typedef struct { int16_t x, y; uint32_t col; float u, v; } Vtx;
#define VBUF ((Vtx *)G(0x1d61560))
#define VCNT (*(volatile uint32_t *)G(0x1d61550))

uint32_t g_f974;   // the original 0xf96c after its first 8 bytes (for the comparison frames)
__asm__(" .thumb\n .align 2\n .global sf_orig\n .thumb_func\n sf_orig:\n"
        "  push {r4, r7, lr}\n  add r7, sp, #4\n  vpush {d8-d15}\n  ldr.w r12, =g_f974\n  ldr.w r12, [r12]\n  bx r12\n .ltorg\n");
void sf_orig(const uint8_t *s);
// entry from the game (Thumb bl): ARM thunk that aligns the stack for C
__asm__(".arm\n .align 2\n .global sf_th\n sf_th:\n  push {r4, lr}\n  mov r4, sp\n  bic sp, sp, #7\n"
        "  ldr r12, =sf_sprite\n  blx r12\n  mov sp, r4\n  pop {r4, pc}\n .ltorg\n .thumb\n");
void sf_th(void);

volatile int g_sf_check;           // set by gl.c: this frame compares (one frame in 8, not a profiled one)
static int g_sf_on;                // native path in use
static uint32_t g_sf_n, g_sf_rej, g_sf_cmp, g_sf_bad;

__attribute__((optimize("-ffp-contract=off")))
static int sf_native(const uint8_t *S, Vtx *o, uint32_t cnt) {
  if (cnt > 0x8ca0) return 0;
  const uint8_t *P = S + 0x14;
  float S4 = F(S, 4), S8 = F(S, 8), TW = F(S, 0xc), TH = F(S, 0x10);
  float P0 = F(P, 0), P4 = F(P, 4), P8 = F(P, 8), Pc = F(P, 0xc), P20 = F(P, 0x20), P24 = F(P, 0x24);
  float P28 = F(P, 0x28), P2c = F(P, 0x2c), P38 = F(P, 0x38), P3c = F(P, 0x3c);
  int32_t ang = I32(P, 0x30);
  const float *tb = *(const float *const *)G(0x15e0044);
  float A = tb[ang & 0x1ff], B = tb[(ang + 0x80) & 0x1ff];
  float k8 = P8 * P38, k20 = P20 * P38, kc = Pc * P3c, k24 = P24 * P3c;
  float m = k8 + k20, n = kc + k24;
  float s16a = m * A, s28 = k8 * A, s6b = -(B * m), s0a = -(B * k8);
  float s22a = n * B, s30 = kc * B, s8b = n * A, s2a = kc * A;
  float x0 = P0 + (s28 + s30), x1 = P0 + (s16a + s30), x2 = P0 + (s28 + s22a), x3 = P0 + (s16a + s22a);
  float y0 = P4 + (s0a + s2a), y1 = P4 + (s6b + s2a), y2 = P4 + (s0a + s8b), y3 = P4 + (s6b + s8b);
  // bounding box exactly as the game: each step compares against the float of the integer kept so far
  int xa = (int)x0, xmin = xa, xmax = xa, ya = (int)y0, ymin = ya, ymax = ya;
  if (x1 < (float)xmin) xmin = (int)x1;
  if (x2 < (float)xmin) xmin = (int)x2;
  if (x3 < (float)xmin) xmin = (int)x3;
  if (y1 < (float)ymin) ymin = (int)y1;
  if (y2 < (float)ymin) ymin = (int)y2;
  if (y3 < (float)ymin) ymin = (int)y3;
  if (x1 > (float)xmax) xmax = (int)x1;
  if (x2 > (float)xmax) xmax = (int)x2;
  if (x3 > (float)xmax) xmax = (int)x3;
  if (y1 > (float)ymax) ymax = (int)y1;
  if (y2 > (float)ymax) ymax = (int)y2;
  if (y3 > (float)ymax) ymax = (int)y3;
  if (xmin > *(const int32_t *)G(0x15e0048) || ymin > *(const int32_t *)G(0x15e004c) || xmax < 0 || ymax < 0) return 0;
  float fu = (float)((int)S4 + I32(P, 0x18)), fv = (float)((int)S8 + I32(P, 0x1c));
  float uA = fu / TW, uB = (fu + P20) / TW, vA = fv / TH, vB = (fv + P24) / TH;
  int fx = (int)P28 < 0, fy = (int)P2c < 0;
  float u0 = fx ? uB : uA, u1 = fx ? uA : uB, v0 = fy ? vB : vA, v1 = fy ? vA : vB;
  uint32_t col = *(const uint32_t *)(P + 0x34);
#define V(k, X, Y, U, VV) do { o[k].x = (int16_t)(int)(X); o[k].y = (int16_t)(int)(Y); o[k].col = col; o[k].u = U; o[k].v = VV; } while (0)
  V(0, x0, y0, u0, v0); V(1, x1, y1, u1, v0); V(2, x2, y2, u0, v1);
  V(3, x1, y1, u1, v0); V(4, x2, y2, u0, v1); V(5, x3, y3, u1, v1);
  return 1;
}

void sf_sprite(const uint8_t *S) {
  if (!g_sf_on) { sf_orig(S); return; }
  uint32_t c0 = VCNT;
  if (0 && g_sf_check) {   // comparison (5c: no difference in 13.9 million sprites; off since 5d)
    sf_orig(S);
    uint32_t c1 = VCNT; Vtx t[6]; int r = sf_native(S, t, c0);
    g_sf_cmp++;
    int bad = (c1 - c0) != (uint32_t)(r ? 6 : 0) || (r && memcmp(&VBUF[c0], t, sizeof t));
    if (bad) {
      g_sf_bad++; g_sf_on = 0;
      const Vtx *g = &VBUF[c0];
      dslog("[CPU-bound] [warning] native sprites: differs from the game's code (sprite %p: game %u vertices, ours %d); "
            "native path switched off. game v0 %d,%d %08x %.6f,%.6f / ours %d,%d %08x %.6f,%.6f", (void *)S, c1 - c0, r ? 6 : 0,
            g[0].x, g[0].y, (unsigned)g[0].col, g[0].u, g[0].v, t[0].x, t[0].y, (unsigned)t[0].col, t[0].u, t[0].v);
      for (int k = 0; k < 6 && r && c1 - c0 == 6; k++)
        if (memcmp(&g[k], &t[k], sizeof(Vtx))) dslog("  vertex %d: game %d,%d %08x %a,%a / ours %d,%d %08x %a,%a", k,
            g[k].x, g[k].y, (unsigned)g[k].col, g[k].u, g[k].v, t[k].x, t[k].y, (unsigned)t[k].col, t[k].u, t[k].v);
    }
    return;
  }
  if (sf_native(S, &VBUF[c0], c0)) { VCNT = c0 + 6; g_sf_n++; } else g_sf_rej++;
}

// ---- build 5d: native SetSpriteData: ----
#define M(a) ((void *)(uintptr_t)(a))
#define IV(a) (*(const int32_t *)G(a))
#define GP(a) (*(const uint32_t *)G(a))
// Texture2D getters: read the ivars directly while the texture's class still uses the game's own getWidth /
// getHeight / getTextureId (checked once per class); any other class goes through its methods.
static Class_t *t_cls; static int t_direct; static IMP t_imp[3]; static SEL t_sel[3];
static int32_t tex_get(uint32_t tex, int k) {
  Class_t *c = ((id)M(tex))->isa;
  if (c != t_cls) {
    static const char *nm[3] = {"getWidth", "getHeight", "getTextureId"}; static const uint32_t ga[3] = {0x28f84, 0x28f94, 0x28f6c};
    t_cls = c; t_direct = 1;
    for (int i = 0; i < 3; i++) { t_sel[i] = sel_registerName(nm[i]); t_imp[i] = class_lookup(c, t_sel[i]);
      if ((uint32_t)(uintptr_t)t_imp[i] != ((uint32_t)G(ga[i]) | 1)) t_direct = 0; }
    static int n; if (n++ < 4) dslog("native sprites: texture class %p: %s", (void *)c, t_direct ? "the game's getters (ivars read directly)" : "other getters (methods called)");
  }
  if (t_direct) {
    if (k == 0) return *(const int32_t *)M(tex + IV(0x238dc8));
    if (k == 1) return *(const int32_t *)M(tex + IV(0x238dcc));
    int32_t v = *(const int32_t *)M(tex + IV(0x238dc4)); return v ? v : -1;
  }
  if (!t_imp[k]) return 0;
  return (int32_t)(uintptr_t)((IMPL id (*)(id, SEL))t_imp[k])((id)M(tex), t_sel[k]);
}
#define TEX_W(t) tex_get(t, 0)
#define TEX_H(t) tex_get(t, 1)
#define TEX_ID(t) tex_get(t, 2)
#include "ssd_native.h"

uint32_t g_bba4; volatile uint32_t g_ssd_calls, g_ssd_total;
__asm__(" .thumb\n .align 2\n .global ssd_orig\n .thumb_func\n ssd_orig:\n"
        "  push {r4, r5, r6, r7, lr}\n  add r7, sp, #0xc\n  push.w {r8, r10, r11}\n  ldr.w r12, =g_bba4\n  ldr.w r12, [r12]\n  bx r12\n .ltorg\n");
uint32_t ssd_orig(uint32_t self, SEL c, uint32_t d);
__asm__(".arm\n .align 2\n .global ssd_th\n ssd_th:\n  push {r4, lr}\n  mov r4, sp\n  bic sp, sp, #7\n"
        "  ldr r3, [r4, #4]\n  ldr r12, =ssd_c\n  blx r12\n  mov sp, r4\n  pop {r4, pc}\n .ltorg\n .thumb\n");   // r3 = the game caller's return address (7a)
void ssd_th(void);
static int g_ssd_on; static uint32_t g_ssd_n, g_ssd_cmp, g_ssd_bad;
// ---- build 7a: heavy-frame measurement (frames after one with >= 1500 sprites) ----
// Which game code asks for the sprites (the caller of -[iphoneOT SetSpriteData:], by return address), counted in every
// heavy frame; in the timed heavy frames (gl.c, one in 4) the time inside the native SetSpriteData is measured too.
extern volatile int g_ssd_heavy; extern volatile uint32_t g_prof_arm;
#define HC_N 256
static uint32_t g_hc_lr[HC_N], g_hc_n[HC_N], g_hc_other, g_hv_calls;
static uint64_t g_ssd_us; static uint32_t g_ssd_tn;
static void hc_add(uint32_t lr) {
  uint32_t h = (lr * 2654435761u) >> 24;
  for (int i = 0; i < 16; i++, h = (h + 1) & (HC_N - 1)) {
    if (g_hc_lr[h] == lr) { g_hc_n[h]++; return; }
    if (!g_hc_lr[h]) { g_hc_lr[h] = lr; g_hc_n[h] = 1; return; }
  }
  g_hc_other++;
}
uint32_t ssd_c(uint32_t self, SEL c, uint32_t D, uint32_t lr) {
  g_ssd_calls++;
  if (g_ssd_heavy) { g_hv_calls++; hc_add(lr); }
  if (!g_ssd_on) return ssd_orig(self, c, D);
  g_ssd_total++;
  if (g_prof_arm) { uint64_t t0 = sceKernelGetProcessTimeWide(); uint32_t r = ssd_native(self, D); g_ssd_us += sceKernelGetProcessTimeWide() - t0; g_ssd_tn++; g_ssd_n++; return r; }
  if (1 || !g_sf_check) { g_ssd_n++; return ssd_native(self, D); }   // 5e: comparison off (5d: 12.4 million, 0 different)
  // comparison: state before (count, and the sprite that would be written), the game's code, its result, then the
  // state put back and our code; everything must match
  int32_t L = *(const int32_t *)M(self + IV(0x238b60)); int32_t *cp = (int32_t *)M(self + IV(0x238b5c) + (uint32_t)L * 4);
  int32_t cnt = *cp; uint8_t *S = NULL, pre[0x60], post[0x60];
  if (cnt <= 0x1387) { S = (uint8_t *)M(*(const uint32_t *)M(self + IV(0x238b58) + (uint32_t)L * 0x4e20 + (uint32_t)cnt * 4)); if (S) memcpy(pre, S, 0x60); }
  uint32_t r0 = ssd_orig(self, c, D); int32_t c1 = *cp;
  if (S) { memcpy(post, S, 0x60); memcpy(S, pre, 0x60); }
  *cp = cnt;
  uint32_t r1 = ssd_native(self, D);
  g_ssd_cmp++;
  if (r1 != r0 || *cp != c1 || (S && memcmp(S, post, 0x60))) {
    g_ssd_bad++; g_ssd_on = 0;
    dslog("[CPU-bound] [warning] native sprites: SetSpriteData differs from the game's code (game %#x count %d, ours %#x count %d%s); "
          "native SetSpriteData switched off", r0, c1, r1, *cp, S && memcmp(S, post, 0x60) ? ", sprite data differs" : "");
    if (S) memcpy(S, post, 0x60);
    *cp = c1; return r0;   // the game's result stands
  }
  return r1;
}

void sf_report(void) {   // every 5 s (gl.c)
  { void bh_report(void); bh_report(); }   // Bug Panic: bomb hit loop (mushi.c); before the early return (build 1j)
  if (!g_sf_n && !g_ssd_n && !g_ssd_cmp) return;
  dslogv("%s native sprites: %u quads made, %u off screen%s | SetSpriteData: %u native, %u compared with the game's code, %u different%s",
         g_sf_bad || g_ssd_bad ? "[warning]" : "[OK]", g_sf_n, g_sf_rej, g_sf_on ? "" : " (native quads off)",
         g_ssd_n, g_ssd_cmp, g_ssd_bad, g_ssd_on ? "" : " (native SetSpriteData off)");
  g_sf_n = g_sf_rej = g_sf_cmp = g_ssd_n = g_ssd_cmp = 0;
  { void fast_report(void); fast_report(); void sort_report(void); sort_report(); }
  // 7a heavy-frame report
  extern uint32_t g_hv_fr; extern double gfx_clock_pair_us(void);
  if (g_hv_fr && g_hv_calls) {
    double f = g_hv_fr; uint32_t idx[12]; int ni = 0;
    for (int k = 0; k < 12; k++) {   // 12 biggest callers
      int best = -1; for (int i = 0; i < HC_N; i++) if (g_hc_lr[i] && (best < 0 || g_hc_n[i] > g_hc_n[best])) {
        int used = 0; for (int j = 0; j < ni; j++) used |= idx[j] == (uint32_t)i; if (!used) best = i; }
      if (best < 0 || !g_hc_n[best]) break; idx[ni++] = best;
    }
    char b[700]; int n = 0;
    for (int k = 0; k < ni && n < (int)sizeof b - 40; k++)
      n += snprintf(b + n, sizeof b - n, "%s game+%#x %.0f", k ? "," : "", GAMEADDR(g_hc_lr[idx[k]] & ~1u), g_hc_n[idx[k]] / f);
    double per = g_ssd_tn ? ((double)g_ssd_us - g_ssd_tn * gfx_clock_pair_us()) / g_ssd_tn : 0;
    dslog("[CPU-bound: drawing, many sprites] heavy frames (>= 1500 sprites): %u in 5 s, %.0f sprites each | native SetSpriteData %.2f us per call "
          "(%.2f ms per heavy frame) | sprites asked by (call site, per heavy frame): %s%s", g_hv_fr, g_hv_calls / f, per, per * g_hv_calls / f / 1000.0,
          b, g_hc_other ? " (+ others)" : "");
  }
  memset(g_hc_lr, 0, sizeof g_hc_lr); memset(g_hc_n, 0, sizeof g_hc_n); g_hc_other = g_hv_calls = 0; g_ssd_us = 0; g_ssd_tn = 0; g_hv_fr = 0;
}

void sf_install(void) {
  static const uint8_t orig[8] = {0x90, 0xb5, 0x01, 0xaf, 0x2d, 0xed, 0x10, 0x8b};
  uint8_t *p = (uint8_t *)G(0xf96c);
  if (memcmp(p, orig, 8)) { dslog("[warning] native sprites: unexpected code at game+0xf96c, not installed"); return; }
  g_f974 = (uint32_t)(uintptr_t)G(0xf974) | 1;
  static const uint8_t ldrpc[4] = {0xdf, 0xf8, 0x00, 0xf0};
  memcpy(p, ldrpc, 4); uint32_t t = (uint32_t)(uintptr_t)sf_th; memcpy(p + 4, &t, 4);
  g_sf_on = 1;
  dslog("native sprites: game+0xf96c (sprite quads) replaced");
  static const uint8_t o2[8] = {0xf0, 0xb5, 0x03, 0xaf, 0x2d, 0xe9, 0x00, 0x0d};
  uint8_t *q = (uint8_t *)G(0xbb9c);
  if (memcmp(q, o2, 8)) { dslog("[warning] native sprites: unexpected code at game+0xbb9c, SetSpriteData not replaced"); return; }
  g_bba4 = (uint32_t)(uintptr_t)G(0xbba4) | 1;
  memcpy(q, ldrpc, 4); t = (uint32_t)(uintptr_t)ssd_th; memcpy(q + 4, &t, 4);
  g_ssd_on = 1;
  dslog("native sprites: -[iphoneOT SetSpriteData:] (game+0xbb9c) replaced");
}

// Build 5e: vita-elf-create needs ~3.7 KB free between the end of the code segment and the next page (where the
// data segment starts). After 5e's code the gap was 2.5 KB ("segment 1 overlaps"). This padding moves the end of the
// code segment past the page boundary; if the error comes back after code changes, adjust its size (see the build
// notes in PLAN-futari-bl.md). Bug Panic build 1h: 0xa40 -> 0x1a40 (the error came back).
__attribute__((used, section(".rodata.zpad"))) static const char g_seg_pad[0x1a40] = {1};

// ---------------- build 7b: the sprite list loop and the vertex flush, native (user, 17-12) ----------------
// 7a measurement (Hell God, heavy frames 1500-2700 sprites): drawing 11-12 ms = vitaGL glDrawArrays 2.4 ms (~140 draws)
// + other GL 0.4 + game/native sprite code 8-9 ms; almost every sprite comes from one loop, game+0x4fda..0x5014.
//
// 1) game+0x4fda..0x5014 (in 0x4b34): for i < n: item = game 0xe41c(i); if item: if halfword item+0x42 == 1:
//    [ot OtRender:flag] then item+0x44(item+0x48) (a callback); else [ot SetSpriteData:item]; ot = *[sp+0x1c].
//    Replaced by lst_c, same steps, but SetSpriteData: goes straight to ssd_c (no objc_msgSend, call bridge and hook
//    thunk for every sprite) when the receiver's method is the game's own 0xbb9c. options.txt test_fast_list=off:
//    every message goes through objc_msgSend as in the game (to compare).
// 2) game+0xf574 (vertex flush, after its "nothing to draw" check, from 0xf58a): the game hands vitaGL one interleaved
//    array (16 bytes per vertex: texcoord short2 +0, colour RGBA8 +4, position float2 +8) as three pointers with
//    stride 16; vitaGL copies count x stride for each of them (48 bytes per vertex). ff_c splits it into three tight
//    arrays (NEON, 16 bytes per vertex) and draws the same way, through the same GL calls. test_fast_draw=off: as the game.
#include <arm_neon.h>
#include <stdlib.h>
extern int ov_test_flag(const char *name);   // overlay.c: 1 unless options.txt has "<name>=off"
void ios_objc_msgSend(void);
typedef uint32_t (*msg3_t)(uint32_t, SEL, uint32_t);

__asm__(".arm\n .align 2\n .global lst_th\n lst_th:\n  push {r4, lr}\n  mov r4, sp\n  bic sp, sp, #7\n"
        "  ldr r12, =lst_c\n  blx r12\n  mov sp, r4\n  pop {r4, pc}\n .ltorg\n .thumb\n");
void lst_th(void);
static uint32_t g_lst_items, g_lst_fast, g_lst_slow, g_lst_cb;
static int g_fl_on, g_fd_on;
void lst_c(int n, uint32_t *otpp, uint32_t flag) {
  uint32_t (*get)(int) = (uint32_t (*)(int))((uintptr_t)G(0xe41c) | 1);
  SEL s_ot = *(SEL *)G(0x2337ec), s_ssd = *(SEL *)G(0x2337e8);
  msg3_t msg = (msg3_t)(uintptr_t)ios_objc_msgSend;
  int fast = g_fl_on && ov_test_flag("test_fast_list");
  uint32_t lr5010 = (uint32_t)(uintptr_t)G(0x5010) | 1, bb9c = (uint32_t)(uintptr_t)G(0xbb9c) | 1;
  uint32_t last_ot = 0; IMP imp_ssd = 0;
  for (int i = 0; i < n; i++) {
    uint32_t item = get(i); if (!item) continue;
    uint32_t ot = *otpp; g_lst_items++;
    if (*(volatile uint16_t *)(uintptr_t)(item + 0x42) == 1) {
      msg(ot, s_ot, flag);
      void (*cb)(uint32_t) = (void (*)(uint32_t))(uintptr_t)*(volatile uint32_t *)(uintptr_t)(item + 0x44);
      cb(*(volatile uint32_t *)(uintptr_t)(item + 0x48)); g_lst_cb++;
      continue;
    }
    if (fast) {
      if (ot != last_ot) { imp_ssd = msg_lookup((id)(uintptr_t)ot, s_ssd); last_ot = ot; }
      if ((uint32_t)(uintptr_t)imp_ssd == bb9c) { ssd_c(ot, s_ssd, item, lr5010); g_lst_fast++; continue; }
    }
    msg(ot, s_ssd, item); g_lst_slow++;
  }
}

__asm__(".arm\n .align 2\n .global ff_th\n ff_th:\n  mov r5, sp\n  bic sp, sp, #7\n"
        "  ldr r12, =ff_c\n  blx r12\n  mov sp, r5\n  ldr r12, =g_f5e2\n  ldr r12, [r12]\n  bx r12\n .ltorg\n .thumb\n");
void ff_th(void);
uint32_t g_f5e2;   // game+0xf5e2 | 1: "pop {r4-r7, pc}" of 0xf574 (its push is already done when we come in)
static uint32_t *g_ff_tex, *g_ff_col; static float *g_ff_pos; static uint32_t g_ff_cap, g_ff_draws, g_ff_fast;
void ff_c(void) {
  volatile uint32_t *cnt = (volatile uint32_t *)G(0x1d61550); volatile uint8_t *busy = (volatile uint8_t *)G(0x15e0040);
  const uint8_t *vb = (const uint8_t *)G(0x1d61560);
  typedef void (*ptr_t)(int, int, int, const void *); typedef void (*draw_t)(int, int, int);
  ptr_t texp = (ptr_t)(uintptr_t)G(0x1e34ec), vtxp = (ptr_t)(uintptr_t)G(0x1e34b0), colp = (ptr_t)(uintptr_t)G(0x1e3384);
  draw_t draw = (draw_t)(uintptr_t)G(0x1e33d8);
  uint32_t n = *cnt;
  *busy = 1;
  int fast = g_fd_on && ov_test_flag("test_fast_draw");
  if (fast && n > g_ff_cap) {
    uint32_t c = (n + 1023) & ~1023u;
    uint32_t *t = realloc(g_ff_tex, c * 4), *k = realloc(g_ff_col, c * 4); float *p = realloc(g_ff_pos, c * 8);
    if (t) g_ff_tex = t; if (k) g_ff_col = k; if (p) g_ff_pos = p;
    if (t && k && p) g_ff_cap = c; else { fast = 0; g_fd_on = 0; dslog("[RAM-bound: allocation failed] fast draw: no memory for %u vertices, off", n); }
  }
  if (fast) {
    const uint32_t *s = (const uint32_t *)vb; uint32_t i = 0;
    for (; i + 4 <= n; i += 4) {   // 4 vertices: words {tex, col, x, y} x 4 -> tex[4], col[4], pos[8]
      uint32x4x4_t v = vld4q_u32(s + i * 4);
      vst1q_u32(g_ff_tex + i, v.val[0]); vst1q_u32(g_ff_col + i, v.val[1]);
      uint32x4x2_t xy = {{v.val[2], v.val[3]}}; vst2q_u32((uint32_t *)g_ff_pos + i * 2, xy);
    }
    for (; i < n; i++) { g_ff_tex[i] = s[i * 4]; g_ff_col[i] = s[i * 4 + 1]; ((uint32_t *)g_ff_pos)[i * 2] = s[i * 4 + 2]; ((uint32_t *)g_ff_pos)[i * 2 + 1] = s[i * 4 + 3]; }
    texp(2, 0x1402, 0, g_ff_tex); vtxp(2, 0x1406, 0, g_ff_pos); colp(4, 0x1401, 0, g_ff_col);
    g_ff_fast++;
  } else {
    texp(2, 0x1402, 16, vb); vtxp(2, 0x1406, 16, vb + 8); colp(4, 0x1401, 16, vb + 4);
  }
  draw(4, 0, (int)n);
  g_ff_draws++;
  *cnt = 0; *busy = 0;
}

void fast_install(void) {
  static const uint8_t lst_o[22] = {0x28,0x46,0x09,0xf0,0x1e,0xfa,0xb0,0xb1,0x83,0x46,0x07,0x98,0xbb,0xf8,0x42,0x10,0x00,0x68,0x01,0x29,0x0a,0xd1};
  uint8_t *p = (uint8_t *)G(0x4fda);
  if (memcmp(p, lst_o, 22)) dslog("[warning] fast list: unexpected code at game+0x4fda, not installed");
  else {
    static const uint8_t code[18] = {0x20,0x46, 0x07,0x99, 0x32,0x46, 0xdf,0xf8,0x08,0xc0, 0xe0,0x47, 0x25,0x46, 0x15,0xe0, 0x00,0xbf};
    memcpy(p, code, 18); uint32_t t = (uint32_t)(uintptr_t)lst_th; memcpy(p + 18, &t, 4);
    g_fl_on = 1; dslog("fast list: game+0x4fda (the sprite list loop) replaced (always on)");
  }
  static const uint8_t ff_o[8] = {0x40,0xf6,0xa8,0x25,0x01,0x20,0xc0,0xf2};
  uint8_t *q = (uint8_t *)G(0xf58a);
  if (memcmp(q, ff_o, 8)) dslog("[warning] fast draw: unexpected code at game+0xf58a, not installed");
  else {
    g_f5e2 = (uint32_t)(uintptr_t)G(0xf5e2) | 1;
    static const uint8_t l2[4] = {0xdf, 0xf8, 0x02, 0xf0};   // ldr.w pc, [pc, #2] (0xf58a is 2 mod 4)
    memcpy(q, l2, 4); uint32_t t = (uint32_t)(uintptr_t)ff_th; memcpy(q + 4, &t, 4);
    g_fd_on = 1; dslog("fast draw: game+0xf574 (vertex flush) replaced from 0xf58a (always on)");
  }
}
void fast_report(void) {   // every 5 s (sf_report)
  if (!DS_VERBOSE) { g_lst_items = g_lst_fast = g_lst_slow = g_lst_cb = g_ff_draws = g_ff_fast = 0; return; }   // (test builds only)
  if (!g_lst_items && !g_ff_draws) return;
  dslog("fast paths (5 s): sprite list %u items (%u straight to native SetSpriteData, %u through objc_msgSend, %u callbacks)%s | "
        "vertex flush %u draws (%u split into tight arrays)%s", g_lst_items, g_lst_fast, g_lst_slow, g_lst_cb,
        ov_test_flag("test_fast_list") ? "" : "", g_ff_draws, g_ff_fast, ov_test_flag("test_fast_draw") ? "" : "");
  g_lst_items = g_lst_fast = g_lst_slow = g_lst_cb = g_ff_draws = g_ff_fast = 0;
}

// ---------------- build 7c: the display-list sort, native (user, 17-12) ----------------
// 7b measurement: of the ~9.5 ms of game code in a heavy frame, game+0xe4a4 alone takes ~6.7 ms (18 calls per frame).
// It is the sort of the display list before drawing (game+0xe544 -> 0xe4a4(0, count - 1)): a quicksort that hands every
// part of 210 items or fewer to an insertion sort (0xe43c), on the list of item pointers at 0x157e5c0 (count at
// 0x157e5b0), by key (halfword item+0x10, then the item's address), ascending. That key is a strict total order
// (two items never compare equal), so any correct sort gives exactly the same list. The native one reads each key once
// and sorts 48-bit keys with a radix sort (6 passes of 8 bits). The first 200 sorts and one in 256 after that also run
// the game's sort on a copy and compare; any difference turns the native sort off. options.txt test_fast_sort=off.
static uint64_t *g_srt_k, *g_srt_t; static uint32_t *g_srt_copy, g_srt_cap;
static uint32_t g_srt_calls, g_srt_cmp, g_srt_bad, g_srt_items; static int g_srt_on;
static void radix48(uint64_t *a, uint64_t *t, uint32_t n) {
  for (int sh = 0; sh < 48; sh += 8) {
    uint32_t c[257] = {0};
    for (uint32_t i = 0; i < n; i++) c[((a[i] >> sh) & 0xff) + 1]++;
    for (int b = 0; b < 256; b++) c[b + 1] += c[b];
    for (uint32_t i = 0; i < n; i++) t[c[(a[i] >> sh) & 0xff]++] = a[i];
    uint64_t *x = a; a = t; t = x;
  }
  // 6 passes: the result is back in the first array
}
void srt_c(void) {
  volatile int32_t *cnt = (volatile int32_t *)G(0x157e5b0); uint32_t *list = (uint32_t *)G(0x157e5c0);
  void (*orig)(int, int) = (void (*)(int, int))((uintptr_t)G(0xe4a4) | 1);
  int32_t n = *cnt;
  if (n <= 1) return;
  if (!g_srt_on || !ov_test_flag("test_fast_sort")) { orig(0, n - 1); return; }
  if ((uint32_t)n > g_srt_cap) {
    uint32_t c = ((uint32_t)n + 1023) & ~1023u;
    uint64_t *k = realloc(g_srt_k, c * 8), *t = realloc(g_srt_t, c * 8); uint32_t *cp = realloc(g_srt_copy, c * 4);
    if (k) g_srt_k = k; if (t) g_srt_t = t; if (cp) g_srt_copy = cp;
    if (!k || !t || !cp) { g_srt_on = 0; dslog("[RAM-bound: allocation failed] fast sort: no memory for %d items, off", n); orig(0, n - 1); return; }
    g_srt_cap = c;
  }
  g_srt_calls++; g_srt_items += n;
  int check = g_srt_calls <= 200 || !(g_srt_calls & 255);
  if (check) memcpy(g_srt_copy, list, n * 4);
  for (int32_t i = 0; i < n; i++) g_srt_k[i] = (uint64_t)*(volatile uint16_t *)(uintptr_t)(list[i] + 0x10) << 32 | list[i];
  radix48(g_srt_k, g_srt_t, n);
  if (check) {   // the game's own sort on the original order, then compare
    orig(0, n - 1);   // sorts list in place (it held the unsorted order)
    g_srt_cmp++;
    for (int32_t i = 0; i < n; i++) if (list[i] != (uint32_t)g_srt_k[i]) {
      g_srt_bad++; g_srt_on = 0;
      dslog("[error] fast sort: differs from the game's sort at item %d of %d (game %#x, native %#x) - native sort off", i, n, list[i], (uint32_t)g_srt_k[i]);
      return;   // the list keeps the game's order
    }
    return;
  }
  for (int32_t i = 0; i < n; i++) list[i] = (uint32_t)g_srt_k[i];
}
__asm__(".arm\n .align 2\n .global srt_th\n srt_th:\n  push {r4, lr}\n  mov r4, sp\n  bic sp, sp, #7\n"
        "  ldr r12, =srt_c\n  blx r12\n  mov sp, r4\n  pop {r4, pc}\n .ltorg\n .thumb\n");
void srt_th(void);
void sort_install(void) {
  static const uint8_t o[8] = {0x80, 0xb5, 0x40, 0xf2, 0x5c, 0x00, 0x6f, 0x46};
  uint8_t *p = (uint8_t *)G(0xe544);
  if (memcmp(p, o, 8)) { dslog("[warning] fast sort: unexpected code at game+0xe544, not installed"); return; }
  static const uint8_t ldrpc[4] = {0xdf, 0xf8, 0x00, 0xf0};
  memcpy(p, ldrpc, 4); uint32_t t = (uint32_t)(uintptr_t)srt_th; memcpy(p + 4, &t, 4);
  g_srt_on = 1; dslog("fast sort: game+0xe544 (display list sort) replaced (always on)");
}
void sort_report(void) {
  if (!g_srt_calls) return;
  if (!DS_VERBOSE && !g_srt_bad) { g_srt_items = 0; return; }   // release: only a difference is written
  dslog("%s fast sort (5 s): %u sorts, %.0f items each; %u compared with the game's sort, %u different%s",
        g_srt_bad ? "[error]" : "[OK]", g_srt_calls, (double)g_srt_items / g_srt_calls, g_srt_cmp, g_srt_bad,
        g_srt_on ? "" : " (native sort off)");
  g_srt_items = 0;
}
