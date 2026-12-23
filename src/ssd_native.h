// Build 5d: native -[iphoneOT SetSpriteData:] (game+0xbb9c), shared by spritefast.c and the emulator test
// (tools/sftest). The includer defines M(a) (object address -> pointer), IV(a) / GP(a) (int / pointer stored at an address of
// the game image: ivar offset variables, table pointers) and TEX_W / TEX_H / TEX_ID (the Texture2D getters).
// The game's method, per sprite: layer L = self.ivar[0x238b60], count = self.ivar[0x238b5c][L] (max 0x1387); the
// pattern (halfword +0x14 of the data, >= 0) is looked up in the table at [0x2280a4] -> {+4 texture page (<= 0xb0),
// +8 u, +0xc v}; the texture is [0x228088][page]; then the sprite S = self.ivar[0x238b58][L * 5000 + count] gets
// the 0x4c bytes of data at S+0x14, the texture id at +0, width / height as floats at +0xc / +0x10, u / v as floats
// at +4 / +8 (game+0xc000) and the count goes up by one; it returns the next slot's sprite + 0x14 (0 when refused).
static uint32_t ssd_native(uint32_t self, uint32_t D) {
  int32_t L = *(const int32_t *)M(self + IV(0x238b60));
  uint32_t cntp = self + IV(0x238b5c) + (uint32_t)L * 4;
  int32_t cnt = *(const int32_t *)M(cntp);
  if (cnt > 0x1387) return 0;
  int16_t idx = *(const int16_t *)M(D + 0x14);
  if (idx < 0) return 0;
  uint32_t pat = *(const uint32_t *)M(GP(0x2280a4) + (uint32_t)idx * 4);
  if (!pat) return 0;
  int32_t page = *(const int32_t *)M(pat + 4);
  if (page > 0xb0) return 0;
  uint32_t tex = *(const uint32_t *)M(GP(0x228088) + (uint32_t)page * 4);
  if (!tex) return 0;
  int32_t pu = *(const int32_t *)M(pat + 8), pv = *(const int32_t *)M(pat + 0xc);
  int32_t w = TEX_W(tex), h = TEX_H(tex);
  uint32_t S = *(const uint32_t *)M(self + IV(0x238b58) + (uint32_t)L * 0x4e20 + (uint32_t)cnt * 4);
  memcpy(M(S + 0x14), M(D), 0x4c);
  *(uint32_t *)M(S) = (uint32_t)TEX_ID(tex);
  *(float *)M(S + 0xc) = (float)w; *(float *)M(S + 0x10) = (float)h;
  *(float *)M(S + 4) = (float)pu; *(float *)M(S + 8) = (float)pv;
  *(int32_t *)M(cntp) = cnt + 1;
  // the game reads the slot again with the new count: it returns the NEXT sprite's +0x14 (kept as is)
  return *(const uint32_t *)M(self + IV(0x238b58) + (uint32_t)L * 0x4e20 + (uint32_t)(cnt + 1) * 4) + 0x14;
}
