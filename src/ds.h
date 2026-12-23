#pragma once
// ---- Game being ported: Mushihimesama Bug Panic 1.0.7 for iOS (CAVE, 2010; executable "BUG PANIC") ----
#define GAME_DIR      "ux0:data/bugpanic"
#define GAME_EXE      "BUG PANIC"
#define GAME_TITLE    "Mushihimesama Bug Panic"
#define GAME_VERSION  "1.0.7"
#define GAME_BUNDLE   "jp.co.cave.bugpanic.BUGPANIC"
// Code of the Futari / Black Label ports that holds their game addresses stays compiled but off.
#define FUTARI_ADDRS  0
#define PAD_READY     1   // pad.c: Bug Panic controls (virtual touches on the game's own touch sticks)
// Safety net for missed relocations (main.c): a register is taken as an old image address only from this value up.
// Bug Panic 1.0.7: __objc_methname starts at 0x1c0b98, __cstring at 0x1ee5f0 and __DATA at 0x26d000.
#define LOWFIX_MIN    0x1c0000u
#define DATA_START    0x26d000u
// Bug Panic addresses (1.0.7, analysis of 19-12-2026):
#define BP_SEQ_SLOT   0x2d0d40u   // pointer to the game's scene number (0x31ee38): 9 = gameplay (-[EAGLView touchesBegan:] 0x3aac)
#define GAME_DS       0      // 1 = Deathsmiles-only code (bezels per character, MFi control schemes)
#include <stdint.h>
extern uintptr_t g_base; extern uint32_t g_vmbase, g_vmsize;
void dslog(const char *fmt, ...);
void dslog_init(void);
void dslog_flush(void);
// Release builds keep only important log lines. Developer diagnostics (per-texture/per-view traces, timing
// measurements, the SELECT+TRIANGLE draw dump) use dslogv and are compiled out unless DS_VERBOSE is 1.
// Build 1n: inline caches of the game's message call sites: one block per "blx objc_msgSend" (36,977) + 4 KiB
// (build 1o: 24 bytes, the selector is part of the key)
#define IC_BLOCK 24
#define IC_AREA_BYTES (37000 * IC_BLOCK + 0x1000)
#ifndef DS_VERBOSE
#define DS_VERBOSE 0   // release 1.0: diagnostics off (test builds: 1)
#endif
#ifndef PORT_RELEASE
#define PORT_RELEASE 1   // release 1.0 (test builds: 0); release 1.0: the test lines of options.txt that change the game (infinite lives, saving a
                         // cleared game with custom options) are ignored; test builds: 0
#endif
#define dslogv(...) do { if (DS_VERBOSE) dslog(__VA_ARGS__); } while (0)
uintptr_t resolve_import(const char *name, int is_data);
void *dummy_data(const char *name);
int load_game(const char *path, uint32_t *main_addr);
#define GAMEADDR(p) ((unsigned)((uintptr_t)(p) - g_base + g_vmbase))
#define SOFTFP __attribute__((pcs("aapcs")))
typedef struct { char name[16]; uint32_t addr, size; } GameSection;
extern GameSection g_sections[16]; extern uint32_t g_nsections;
const GameSection *game_section(const char *name);
void objc_bridge_init(void);
void objc_load_image(void);
uintptr_t objc_resolve_symbol(const char *name);
// realign_call copies up to 96 bytes above sp: threads entering the game leave stack headroom
#define STACK_PAD() volatile char _stack_pad[256]; _stack_pad[0] = 0; _stack_pad[255] = _stack_pad[0]
