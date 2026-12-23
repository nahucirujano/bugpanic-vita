// MD5 (RFC 1321) for CommonCrypto's CC_MD5.
#include <stdint.h>
#include <string.h>
static const uint32_t K[64] = {
0xd76aa478,0xe8c7b756,0x242070db,0xc1bdceee,0xf57c0faf,0x4787c62a,0xa8304613,0xfd469501,0x698098d8,0x8b44f7af,0xffff5bb1,0x895cd7be,0x6b901122,0xfd987193,0xa679438e,0x49b40821,
0xf61e2562,0xc040b340,0x265e5a51,0xe9b6c7aa,0xd62f105d,0x02441453,0xd8a1e681,0xe7d3fbc8,0x21e1cde6,0xc33707d6,0xf4d50d87,0x455a14ed,0xa9e3e905,0xfcefa3f8,0x676f02d9,0x8d2a4c8a,
0xfffa3942,0x8771f681,0x6d9d6122,0xfde5380c,0xa4beea44,0x4bdecfa9,0xf6bb4b60,0xbebfbc70,0x289b7ec6,0xeaa127fa,0xd4ef3085,0x04881d05,0xd9d4d039,0xe6db99e5,0x1fa27cf8,0xc4ac5665,
0xf4292244,0x432aff97,0xab9423a7,0xfc93a039,0x655b59c3,0x8f0ccc92,0xffeff47d,0x85845dd1,0x6fa87e4f,0xfe2ce6e0,0xa3014314,0x4e0811a1,0xf7537e82,0xbd3af235,0x2ad7d2bb,0xeb86d391};
static const uint8_t R[64] = {7,12,17,22,7,12,17,22,7,12,17,22,7,12,17,22,5,9,14,20,5,9,14,20,5,9,14,20,5,9,14,20,
4,11,16,23,4,11,16,23,4,11,16,23,4,11,16,23,6,10,15,21,6,10,15,21,6,10,15,21,6,10,15,21};
static void blk(uint32_t h[4], const uint8_t *p) {
  uint32_t w[16]; for (int i = 0; i < 16; i++) w[i] = p[i*4] | p[i*4+1] << 8 | p[i*4+2] << 16 | (uint32_t)p[i*4+3] << 24;
  uint32_t a = h[0], b = h[1], c = h[2], d = h[3];
  for (int i = 0; i < 64; i++) {
    uint32_t f, g;
    if (i < 16) { f = (b & c) | (~b & d); g = i; } else if (i < 32) { f = (d & b) | (~d & c); g = (5*i+1) & 15; }
    else if (i < 48) { f = b ^ c ^ d; g = (3*i+5) & 15; } else { f = c ^ (b | ~d); g = (7*i) & 15; }
    uint32_t t = d; d = c; c = b; uint32_t x = a + f + K[i] + w[g]; b = b + ((x << R[i]) | (x >> (32 - R[i]))); a = t;
  }
  h[0] += a; h[1] += b; h[2] += c; h[3] += d;
}
// ---- save.dat hash diagnosis (stage 6) ----
// Every session logs "the save.dat hash does not match" (builds 4-5e): the string -[savedata makeHash] builds
// ("kSaC!" + every field as "%d!" / "%lld!" ...) is not the same when the save is written and when it is read back.
// The last such string is kept in hashdiag.txt; when the check fails, the old and new strings are compared field by
// field and the fields that differ are logged, to find which value is not saved / read back as it was.
#include <stdlib.h>
#include <string.h>
#include <psp2/io/fcntl.h>
#include "ds.h"
static char *g_hd_prev, *g_hd_cur; static int g_hd_loaded;
static void hd_load(void) {
  if (g_hd_loaded) return; g_hd_loaded = 1;
  SceUID fd = sceIoOpen(GAME_DIR "/hashdiag.txt", SCE_O_RDONLY, 0); if (fd < 0) return;
  int n = sceIoLseek(fd, 0, SCE_SEEK_END); sceIoLseek(fd, 0, SCE_SEEK_SET);
  if (n > 0 && n < 1 << 20 && (g_hd_prev = malloc(n + 1))) { n = sceIoRead(fd, g_hd_prev, n); g_hd_prev[n > 0 ? n : 0] = 0; }
  sceIoClose(fd);
}
static void hd_keep(const void *data, uint32_t len) {
  if (len < 5 || len > 1 << 20 || memcmp(data, "kSaC!", 5)) return;
  hd_load();
  char *c = malloc(len + 1); if (!c) return; memcpy(c, data, len); c[len] = 0;
  free(g_hd_cur); g_hd_cur = c;
  SceUID fd = sceIoOpen(GAME_DIR "/hashdiag.txt", SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0777);
  if (fd >= 0) { sceIoWrite(fd, c, len); sceIoClose(fd); }
}
void hash_diag_report(void) {
  if (!g_hd_cur) { dslog("save hash check: the hashed string was not seen"); return; }
  if (!g_hd_prev) { dslog("save hash check: no string from an earlier session to compare (hashdiag.txt is new); next session will show the difference"); return; }
  if (!strcmp(g_hd_prev, g_hd_cur)) { dslog("save hash check: the string is the same as when it was saved (%u chars) - the stored hash itself differs", (unsigned)strlen(g_hd_cur)); return; }
  const char *a = g_hd_prev, *b = g_hd_cur; int field = 0, ndiff = 0;
  while (*a || *b) {
    const char *ea = strchr(a, '!'), *eb = strchr(b, '!');
    int la = ea ? (int)(ea - a) : (int)strlen(a), lb = eb ? (int)(eb - b) : (int)strlen(b);
    if ((la != lb || memcmp(a, b, la)) && ndiff < 40) { ndiff++;
      dslog("save hash check: field %d differs - when saved '%.*s', now '%.*s'", field, la > 40 ? 40 : la, a, lb > 40 ? 40 : lb, b); }
    a += la + (ea ? 1 : 0); b += lb + (eb ? 1 : 0); field++;
    if (!ea && !eb) break;
  }
  dslog("save hash check: %d fields of %d differ (saved string %u chars, now %u)", ndiff, field, (unsigned)strlen(g_hd_prev), (unsigned)strlen(g_hd_cur));
}
unsigned char *ios_CC_MD5(const void *data, uint32_t len, unsigned char *md) {
  if (DS_VERBOSE) hd_keep(data, len);   // hashdiag.txt only in test builds
  uint32_t h[4] = {0x67452301, 0xefcdab89, 0x98badcfe, 0x10325476};
  const uint8_t *p = data; uint32_t n = len;
  while (n >= 64) { blk(h, p); p += 64; n -= 64; }
  uint8_t t[128] = {0}; memcpy(t, p, n); t[n] = 0x80;
  uint32_t tl = n < 56 ? 64 : 128; uint64_t bits = (uint64_t)len * 8;
  for (int i = 0; i < 8; i++) t[tl - 8 + i] = bits >> (8 * i);
  blk(h, t); if (tl == 128) blk(h, t + 64);
  for (int i = 0; i < 16; i++) md[i] = h[i / 4] >> (8 * (i % 4));
  return md;
}
