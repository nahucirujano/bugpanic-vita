// Extra iOS functions and data imported by Bug Princess (not used by Deathsmiles).
// C++ runtime, mach time, stdio, extra Objective-C runtime calls, CoreFoundation constants, keychain.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <kubridge.h>
#include <stdarg.h>
#include <psp2/io/fcntl.h>
#include <time.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/power.h>
#include "objc.h"

// ---------------- C++ runtime ----------------
static void *ios_new(uint32_t n) { void *p = malloc(n ? n : 1); if (!p) dslog("[RAM-bound] [error] operator new(%u): out of memory [memory exhaustion]", n); return p; }
static void ios_delete(void *p) { free(p); }
static int ios_cxa_atexit(void (*f)(void *), void *arg, void *dso) { return 0; }   // global destructors: the game never exits
static void ios_cxa_pure_virtual(void) { dslog("[CPU-bound] [error] pure virtual function called"); dslog_flush(); for (;;) sceKernelDelayThread(1000000); }
static void ios_terminate(void) { dslog("[CPU-bound] [error] std::terminate called (C++ exception not handled)"); dslog_flush(); for (;;) sceKernelDelayThread(1000000); }
static void *ios_cxa_begin_catch(void *e) { dslog("[warning] __cxa_begin_catch called (C++ exception)"); return e; }
static void ios_unwind_resume(void *e) { dslog("[CPU-bound] [error] _Unwind_SjLj_Resume: C++ exception thrown; exceptions are not supported"); dslog_flush(); for (;;) sceKernelDelayThread(1000000); }
static int ios_personality(void) { return 0; }
static uint32_t g_typeinfo_vtbl[2][16];   // __cxxabiv1 typeinfo vtables (only used for RTTI/exceptions)

// ---------------- mach time ----------------
// mach_absolute_time in nanoseconds, timebase 1/1
static uint64_t ios_mach_absolute_time(void) { return sceKernelGetProcessTimeWide() * 1000ull; }
static int ios_mach_timebase_info(uint32_t *tb) { tb[0] = 1; tb[1] = 1; return 0; }
static int ios_host_info(uint32_t host, int flavor, int *info, uint32_t *count) {
  // HOST_BASIC_INFO (1): max_cpus, avail_cpus, memory_size, cpu_type, cpu_subtype, ...
  if (flavor == 1 && info && count && *count >= 5) { info[0] = 1; info[1] = 1; info[2] = 512 << 20; info[3] = 12; info[4] = 9; return 0; }
  return 5;   // KERN_FAILURE
}
static int g_mb_cur_max = 1;

// ---------------- stdio: to the log ----------------
char *ns_vformat(const char *fmt, va_list ap);
static int ios_printf(const char *fmt, ...) {
  va_list ap; va_start(ap, fmt); char *t = ns_vformat(fmt, ap); va_end(ap);
  int n = strlen(t); while (n && (t[n - 1] == '\n' || t[n - 1] == '\r')) t[--n] = 0;
  if (n) dslogv("game printf: %s", t);
  free(t); return n;
}
static int ios_puts(const char *s) { dslogv("game puts: %s", s ? s : ""); return 1; }
static int ios_vsprintf(char *dst, const char *fmt, va_list ap) {
  char *t = ns_vformat(fmt, ap); int r = strlen(t); memcpy(dst, t, r + 1); free(t); return r;
}

// ---------------- float conversions (softfp) ----------------
SOFTFP static uint64_t ios_fixunssfdi(float x) { return x <= 0 ? 0 : (uint64_t)x; }
SOFTFP static double ios_floatundidf(uint64_t x) { return (double)x; }

// ---------------- extra Objective-C runtime ----------------
static int ios_class_addMethod(Class_t *c, SEL s, IMP imp, const char *types) {
  if (!c || !s) return 0;
  if (class_lookup(c, s)) { dslogv("class_addMethod %s %s: already present", class_name(c), s); }
  class_add(c, s, (void *)imp); dslog("class_addMethod -[%s %s]", class_name(c), s); return 1;
}
static void *ios_class_getInstanceMethod(Class_t *c, SEL s) {
  // Returns a non-NULL token when the method exists (callers in the game only test it for NULL)
  return c && s && class_lookup(c, s) ? (void *)class_lookup(c, s) : NULL;
}
typedef struct { int32_t *offset; const char *name, *type; uint32_t align, size; } Ivar_t;
static Ivar_t *ios_class_getInstanceVariable(Class_t *c, const char *name) {
  for (; c && name; c = c->superclass) {
    ivar_list_t *l = RO(c)->ivars; if (!l) continue;
    uint32_t es = l->entsize ? l->entsize : sizeof(Ivar_t);
    for (uint32_t i = 0; i < l->count; i++) {
      Ivar_t *v = (Ivar_t *)((uint8_t *)l->v + i * es);
      if (v->name && !strcmp(v->name, name)) return v;
    }
  }
  return NULL;
}
static const uint8_t *ios_class_getIvarLayout(Class_t *c) { return c ? RO(c)->ivarLayout : NULL; }
static const char *ios_ivar_getName(Ivar_t *v) { return v ? v->name : NULL; }
static int32_t ios_ivar_getOffset(Ivar_t *v) { return v && v->offset ? *v->offset : 0; }
static void ios_object_setIvar(id o, Ivar_t *v, id val) { if (o && v && v->offset) *(id *)((uint8_t *)o + *v->offset) = val; }
typedef struct { SEL name; const char *types; } MethodDesc;
static MethodDesc ios_protocol_getMethodDescription(void *proto, SEL s, int req, int inst) { MethodDesc d = {NULL, NULL}; return d; }

// ---------------- CoreFoundation ----------------
static double g_cf_1970 = 978307200.0;   // kCFAbsoluteTimeIntervalSince1970 (data)
static void *g_cf_alloc_default = NULL;         // kCFAllocatorDefault (NULL = default allocator)
static id g_cf_true;                            // kCFBooleanTrue
static float g_cg_identity[6] = {1, 0, 0, 1, 0, 0};   // CGAffineTransformIdentity (used by OpenFeint)
static int ios_CFNumberGetType(id n) { return 4; }   // kCFNumberSInt64Type: our NSNumber answers longLongValue
static void ios_CFStringAppendCharacters(id s, const uint16_t *ch, int n) {
  char *u = malloc(n * 3 + 1), *q = u;
  for (int i = 0; i < n; i++) { uint32_t c = ch[i];
    if (c < 0x80) *q++ = c; else if (c < 0x800) { *q++ = 0xc0 | c >> 6; *q++ = 0x80 | (c & 63); }
    else { *q++ = 0xe0 | c >> 12; *q++ = 0x80 | ((c >> 6) & 63); *q++ = 0x80 | (c & 63); } }
  *q = 0; id t = nsstring_from_cstr(u); free(u);
  MSG(s, "appendString:", t); objc_release_(t);
}

// ---------------- UIKit drawing context stack ----------------
void cg_push(void *c); void cg_pop(void);
static void ios_UIGraphicsPushContext(void *c) { cg_push(c); }
static void ios_UIGraphicsPopContext(void) { cg_pop(); }

// ---------------- keychain ----------------
// Keychain (build 2e): kept in GAME_DIR/keychain.txt. Black Label ties its purchases (save.dat PD_n / purcheck) to the
// "uniqueInstallationIdentifier" item (service = bundle id); if the item is missing at start it makes a new one and
// erases the purchases with the "switching devices" notice. Items are keyed by service|account; the value (kSecValueData)
// is kept as hex. CopyMatching: kSecReturnData -> the NSData, otherwise (kSecReturnAttributes) the query as attributes.
#define KC_FILE GAME_DIR "/keychain.txt"
#define KC_MAX 8
static struct { char key[160]; uint8_t val[256]; int len; } g_kc[KC_MAX]; static int g_kc_n = -1;
static id kc_get(id d, const char *k) { return d ? MSG(d, "objectForKey:", objc_autorelease_(nsstring_from_cstr(k))) : NULL; }
static void kc_key(id d, char *o, int n) {
  id sv = kc_get(d, "kSecAttrService"), ac = kc_get(d, "kSecAttrAccount");
  const char *a = sv ? nsstring_utf8(sv) : NULL, *b = ac ? nsstring_utf8(ac) : NULL;
  snprintf(o, n, "%s|%s", a ? a : "", b ? b : "");
}
static void kc_load(void) {
  if (g_kc_n >= 0) return;
  g_kc_n = 0; char buf[4096] = {0}; SceUID fd = sceIoOpen(KC_FILE, SCE_O_RDONLY, 0);
  if (fd < 0) return;
  int r = sceIoRead(fd, buf, sizeof buf - 1); sceIoClose(fd); if (r <= 0) return;
  for (char *l = buf; l && *l && g_kc_n < KC_MAX; ) {
    char *t = strchr(l, '\t'), *e = strchr(l, '\n'); if (!t || (e && t > e)) break;
    int kl = t - l; if (kl > 159) kl = 159; memcpy(g_kc[g_kc_n].key, l, kl); g_kc[g_kc_n].key[kl] = 0;
    int len = 0; for (char *h = t + 1; h[0] && h[1] && h[0] != '\n' && len < 256; h += 2) { unsigned v; if (sscanf(h, "%2x", &v) != 1) break; g_kc[g_kc_n].val[len++] = v; }
    g_kc[g_kc_n].len = len; g_kc_n++;
    l = e ? e + 1 : NULL;
  }
  dslog("keychain: %d item(s) loaded from keychain.txt", g_kc_n);
}
static void kc_save(void) {
  SceUID fd = sceIoOpen(KC_FILE, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0777); if (fd < 0) return;
  char line[160 + 520];
  for (int i = 0; i < g_kc_n; i++) { int n = snprintf(line, sizeof line, "%s\t", g_kc[i].key);
    for (int j = 0; j < g_kc[i].len; j++) n += snprintf(line + n, sizeof line - n, "%02x", g_kc[i].val[j]);
    line[n++] = '\n'; sceIoWrite(fd, line, n); }
  sceIoClose(fd);
}
static int kc_find(const char *k) { for (int i = 0; i < g_kc_n; i++) if (!strcmp(g_kc[i].key, k)) return i; return -1; }
static int ios_SecItemAdd(id attrs, id *result) {
  kc_load(); if (result) *result = NULL;
  char k[160]; kc_key(attrs, k, sizeof k);
  id v = kc_get(attrs, "kSecValueData"); int i = kc_find(k);
  if (i >= 0) { dslog("keychain: SecItemAdd %s: already there (errSecDuplicateItem)", k); return -25299; }
  if (g_kc_n >= KC_MAX) return -34;   // errSecAllocate
  i = g_kc_n++; snprintf(g_kc[i].key, sizeof g_kc[i].key, "%s", k);
  int len = v ? (int)(intptr_t)MSG(v, "length") : 0; if (len > 256) len = 256;
  if (len) memcpy(g_kc[i].val, (const void *)MSG(v, "bytes"), len);
  g_kc[i].len = len; kc_save();
  dslog("keychain: SecItemAdd %s (%d bytes), saved to keychain.txt", k, len);
  return 0;
}
static int ios_SecItemCopyMatching(id query, id *result) {
  kc_load(); if (result) *result = NULL;
  char k[160]; kc_key(query, k, sizeof k); int i = kc_find(k);
  int want_data = kc_get(query, "kSecReturnData") != NULL;
  if (i < 0) { dslog("keychain: SecItemCopyMatching %s -> not found", k); return -25300; }   // errSecItemNotFound
  if (result) {
    if (want_data) *result = objc_retain_(MSG((id)objc_getClass("NSData"), "dataWithBytes:length:", g_kc[i].val, g_kc[i].len));
    else *result = objc_retain_(MSG((id)objc_getClass("NSMutableDictionary"), "dictionaryWithDictionary:", query));
  }
  dslog("keychain: SecItemCopyMatching %s -> found (%s)", k, want_data ? "data" : "attributes");
  return 0;
}
static int ios_SecItemDelete(id query) {
  kc_load(); char k[160]; kc_key(query, k, sizeof k); int i = kc_find(k);
  if (i < 0) return -25300;
  g_kc[i] = g_kc[--g_kc_n]; kc_save(); dslog("keychain: SecItemDelete %s", k); return 0;
}

static void ios_dyld_stub_binder(void) { dslog("[CPU-bound] [error] dyld_stub_binder called (lazy symbol not bound)"); }

uintptr_t mushi_resolve_symbol(const char *name) {
  static const struct { const char *n; void *p; } t[] = {
    {"__Znwm", ios_new}, {"__ZdlPv", ios_delete}, {"___cxa_atexit", ios_cxa_atexit}, {"___cxa_pure_virtual", ios_cxa_pure_virtual},
    {"__ZSt9terminatev", ios_terminate}, {"___cxa_begin_catch", ios_cxa_begin_catch}, {"__Unwind_SjLj_Resume", ios_unwind_resume},
    {"___gxx_personality_sj0", ios_personality}, {"___objc_personality_v0", ios_personality},
    {"__ZTVN10__cxxabiv117__class_type_infoE", g_typeinfo_vtbl[0]}, {"__ZTVN10__cxxabiv120__si_class_type_infoE", g_typeinfo_vtbl[1]},
    {"_mach_absolute_time", ios_mach_absolute_time}, {"_mach_timebase_info", ios_mach_timebase_info}, {"_host_info", ios_host_info},
    {"___mb_cur_max", &g_mb_cur_max},
    {"_printf", ios_printf}, {"_puts", ios_puts}, {"_vsprintf", ios_vsprintf},
    {"___fixunssfdi", ios_fixunssfdi}, {"___floatundidf", ios_floatundidf},
    {"_class_addMethod", ios_class_addMethod}, {"_class_getInstanceMethod", ios_class_getInstanceMethod},
    {"_class_getInstanceVariable", ios_class_getInstanceVariable}, {"_class_getIvarLayout", ios_class_getIvarLayout},
    {"_ivar_getName", ios_ivar_getName}, {"_ivar_getOffset", ios_ivar_getOffset}, {"_object_setIvar", ios_object_setIvar},
    {"_protocol_getMethodDescription", ios_protocol_getMethodDescription},
    {"_kCFAbsoluteTimeIntervalSince1970", &g_cf_1970}, {"_kCFAllocatorDefault", &g_cf_alloc_default}, {"_kCFBooleanTrue", &g_cf_true},
    {"_CFNumberGetType", ios_CFNumberGetType}, {"_CFStringAppendCharacters", ios_CFStringAppendCharacters},
    {"_UIGraphicsPushContext", ios_UIGraphicsPushContext}, {"_UIGraphicsPopContext", ios_UIGraphicsPopContext},
    {"_SecItemAdd", ios_SecItemAdd}, {"_SecItemCopyMatching", ios_SecItemCopyMatching}, {"_SecItemDelete", ios_SecItemDelete},
    {"dyld_stub_binder", ios_dyld_stub_binder},
    {"_CGAffineTransformIdentity", g_cg_identity},
  };
  if (!g_cf_true && objc_getClass("NSNumber")) g_cf_true = objc_retain_(MSG((id)objc_getClass("NSNumber"), "numberWithBool:", 1));
  for (unsigned i = 0; i < sizeof(t) / sizeof(t[0]); i++) if (!strcmp(t[i].n, name)) return (uintptr_t)t[i].p;
  { uintptr_t bp_resolve_symbol(const char *); return bp_resolve_symbol(name); }
}

// ---------------- frame time breakdown (measurement) ----------------
// +[GameMain MainLoop] is the game's logic for one frame (called from -[ES1Renderer render]). Its time is added up
// and reported every 5 s together with the time spent presenting (uikit.c).
uint64_t g_t_mainloop;
static IMP g_mainloop_orig;
volatile uint32_t g_mainloop_count;
void lowfix_report(void);
// ---------------- helpers ----------------
static int in_image(uintptr_t p, uint32_t len) { return p >= g_base && p + len <= g_base + g_vmsize && !(p & 3); }
static uint32_t block_end(uintptr_t p) {   // end of the memory block that contains p (0 = not valid memory)
  if (!p || (p & 3)) return 0;
  if (in_image(p, 4)) return (uint32_t)(g_base + g_vmsize);
  SceKernelMemBlockInfo mi; memset(&mi, 0, sizeof mi); mi.size = sizeof mi;
  if (sceKernelGetMemBlockInfoByAddr((void *)p, &mi) < 0) return 0;
  return (uint32_t)((uintptr_t)mi.mappedBase + mi.mappedSize);
}
static int readable(uintptr_t p, uint32_t len) { uint32_t e = block_end(p); return e && p + len <= e; }

#define GB(a) (*(volatile uint8_t *)(g_base + (a) - g_vmbase))
#define GW(a) (*(volatile uint32_t *)(g_base + (a) - g_vmbase))
// ---- memory measurement (stage 2, Black Label: packOnMemory_bl.dat is 152.5 MiB against Futari's 115 MiB) ----
// Every 10 s and at each new peak above 90 % of the heap: heap in use (newlib mallinfo), its peak, and free memory.
#include <malloc.h>
static void mem_report(void) {
  static uint32_t peak, last_log_frame, warned; extern int _newlib_heap_size_user;
  struct mallinfo mi = mallinfo(); uint32_t used = (uint32_t)mi.uordblks, heap = (uint32_t)_newlib_heap_size_user;
  int newpeak = used > peak; if (newpeak) peak = used;
  if (g_mainloop_count - last_log_frame >= 600 || (newpeak && used > heap / 10 * 9 && !warned)) {
    if (used > heap / 10 * 9) warned = 1;
    last_log_frame = g_mainloop_count;
    SceKernelFreeMemorySizeInfo fm = {sizeof(fm)}; sceKernelGetFreeMemorySize(&fm);
    dslog("%s memory: heap in use %u KiB (peak %u KiB) of %u KiB, heap arena %u KiB; free outside the heap %u KiB (user), %u KiB (CDRAM)",
          peak > heap / 10 * 9 ? "[RAM-bound] [warning] heap almost full [memory pressure]" : "[RAM-bound] [OK]",
          used >> 10, peak >> 10, heap >> 10, (uint32_t)mi.arena >> 10, fm.size_user >> 10, fm.size_cdram >> 10);
  }
}
static void bp_tick(void);
// ---- build 1h: method profiler for slow gameplay frames (stage 3-3: game logic 11-17 ms, ~44,000 messages per
// frame against ~600 elsewhere). When the game logic (MainLoop) took more than 8 ms in play, every 2 s one MainLoop
// is run with the message cache off so objc.c counts every message by class and selector; after 8 such frames the
// 20 most frequent are logged (messages per frame, IMP and last caller), up to 6 reports per session. The sampled
// frame itself is slower (no cache), the other frames are not affected.
typedef struct { Class_t *c; SEL s; uint32_t n, lr; IMP imp; } MProf;
extern MProf g_mprof[2048]; extern volatile uint32_t g_mprof_tls, g_mc_tls; extern uint32_t g_mprof_total, g_mprof_lost;
static uint64_t g_ml_last_us; static int g_mprof_frames, g_mprof_reports; static uint32_t g_mprof_next;
static uint64_t g_mprof_logic_us, g_mprof_sampled_us;
static int mprof_begin(void) {
  extern int pad_scene(void);
  if (!DS_VERBOSE || g_mprof_reports >= 6 || pad_scene() != 9 || g_ml_last_us < 8000 || g_mainloop_count < g_mprof_next || !g_mc_tls) return 0;
  g_mprof_next = g_mainloop_count + 120;
  g_mprof_logic_us += g_ml_last_us;
  g_mprof_tls = g_mc_tls; g_mc_tls = 0;   // cache off for this MainLoop: every message is counted
  { void ic_flush_all(void); ic_flush_all(); }   // build 1n: the call sites' caches too (refilled after the sample)
  return 1;
}
static int mprof_cmp(const void *a, const void *b) { const MProf *x = a, *y = b; return x->n < y->n ? 1 : x->n > y->n ? -1 : 0; }
static void mprof_end(int prof, uint64_t ml) {
  if (!prof) { g_ml_last_us = ml; return; }
  g_mc_tls = g_mprof_tls; g_mprof_tls = 0; g_mprof_sampled_us += ml;
  if (++g_mprof_frames < 8) return;
  static MProf top[2048]; memcpy(top, g_mprof, sizeof top); qsort(top, 2048, sizeof(MProf), mprof_cmp);
  uint64_t tot = 0; for (int i = 0; i < 2048; i++) tot += top[i].n;
  dslog("[CPU-bound: game logic on the main thread] method profile %d: %d slow frames (logic %.1f ms before the sample, %.1f ms while counting): "
        "%.0f messages per frame, %u class/selector pairs%s", g_mprof_reports + 1, g_mprof_frames, g_mprof_logic_us / 1000.0 / g_mprof_frames,
        g_mprof_sampled_us / 1000.0 / g_mprof_frames, (double)tot / g_mprof_frames, (unsigned)g_mprof_total, g_mprof_lost ? " (table full: some lost)" : "");
  char b1[32], b2[32];
  for (int i = 0; i < 20 && top[i].n; i++) {
    uintptr_t im = (uintptr_t)top[i].imp, lr = top[i].lr;
    if (im >= g_base && im < g_base + g_vmsize) sprintf(b1, "game+%#x", GAMEADDR(im)); else sprintf(b1, "eboot:%p", (void *)im);
    if (lr >= g_base && lr < g_base + g_vmsize) sprintf(b2, "game+%#x", GAMEADDR(lr)); else sprintf(b2, "eboot:%p", (void *)lr);
    dslog("  profile: %7.0f per frame (%4.1f %%) %c[%s %s] imp %s, last caller %s", (double)top[i].n / g_mprof_frames, 100.0 * top[i].n / (tot ? tot : 1),
          class_is_meta(top[i].c) ? '+' : '-', class_name(top[i].c), top[i].s ? top[i].s : "?", b1, b2);
  }
  memset(g_mprof, 0, sizeof g_mprof); g_mprof_total = g_mprof_lost = 0; g_mprof_frames = 0; g_mprof_logic_us = g_mprof_sampled_us = 0; g_mprof_reports++;
}
IMPL static void MainLoop_timed(id self, SEL c) {
  g_mainloop_count++;
  bp_tick();
  mem_report();
  lowfix_report();
  void gfx_phase_mainloop(int inside, uint64_t ml_us);
  gfx_phase_mainloop(1, 0);   // drawing detail (gl.c): GL calls inside MainLoop are counted apart
  uint64_t t0 = sceKernelGetProcessTimeWide();
  int prof = mprof_begin();
  ((IMPL void (*)(id, SEL))g_mainloop_orig)(self, c);
  uint64_t ml = sceKernelGetProcessTimeWide() - t0;
  mprof_end(prof, ml);
  g_t_mainloop += ml;
  gfx_phase_mainloop(0, ml);
  { void slowdown_note(unsigned us, int n); slowdown_note(0, 0); }   // (Bug Panic: no arcade slowdown of its own)
}
// ---------------- watchdog: main-thread stall diagnosis (Game Over hang) ----------------
// If the main run loop has not completed an iteration for 3 s, the log gets: what the main thread was running
// (breadcrumb set by the run loop), the state of every thread of the port, and then, once each, every wait
// function that is called while stalled, with the thread and the game address that called it.
volatile uint32_t g_loop_iter; const char *volatile g_crumb = "start"; volatile const char *g_crumb_sel = "";
volatile int g_stall;
static SceUID g_wd_uids[24]; static const char *g_wd_names[24]; static int g_wd_n;
void wd_register(SceUID uid, const char *name) { if (g_wd_n < 24) { g_wd_uids[g_wd_n] = uid; g_wd_names[g_wd_n] = name; g_wd_n++; } }
static const char *addr_txt(void *ra, char *b) {
  uintptr_t a = (uintptr_t)ra;
  if (a >= g_base && a < g_base + g_vmsize) sprintf(b, "game+%#x", GAMEADDR(a)); else sprintf(b, "eboot:%p", ra);
  return b;
}
void stall_note(const char *what, void *ra, const char *extra) {
  if (!g_stall) return;
  static struct { const char *w; void *ra; SceUID t; } seen[48]; static int n;
  SceUID t = sceKernelGetThreadId();
  for (int i = 0; i < n; i++) if (seen[i].w == what && seen[i].ra == ra && seen[i].t == t) return;
  if (n >= 48) return;
  seen[n].w = what; seen[n].ra = ra; seen[n].t = t; n++;
  extern int threads_is_main(void);
  char b[32]; SceKernelThreadInfo ti; ti.size = sizeof(ti); const char *nm = "?";
  if (sceKernelGetThreadInfo(t, &ti) >= 0) nm = ti.name;
  dslog("[CPU-bound] stall: %s thread '%s' waiting in %s%s%s, called from %s", threads_is_main() ? "MAIN" : "other", nm, what,
        extra ? " " : "", extra ? extra : "", addr_txt(ra, b));
}
static void wd_threads(const char *when) {
  static const char *st[] = {"?", "running", "ready", "?", "standby", "?", "?", "?", "waiting"};
  for (int i = 0; i < g_wd_n; i++) {
    SceKernelThreadInfo ti; ti.size = sizeof(ti);
    if (sceKernelGetThreadInfo(g_wd_uids[i], &ti) < 0) continue;   // ended
    dslog("  %s thread '%s' (%s): status %s (%u), wait type %#x on %#x, priority %d, core %d, CPU time %llu us",
          when, ti.name, g_wd_names[i], ti.status <= 8 ? st[ti.status] : "dormant/dead", ti.status, ti.waitType, ti.waitId,
          ti.currentPriority, ti.currentCpuId, (unsigned long long)ti.runClocks);
  }
}
static int wd_thread(SceSize n, void *p) {
  uint32_t last = g_loop_iter, lastml = g_mainloop_count; int still = 0, reported = 0;
  for (;;) {
    sceKernelDelayThread(500000);
    { void lowfix_report(void); lowfix_report(); }
    { static int reg; extern int threads_main_uid(void); if (!reg && threads_main_uid()) { reg = 1; wd_register(threads_main_uid(), "main thread"); } }
    uint32_t it = g_loop_iter;
    if (it != last) { last = it; lastml = g_mainloop_count;
      if (reported) { dslog("stall: the main loop is running again"); g_stall = 0; reported = 0; } still = 0; continue; }
    if (++still == 6 && !reported) {   // 3 s
      reported = 1;
      dslog("[CPU-bound] stall: main-thread stall, the main loop has not advanced for 3 s (inside: %s %s; game logic frames %s)",
            g_crumb, g_crumb_sel ? (const char *)g_crumb_sel : "", g_mainloop_count != lastml ? "still advancing" : "stopped");
      wd_threads("at 3 s:");
      g_stall = 1;
    }
    if (still == 16 && reported) { dslog("stall: 8 s (CPU time growing = busy loop, not a wait)"); wd_threads("at 8 s:"); }
  }
  return 0;
}
void watchdog_start(void) {
  SceUID t = sceKernelCreateThread("mh_watchdog", wd_thread, 0x10000100 - 0x20, 0x4000, 0, 0, NULL);
  if (t >= 0) sceKernelStartThread(t, 0, NULL);
}

// ---------------- sleep / resume (1.01) ----------------
// One log line when the Vita goes to sleep and one when it wakes up; on resume the CPU speed is set again (gl.c).
static int power_cb(int id, int count, int notify, void *common) {
  static int asleep;   // the system and the app notices both arrive: one line per sleep and per wake
  if ((notify & (SCE_POWER_CB_SYSTEM_SUSPEND | SCE_POWER_CB_APP_SUSPEND)) && !asleep) { asleep = 1; dslog("power: the Vita is going to sleep"); dslog_flush(); }
  if (notify & (SCE_POWER_CB_SYSTEM_RESUME | SCE_POWER_CB_APP_RESUME)) {
    if (asleep) { asleep = 0; dslog("power: the Vita woke up (CPU %d MHz)", scePowerGetArmClockFrequency()); }
    void gfx_clock_reapply(void); gfx_clock_reapply(); }   // (on every resume, logged or not)
  return 0;
}
static int power_thread(SceSize n, void *p) {
  SceUID cb = sceKernelCreateCallback("power_cb", 0, power_cb, NULL);
  int r = cb >= 0 ? scePowerRegisterCallback(cb) : cb;
  dslog("power: sleep / resume callback %s (%#x)", r >= 0 ? "registered" : "NOT registered", r);
  for (;;) sceKernelDelayThreadCB(1000000);
  return 0;
}
static void power_watch_start(void) {
  SceUID t = sceKernelCreateThread("mh_power", power_thread, 0x10000100 - 0x20, 0x4000, 0, 0, NULL);
  if (t >= 0) sceKernelStartThread(t, 0, NULL);
}

// ---------------- OpenFeint ----------------
// Futari carries the whole OpenFeint SDK inside its executable (Bug Princess only had an empty evacOF). Its online
// service closed in 2012; on the Vita it would try the network, a web view and a database. Like touchHLE (which
// treats the class as missing), every class method of OpenFeint returns 0 / nil / NO, so the game sees it offline.
IMPL static id of_stub(id self, SEL c) {
  static int n; if (n++ < 30) dslog("OpenFeint: +[OpenFeint %s] -> nil (offline)", c ? (const char *)c : "?");
  return 0;
}
static void openfeint_off(void) {
  Class_t *of = objc_getClass("OpenFeint");
  if (!of) { dslog("OpenFeint: class not found"); return; }
  int n = 0;
  method_list_t *ml = RO(of->isa)->baseMethods;
  if (ml) for (uint32_t i = 0; i < ml->count; i++) { class_add_meta(of, ml->m[i].name, of_stub); n++; }
  const GameSection *cs = game_section("__objc_catlist");   // categories of OpenFeint (OpenFeint+Dashboard...)
  if (cs) for (uint32_t k = 0; k < cs->size / 4; k++) {
    category_t *cat = ((category_t **)(uintptr_t)cs->addr)[k];
    if (cat && cat->cls == of && cat->cmeth)
      for (uint32_t i = 0; i < cat->cmeth->count; i++) { class_add_meta(of, cat->cmeth->m[i].name, of_stub); n++; }
  }
  dslog("OpenFeint: %d class methods turned off (offline)", n);
}

// ---------------- load trace (diagnostics build) ----------------
// What the game asks its file manager to load, and which load ID each texture belongs to (gl.c prints g_cur_loadid
// next to every texture upload).
volatile int g_cur_loadid = -1;
#define LT_WRAP(name, sel, fmt) \
  static IMP lt_##name; \
  IMPL static id lt_##name##_w(id self, SEL c, uint32_t a, uint32_t b, uint32_t d, uint32_t e, uint32_t f) { \
    dslogv("[RAM-bound] load: -[filemanager " sel "] " fmt, a, b); (void)d; (void)e; (void)f; \
    return ((IMPL id (*)(id, SEL, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))lt_##name)(self, c, a, b, d, e, f); }
LT_WRAP(req, "FileLoadReq:uiType:", "file %u uiType %u")
LT_WRAP(pack, "FileLoadReqCGPack:", "pack %u")
LT_WRAP(pack256, "FileLoadReqCGPack256:packNo:", "list %u packNo %u")
LT_WRAP(rel, "FileImageRelease:", "image %u")
static IMP lt_mk, lt_mk2;
IMPL static id lt_mk_w(id self, SEL c, uint32_t data, uint32_t loadid, uint32_t w, uint32_t h, uint32_t ps) {
  g_cur_loadid = (int)loadid;
  id r = ((IMPL id (*)(id, SEL, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))lt_mk)(self, c, data, loadid, w, h, ps);
  g_cur_loadid = -1; return r;
}
IMPL static id lt_mk2_w(id self, SEL c, uint32_t data, uint32_t loadid, uint32_t w, uint32_t h, uint32_t ps) {
  g_cur_loadid = (int)loadid;
  id r = ((IMPL id (*)(id, SEL, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t))lt_mk2)(self, c, data, loadid, w, h, ps);
  g_cur_loadid = -1; return r;
}
static void load_trace_hooks(void) {
  Class_t *fm = objc_getClass("filemanager"); if (!fm) { dslog("load trace: filemanager not found"); return; }
  #define HOOK(var, sel, fn) { var = class_lookup(fm, sel_registerName(sel)); if (var) class_add(fm, sel, fn); }
  HOOK(lt_req, "FileLoadReq:uiType:", lt_req_w); HOOK(lt_pack, "FileLoadReqCGPack:", lt_pack_w);
  HOOK(lt_pack256, "FileLoadReqCGPack256:packNo:", lt_pack256_w); HOOK(lt_rel, "FileImageRelease:", lt_rel_w);
  HOOK(lt_mk, "makeTextureWithBitmapData:loadId:width:height:pixelsize:", lt_mk_w);
  HOOK(lt_mk2, "makeTextureWithBitmapDataTextureOnly:loadId:width:height:pixelsize:", lt_mk2_w);
  dslog("load trace: on (file manager requests and texture uploads are logged)");
}

// ---------------- Bug Panic: online services off ----------------
// Game Center: the servers are gone. +[evacGCManager isGameCenterAvailable] (0x89acd) answers NO, so the game never
// authenticates nor opens GameKit screens (the GAMECENTER & OPENFEINT buttons do nothing, user 19-12-2026).
// CAVE news: -[caveNews checkUpdate] (0x8ae69) asks iphone.cave.co.jp, closed: it does nothing (no news, as offline).
// Bug Battle (Bluetooth / Game Center duel, for a later 1.1): GameKit is missing; -[evacBT startPicker] and
// -[evacPeerManager GC_matchmake:max:] answer at once as "search cancelled" so the game goes back by itself.
// Vibration: AudioServicesPlaySystemSound does nothing (the Vita has no motor).
IMPL static int bp_no(id self, SEL c) { static int n; if (n++ < 20) dslog("online: %s -> NO (offline)", c ? (const char *)c : "?"); return 0; }
IMPL static void bp_nop(id self, SEL c) { static int n; if (n++ < 20) dslog("online: -%s ignored (offline)", c ? (const char *)c : "?"); }
// The answer comes half a second later, from the main loop, as on iOS (where the picker is a screen that the player
// closes): build 1c answered inside -startPicker, before the game had set its "connecting" state, and the game then
// waited forever on "Now Connecting".
static id g_bt_obj; static const char *g_bt_sel; static int g_bt_frames;
IMPL static int bp_picker(id self, SEL c) {
  dslog("Bug Battle: %s - no Bluetooth on the Vita: answered as cancelled in 0.5 s", c ? (const char *)c : "?");
  g_bt_obj = self; g_bt_sel = "peerPickerControllerDidCancel:"; g_bt_frames = 30;
  return 1;   // "picker shown"
}
IMPL static void bp_match(id self, SEL c, int mn, int mx) {
  dslog("Bug Battle: -[evacPeerManager GC_matchmake:%d max:%d] - no Game Center: answered as cancelled in 0.5 s", mn, mx);
  g_bt_obj = self; g_bt_sel = "matchmakerViewControllerWasCancelled:"; g_bt_frames = 30;
}
static void bp_tick(void) {
  if (!g_bt_frames || --g_bt_frames) return;
  if (g_bt_obj && class_responds(g_bt_obj->isa, sel_registerName(g_bt_sel))) { dslog("Bug Battle: -%s sent", g_bt_sel); MSG(g_bt_obj, g_bt_sel, (id)NULL); }
  else dslog("[warning] Bug Battle: the object does not answer %s", g_bt_sel);
  g_bt_obj = NULL;
}
static void ios_AudioServicesPlaySystemSound(uint32_t id) { static int n; if (n++ < 3) dslogv("vibration %u: ignored (no motor on the Vita)", id); }
uintptr_t bp_resolve_symbol(const char *name) {
  if (!strcmp(name, "_AudioServicesPlaySystemSound")) return (uintptr_t)ios_AudioServicesPlaySystemSound;
  return 0;
}
// ---- build 1h-2: stage 3-3 slowdown, the bomb hit loop in native code ----
// Method profile (build 1h, 3-3): ~48,000 of ~59,000 messages per frame come from one loop, game+0x1b0a58..0x1b0abc:
// for every object that can be hit by bombs (objHitAttr & 2), for j = 0..255: bomb = [bombManager getBomb:j]; if
// [bomb useFlag] and [bomb stat] is 1, 4 or 9: if [obj isHit?:bomb] then [obj hit:bomb]. With ~100 such objects
// (the 3-3 ice blocks) that is 256 x 100 x 2 messages per frame. getBomb:, useFlag and stat are plain ivar getters
// (game+0x2085c, 0x1e3a4, 0x1e8d8). The loop is replaced by bh_c: same steps, same order, but the three getters read
// the ivars directly while the receivers' methods are the game's own (checked per class); the two calls on a hit go
// through objc_msgSend as in the game. Selectors are taken from the game's own stack slots and registers.
//   game+0x1b0a58: mov r0,r8; mov r1,sp; mov r2,r5; mov r3,r4; ldr.w r12,[pc,#8]; blx r12; b 0x1b0abe; nop; nop; .word bh_th
__asm__(".arm\n .align 2\n .global bh_th\n bh_th:\n  push {r4, lr}\n  mov r4, sp\n  bic sp, sp, #7\n"
        "  ldr r12, =bh_c\n  blx r12\n  mov sp, r4\n  pop {r4, pc}\n .ltorg\n .thumb\n");
#ifndef G
#define G(a) (g_base + (a) - g_vmbase)
#endif
void bh_th(void); void ios_objc_msgSend(void);
static int g_bh_on; static uint32_t g_bh_calls, g_bh_fast, g_bh_slow, g_bh_hits;
typedef uint32_t (*bh_msg_t)(uint32_t, SEL, uint32_t);
void bh_c(uint32_t obj, uint8_t *sp, SEL s_stat, SEL s_hit) {
  bh_msg_t msg = (bh_msg_t)(uintptr_t)ios_objc_msgSend;
  uint32_t mgr = **(uint32_t **)(sp + 0x58);
  SEL s_get = *(SEL *)(sp + 0x34), s_use = *(SEL *)(sp + 0x80), s_ishit = *(SEL *)(sp + 0x78);
  uintptr_t i_get = (uintptr_t)G(0x2085c) | 1, i_use = (uintptr_t)G(0x1e3a4) | 1, i_stat = (uintptr_t)G(0x1e8d8) | 1;
  int32_t o_arr = *(int32_t *)G(0x31b050), o_use = *(int32_t *)G(0x31afbc), o_stat = *(int32_t *)G(0x31b010);
  int fast_get = mgr && (uintptr_t)msg_lookup((id)(uintptr_t)mgr, s_get) == i_get;
  Class_t *lastc = NULL; int fast_b = 0;
  g_bh_calls++;
  for (uint32_t j = 0; j < 256; j++) {
    uint32_t b = fast_get ? *(volatile uint32_t *)(uintptr_t)(mgr + o_arr + j * 4) : msg(mgr, s_get, j);
    if (!b) continue;   // [nil useFlag] = 0
    Class_t *c = ((id)(uintptr_t)b)->isa;
    if (c != lastc) { lastc = c; fast_b = (uintptr_t)msg_lookup((id)(uintptr_t)b, s_use) == i_use && (uintptr_t)msg_lookup((id)(uintptr_t)b, s_stat) == i_stat; }
    int use, st;
    if (fast_b) { use = *(volatile int8_t *)(uintptr_t)(b + o_use); g_bh_fast++; }
    else { use = (int)msg(b, s_use, 0); g_bh_slow++; }
    if (!(use & 0xff)) continue;
    st = fast_b ? *(volatile int32_t *)(uintptr_t)(b + o_stat) : (int)msg(b, s_stat, 0);
    if (st != 1 && st != 4 && st != 9) continue;
    if (msg(obj, s_ishit, b) & 0xff) { msg(obj, s_hit, b); g_bh_hits++; }
  }
}
static void bh_install(void) {
  static const uint8_t orig[24] = {0x16,0x98,0x8a,0x46,0x0d,0x99,0x52,0x46,0x00,0x68,0x0e,0xf0,0x24,0xed,0x20,0x99,0x06,0x46,0x30,0x46,0x0e,0xf0,0x1e,0xed};
  uint8_t *p = (uint8_t *)G(0x1b0a58);
  if (memcmp(p, orig, 24)) { dslog("[warning] bomb hit loop: unexpected code at game+0x1b0a58, not replaced"); return; }
  static const uint8_t code[20] = {0x40,0x46, 0x69,0x46, 0x2a,0x46, 0x23,0x46, 0xdf,0xf8,0x08,0xc0, 0xe0,0x47, 0x2a,0xe0, 0x00,0xbf, 0x00,0xbf};
  memcpy(p, code, 20); uint32_t t = (uint32_t)(uintptr_t)bh_th; memcpy(p + 20, &t, 4);
  kuKernelFlushCaches(p, 32);
  g_bh_on = 1; dslog("bomb hit loop: game+0x1b0a58 (objects x 256 bombs) replaced by native code");
}
static void n1_report(void);
void bh_report(void) {
  if (!DS_VERBOSE) return;   // release 1.0: no measurement lines
  n1_report();
  if (!g_bh_calls) return;
  dslog("[OK] bomb hit loop (native): %u objects checked in 5 s, bombs read directly %u, by message %u, hits %u",
        g_bh_calls, g_bh_fast, g_bh_slow, g_bh_hits);
  g_bh_calls = g_bh_fast = g_bh_slow = g_bh_hits = 0;
}
// ---- build 1n: World 1-2 slowdowns (build 1m measurement) ----
// -[enemyManager getNearEnemy:y:] (game+0x3e6e4; the nearest active enemy to a point, ~14 calls per slow frame): for
// i = 0..255: e = enemies[i]; if [e useFlag] and [e stat] == 2 and [e ene_kind] != 0x11: d = [e getDistance: x
// y: y + [e mz]]; keep the smallest d (signed; the first one when none is kept yet). Up to 5 messages per enemy
// (3,584 useFlag per frame in the 1-2 profile). Replaced by gne_c: same steps and order; while the enemy's class uses
// the game's own getters (checked per class) the ivars are read directly and getDistance:y: is computed as the game
// does (integer parts of the 16.16 differences, squared and added, square root truncated); otherwise messages.
//   game+0x3e6e4: ldr.w pc, [pc, #0]; .word gne_th
__asm__(".arm\n .align 2\n .global gne_th\n gne_th:\n  push {r4, lr}\n  mov r4, sp\n  bic sp, sp, #7\n"
        "  ldr r12, =gne_c\n  blx r12\n  mov sp, r4\n  pop {r4, pc}\n .ltorg\n .thumb\n");
void gne_th(void);
static uint32_t g_gne_calls, g_gne_fast, g_gne_slow;
typedef uint32_t (*m4_t)(uint32_t, SEL, uint32_t, uint32_t);
static inline int32_t gne_dist(uint32_t mx, uint32_t my, uint32_t x, uint32_t y) {   // -[Unit getDistance:y:] (game+0x1e09c)
  int32_t hx = (int16_t)((mx - x) >> 16), hy = (int16_t)((my - y) >> 16);
  int32_t sq = (int32_t)((uint32_t)(hy * hy) + (uint32_t)(hx * hx));
  if (sq < 0) return 0;   // the game's vsqrt gives NaN and its conversion 0
  return (int32_t)__builtin_sqrt((double)sq);
}
uint32_t gne_c(uint32_t self, SEL cmd, uint32_t x, uint32_t y) {
  m4_t msg = (m4_t)(uintptr_t)ios_objc_msgSend;
  SEL s_use = *(SEL *)G(0x2b3acc), s_stat = *(SEL *)G(0x2b3ae4), s_kind = *(SEL *)G(0x2b3b14), s_mz = *(SEL *)G(0x2b3a70),
      s_dist = *(SEL *)G(0x2b3b3c);
  int32_t o_arr = *(int32_t *)G(0x31b0f0), o_use = *(int32_t *)G(0x31afbc), o_stat = *(int32_t *)G(0x31b010),
          o_kind = *(int32_t *)G(0x31b078), o_mz = *(int32_t *)G(0x31afd0), o_mx = *(int32_t *)G(0x31afc0), o_my = *(int32_t *)G(0x31afc8);
  uintptr_t i_use = (uintptr_t)G(0x1e3a4) | 1, i_stat = (uintptr_t)G(0x1e8d8) | 1, i_kind = (uintptr_t)G(0x3d96c) | 1,
            i_mz = (uintptr_t)G(0x1e4b0) | 1, i_dist = (uintptr_t)G(0x1e09c) | 1;
  int32_t best = -1; uint32_t res = 0; Class_t *lastc = NULL; int fast = 0;
  g_gne_calls++;
  for (uint32_t i = 0; i < 256; i++) {
    uint32_t e = *(volatile uint32_t *)(uintptr_t)(self + o_arr + i * 4);
    if (!e) continue;   // [nil useFlag] = 0
    id eo = (id)(uintptr_t)e; Class_t *c = eo->isa;
    if (c != lastc) {
      lastc = c;
      fast = (uintptr_t)msg_lookup(eo, s_use) == i_use && (uintptr_t)msg_lookup(eo, s_stat) == i_stat &&
             (uintptr_t)msg_lookup(eo, s_kind) == i_kind && (uintptr_t)msg_lookup(eo, s_mz) == i_mz &&
             (uintptr_t)msg_lookup(eo, s_dist) == i_dist;
    }
    int32_t d;
    if (fast) {
      g_gne_fast++;
      if (!*(volatile int8_t *)(uintptr_t)(e + o_use)) continue;
      if (*(volatile int32_t *)(uintptr_t)(e + o_stat) != 2) continue;
      if (*(volatile int32_t *)(uintptr_t)(e + o_kind) == 0x11) continue;
      uint32_t yy = y + *(volatile uint32_t *)(uintptr_t)(e + o_mz);
      d = gne_dist(*(volatile uint32_t *)(uintptr_t)(e + o_mx), *(volatile uint32_t *)(uintptr_t)(e + o_my), x, yy);
    } else {
      g_gne_slow++;
      if (!(msg(e, s_use, 0, 0) & 0xff)) continue;
      if (msg(e, s_stat, 0, 0) != 2) continue;
      if (msg(e, s_kind, 0, 0) == 0x11) continue;
      uint32_t yy = y + msg(e, s_mz, 0, 0);
      d = (int32_t)msg(e, s_dist, x, yy);
    }
    if (d < best || best == -1) { best = d; res = e; }
  }
  return res;
}
static void gne_install(void) {
  static const uint8_t orig[8] = {0xf0,0xb5,0x03,0xaf,0x2d,0xe9,0x00,0x0d};
  uint8_t *p = (uint8_t *)G(0x3e6e4);
  if (memcmp(p, orig, 8)) { dslog("[warning] getNearEnemy:y:: unexpected code at game+0x3e6e4, not replaced"); return; }
  static const uint8_t code[4] = {0xdf,0xf8,0x00,0xf0};   // ldr.w pc, [pc, #0]
  memcpy(p, code, 4); uint32_t t = (uint32_t)(uintptr_t)gne_th; memcpy(p + 4, &t, 4);
  kuKernelFlushCaches(p, 8);
  dslog("-[enemyManager getNearEnemy:y:] (game+0x3e6e4) replaced by native code");
}
// Inline caches (objc.c ic_entry): every "blx objc_msgSend" of the game's __text (ic_sites.h, 36,977 sites from a
// disassembly of 1.0.7) is checked here (a BLX to the objc_msgSend stub 0x1bf4ac) and pointed to its own block.
#include "ic_sites.h"
uint32_t g_ic_nblocks; extern uintptr_t g_ic_area; extern volatile int g_ic_ready; extern volatile uint32_t g_ic_hits, g_ic_fills;
void ic_entry(void);
static int blx_target(uint32_t site_real, uint32_t site_vm, uint32_t *tgt_vm) {   // Thumb-2 BLX <imm> (T2) at a site
  uint16_t h1 = *(uint16_t *)(uintptr_t)site_real, h2 = *(uint16_t *)(uintptr_t)(site_real + 2);
  if ((h1 & 0xf800) != 0xf000 || (h2 & 0xd001) != 0xc000) return 0;
  uint32_t S = (h1 >> 10) & 1, J1 = (h2 >> 13) & 1, J2 = (h2 >> 11) & 1;
  uint32_t I1 = !(J1 ^ S), I2 = !(J2 ^ S);
  uint32_t imm = (S << 24) | (I1 << 23) | (I2 << 22) | ((h1 & 0x3ff) << 12) | (((h2 >> 1) & 0x3ff) << 2);
  int32_t off = (int32_t)(imm << 7) >> 7;
  *tgt_vm = ((site_vm + 4) & ~3u) + off; return 1;
}
static int blx_encode(uint32_t site_real, uint32_t target_real) {
  int32_t off = (int32_t)(target_real - ((site_real + 4) & ~3u));
  if (off < -(1 << 24) || off >= (1 << 24) || (off & 3)) return 0;
  uint32_t imm = (uint32_t)off & 0x1ffffff, S = imm >> 24, I1 = (imm >> 23) & 1, I2 = (imm >> 22) & 1;
  uint32_t J1 = !I1 ^ S, J2 = !I2 ^ S;
  uint16_t h1 = 0xf000 | (S << 10) | ((imm >> 12) & 0x3ff), h2 = 0xc000 | (J1 << 13) | (J2 << 11) | (((imm >> 2) & 0x3ff) << 1);
  *(uint16_t *)(uintptr_t)site_real = h1; *(uint16_t *)(uintptr_t)(site_real + 2) = h2; return 1;
}
static void ic_make_block(uint32_t *b) { b[0] = 0xe28fc004; b[1] = 0xe51ff004; b[2] = (uint32_t)(uintptr_t)ic_entry; b[3] = 0; b[4] = 0; b[5] = 0; }
static void ic_install(void) {
  if (!g_ic_area) return;
  uint32_t ok = 0, skip = 0, far = 0;
  g_ic_nblocks = IC_NSITES + 1;   // + one block for the cost measurement (ic_bench)
  for (uint32_t i = 0; i < g_ic_nblocks; i++) ic_make_block((uint32_t *)(g_ic_area + i * IC_BLOCK));
  kuKernelFlushCaches((void *)g_ic_area, g_ic_nblocks * IC_BLOCK);
  g_ic_ready = 1;
  for (uint32_t i = 0; i < IC_NSITES; i++) {
    uint32_t vm = ic_sites[i], real = (uint32_t)G(vm), t;
    if (!blx_target(real, vm, &t) || t != 0x1bf4ac) { skip++; continue; }   // replaced code (bomb loop) or not a call
    if (!blx_encode(real, (uint32_t)(g_ic_area + i * IC_BLOCK))) { far++; continue; }
    ok++;
  }
  kuKernelFlushCaches((void *)G(0x1000), 0x1bf000);
  dslog("message call sites: %u of %u use an inline cache (%u skipped: not a call to objc_msgSend any more, %u out of reach)",
        ok, (unsigned)IC_NSITES, skip, far);
}
double ic_bench(id o, SEL s, uint32_t (*direct)(id, SEL)) {   // us per message through a site's cache minus a direct call (pad.c)
  if (!g_ic_ready) return -1;
  uint32_t (*site)(id, SEL) = (uint32_t (*)(id, SEL))(g_ic_area + IC_NSITES * IC_BLOCK);
  volatile uint32_t sink = site(o, s);   // fills the block
  const int N = 4000;
  uint64_t t0 = sceKernelGetProcessTimeWide();
  for (int i = 0; i < N; i++) sink += direct(o, s);
  uint64_t t1 = sceKernelGetProcessTimeWide();
  for (int i = 0; i < N; i++) sink += site(o, s);
  uint64_t t2 = sceKernelGetProcessTimeWide();
  (void)sink;
  double c = ((double)(t2 - t1) - (double)(t1 - t0)) / N; return c < 0 ? 0 : c;
}
static void n1_report(void) {
  if (g_gne_calls) dslog("[OK] getNearEnemy:y: (native): %u calls in 5 s, enemies read directly %u, by message %u", g_gne_calls, g_gne_fast, g_gne_slow);
  static uint32_t lh, lf; uint32_t h = g_ic_hits, f = g_ic_fills;   // running totals (uikit.c takes differences per frame)
  extern volatile uint32_t g_ic_selchg; extern volatile int g_ic_on; static uint32_t ls; uint32_t sc = g_ic_selchg;
  if (g_ic_ready) dslog("inline caches %s: %u messages in 5 s straight to the cached method, %u caches filled, %u selector changes at a site",
                        g_ic_on ? "ON" : "OFF (SELECT + SQUARE)", h - lh, f - lf, sc - ls);
  lh = h; lf = f; ls = sc;
  g_gne_calls = g_gne_fast = g_gne_slow = 0;
}
// ---- test builds: infinite lives (options.txt test_infinite_lives=on, overlay.c) ----
// In Bug Panic the lives are Reco's "hp": every hit calls -[reco death], which takes one (hp - 1) and ends the play
// (Game Over) when it goes below 0. The lives a play starts with ([[reco alloc] initWithHP: g_zanki]) depend on the
// Game Overs so far (worldmapZankiKeisan). The hook lets -[reco death] do everything a hit does (animation, sound,
// charge lost) and then gives the life back. Analysis of 1.0.0 (with symbols): reco ivar "hp".
static IMP g_reco_death;
static int32_t g_reco_hp_off = -1;
static id bp_reco_death(id self, SEL s) {
  extern int ov_test_lives(void);
  int on = ov_test_lives() && g_reco_hp_off > 0;
  int32_t before = on ? *(int32_t *)((uint8_t *)self + g_reco_hp_off) : 0;
  id r = g_reco_death(self, s);
  if (on) {
    int32_t *hp = (int32_t *)((uint8_t *)self + g_reco_hp_off);
    if (*hp == before - 1) {
      *hp = before;
      static int n; if (n++ < 50) dslog("test: infinite lives - life given back (%d)", (int)before);
    }
  }
  return r;
}
static void bp_hooks(void) {
  Class_t *k;
  if ((k = objc_getClass("evacGCManager"))) { class_add_meta(k, "isGameCenterAvailable", bp_no); dslog("Game Center: off (+[evacGCManager isGameCenterAvailable] = NO)"); }
  else dslog("[warning] evacGCManager not found");
  if ((k = objc_getClass("caveNews"))) { class_add(k, "checkUpdate", bp_nop); dslog("CAVE news: off"); }
  if ((k = objc_getClass("evacBT"))) class_add(k, "startPicker", bp_picker);
  if ((k = objc_getClass("evacPeerManager"))) class_add(k, "GC_matchmake:max:", bp_match);
  bh_install();
  gne_install();
  if (!PORT_RELEASE && (k = objc_getClass("reco"))) {
    Ivar_t *v = ios_class_getInstanceVariable(k, "hp");
    g_reco_death = class_lookup(k, sel_registerName("death"));
    if (v && v->offset && g_reco_death) { g_reco_hp_off = *v->offset; class_add(k, "death", bp_reco_death); }
    dslog("test: infinite lives hook %s (reco hp at +%d)", g_reco_death && g_reco_hp_off > 0 ? "ready" : "NOT AVAILABLE", (int)g_reco_hp_off);
  }
}

void mushi_hooks(void) {
  watchdog_start();
  power_watch_start();
  if (DS_VERBOSE) load_trace_hooks();   // (diagnostics builds only)
  openfeint_off();
  bp_hooks();
  Class_t *gm = objc_getClass("GameMain");
  if (gm) { g_mainloop_orig = class_lookup(gm->isa, sel_registerName("MainLoop")); if (g_mainloop_orig) class_add_meta(gm, "MainLoop", MainLoop_timed); }
  dslog("measurement: +[GameMain MainLoop] %s", g_mainloop_orig ? "timed" : "NOT FOUND");
  ic_install();   // last: after every code patch and replaced method
}
