#include "song.h"
#include <algorithm>
#include <cstdio>
#include <memory>

std::string getStr(const u8* p, int n) {
  std::string s;
  for (int i = 0; i < n && p[i] != 0 && p[i] != 0xFF; i++) s += (p[i] >= 32 && p[i] < 127) ? (char)p[i] : '?';
  return s;
}
void putStr(u8* p, int n, const std::string& s, u8 pad) {
  for (int i = 0; i < n; i++) p[i] = i < (int)s.size() ? (u8)s[i] : pad;
}

static const u8 EQ_INST[18] = {0x01, 0x64, 0, 0, 0, 0x32, 0x02, 0xE8, 0x03, 0, 0, 0x32, 0x04, 0x88, 0x13, 0, 0, 0x32};
static const u8 EQ_D_MFX[18] = {0x00, 0x64, 0, 0, 0, 0x32, 0x02, 0xE8, 0x03, 0, 0, 0x32, 0x04, 0x88, 0x13, 0, 0, 0x32};
static const u8 EQ_D_DEL[18] = {0x00, 0xF4, 0x01, 0, 0, 0x32, 0x02, 0xE8, 0x03, 0, 0, 0x32, 0x05, 0x10, 0x27, 0, 0, 0x32};
static const u8 EQ_D_REV[18] = {0x00, 0xC8, 0, 0, 0, 0x32, 0x02, 0xE8, 0x03, 0, 0, 0x32, 0x05, 0x60, 0x22, 0, 0, 0x32};

void Song::clearEq(int e) { memcpy(eq(e), e == EQ_MFX ? EQ_D_MFX : e == EQ_DEL ? EQ_D_DEL : e == EQ_REV ? EQ_D_REV : EQ_INST, 18); }
bool Song::eqDefault(int e) { return !memcmp(eq(e), EQ_INST, 18); }
void Song::clearScale(int s) {
  u8* p = scale(s);
  memset(p, 0, SCALE_SIZE);
  p[0] = 0xFF; p[1] = 0x0F;
  putStr(p + 26, 16, s == 0 ? "CHROMATIC" : "", 0xFF);
  float t = 440.f; memcpy(p + 42, &t, 4);
}
void Song::clearInst(int i) {
  u8* p = inst(i);
  memset(p, 0xFF, 0x57); memset(p + 0x57, 0, INST_SIZE - 0x57);
  p[I_TRANSP] = 1; p[I_TIC] = 1;
  hyperShape[i] = 0;
}
void Song::clearTable(int t) { for (int r = 0; r < 16; r++) { u8* p = table(t, r); p[0] = 0; p[1] = 0xFF; for (int k = 0; k < 3; k++) { p[2 + k * 2] = 0xFF; p[3 + k * 2] = 0; } } }
void Song::clearPhrase(int n) { for (int r = 0; r < 16; r++) { u8* p = phrase(n, r); p[0] = p[1] = p[2] = 0xFF; for (int k = 0; k < 3; k++) { p[3 + k * 2] = 0xFF; p[4 + k * 2] = 0; } } }
void Song::clearChain(int c) { for (int r = 0; r < 16; r++) { chain(c, r)[0] = 0xFF; chain(c, r)[1] = 0; } }

void Song::clear() {
  memset(d, 0, sizeof d);
  memcpy(d, "M8VERSION", 10); d[10] = 0x50; d[11] = 6; d[12] = 0; d[13] = 0x10;
  putStr(d + O_DIR, 128, "/Songs/");
  setTempo(120.f);
  static const u8 ms[27] = {0, 0, 0, 0, 9, 1, 3, 0, 11, 1, 2, 3, 4, 5, 6, 7, 8, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0};
  memcpy(d + O_MIDI, ms, 27);
  u8* m = mix();
  m[MX_VOL] = 0xE0; for (int i = 0; i < 11; i++) m[MX_TRK + i] = 0xE0;
  m[MX_IN1] = 0; m[MX_IN2] = 0xFF; m[MX_DJF] = 0x80; m[MX_REL] = 0x10;
  u8* f = fx();
  f[FX_XMM] = 0x40; f[FX_XMF] = 0x80; f[FX_XMW] = 0xFF; f[FX_XMR] = 0;
  f[FX_DTL] = 0x30; f[FX_DTR] = 0x30; f[FX_DFB] = 0x80; f[FX_DW] = 0xFF; f[FX_DR] = 0;
  f[FX_RS] = 0xFF; f[FX_RD] = 0xC0; f[FX_RM] = 0x10; f[FX_RF] = 0xFF; f[FX_RW] = 0xFF; f[FX_RH] = 0;
  f[FX_OTI] = 0x80; f[FX_OTC] = 0x80;
  memset(d + O_GROOVE, 0xFF, 32 * 16);
  for (int g = 0; g < N_GROOVE; g++) groove(g)[0] = groove(g)[1] = 6;
  memset(d + O_SONG, 0xFF, 2048);
  for (int i = 0; i < N_PHRASE; i++) clearPhrase(i);
  for (int i = 0; i < N_CHAIN; i++) clearChain(i);
  for (int i = 0; i < N_TABLE; i++) clearTable(i);
  for (int i = 0; i < N_INST; i++) clearInst(i);
  for (int i = 0; i < N_SCALE; i++) clearScale(i);
  for (int i = 0; i < N_EQ; i++) clearEq(i);
  memset(rowMark, 0, sizeof rowMark); memset(chainMark, 0, sizeof chainMark);
  workSeconds = 0; ctrlSurface = 0; defGroove = 0; defScale = 0; pad = 0;
}

bool Song::chainEmpty(int c) { for (int r = 0; r < 16; r++) if (chain(c, r)[0] != 0xFF) return false; return true; }
bool Song::phraseEmpty(int n) {
  for (int r = 0; r < 16; r++) { u8* p = phrase(n, r); if (p[0] != 0xFF || p[1] != 0xFF || p[2] != 0xFF || p[3] != 0xFF || p[5] != 0xFF || p[7] != 0xFF) return false; }
  return true;
}
bool Song::tableEmpty(int t) {
  for (int r = 0; r < 16; r++) { u8* p = table(t, r); if (p[0] || p[1] != 0xFF || p[2] != 0xFF || p[4] != 0xFF || p[6] != 0xFF) return false; }
  return true;
}
bool Song::chainHasNotes(int c) {
  if (c >= N_CHAIN) return false;
  for (int r = 0; r < 16; r++) { int p = chain(c, r)[0]; if (p == 0xFF) continue; for (int k = 0; k < 16; k++) if (phrase(p, k)[0] != 0xFF) return true; }
  return false;
}
int Song::freeChain(int from) {
  std::vector<bool> used(256);
  for (int i = 0; i < 2048; i++) used[d[O_SONG + i]] = true;
  for (int k = 0; k < N_CHAIN; k++) { int c = (from + k) % N_CHAIN; if (!used[c] && chainEmpty(c)) return c; }
  return -1;
}
int Song::freePhrase(int from) {
  std::vector<bool> used(256);
  for (int c = 0; c < N_CHAIN; c++) for (int r = 0; r < 16; r++) used[chain(c, r)[0]] = true;
  for (int k = 0; k < N_PHRASE; k++) { int p = (from + k) % N_PHRASE; if (!used[p] && phraseEmpty(p)) return p; }
  return -1;
}
int Song::freeInst(int from) { for (int k = 0; k < N_INST; k++) { int i = (from + k) % N_INST; if (inst(i)[0] == IT_NONE) return i; } return -1; }
int Song::freeTable(int from) { for (int t = from; t < N_TABLE; t++) if (tableEmpty(t)) return t; return -1; }
int Song::freeGroove(int from) { for (int g = from; g < N_GROOVE; g++) { u8* p = groove(g); if (p[0] == 6 && p[1] == 6 && p[2] == 0xFF) return g; } return -1; }
int Song::freeEq(int from) {
  std::vector<bool> used(256);
  for (int i = 0; i < N_INST; i++) if (inst(i)[0] != IT_NONE) used[inst(i)[I_EQ]] = true;
  for (int e = from; e < 128; e++) if (!used[e] && eqDefault(e)) return e;
  return -1;
}

void initInstrument(u8* p, int type) {
  u8 name[12]; memcpy(name, p + I_NAME, 12);
  u8 tr = p[I_TRANSP], tic = p[I_TIC];
  memset(p, 0xFF, 0x57); memset(p + 0x57, 0, INST_SIZE - 0x57);
  p[0] = (u8)type; memcpy(p + I_NAME, name, 12); p[I_TRANSP] = tr & 1; p[I_TIC] = tic == 0xFF ? 1 : tic;
  if (type == IT_NONE) return;
  p[I_VOL] = 0; p[I_PIT] = 0; p[I_FIN] = 0x80;
  // filter, cutoff, res, amp, limit, pan, dry, mfx, delay, reverb
  auto tail = [&](int o) { p[o] = 0; p[o + 1] = 0xFF; p[o + 2] = 0; p[o + 3] = 0; p[o + 4] = 0; p[o + 5] = 0x80; p[o + 6] = 0xC0; p[o + 7] = p[o + 8] = p[o + 9] = 0; };
  switch (type) {
    case IT_WAV: p[18] = 0; p[19] = 0x20; p[20] = p[21] = p[22] = 0; tail(23); break;
    case IT_MACRO: p[18] = 0; p[19] = p[20] = 0x80; p[21] = p[22] = 0; tail(23); break;
    case IT_SAMPLER: p[18] = p[19] = p[20] = p[21] = 0; p[22] = 0xFF; p[23] = 0; tail(24); break;
    case IT_FM:
      memset(p + 18, 0, 33);
      for (int i = 0; i < 4; i++) { p[23 + i * 2] = 1; p[31 + i * 2] = 0x80; }
      tail(51);
      break;
    case IT_HYPER: {
      static const u8 ch[16][6] = {{0, 4, 7, 12, 16, 19}, {0, 3, 7, 12, 15, 19}, {0, 4, 7, 11, 14, 19}, {0, 3, 7, 10, 14, 19}, {0, 4, 7, 10, 14, 17}, {0, 5, 7, 12, 17, 19}, {0, 2, 7, 12, 14, 19}, {0, 3, 6, 9, 12, 15},
        {0, 4, 8, 12, 16, 20}, {0, 7, 12, 19, 24, 31}, {0, 12, 24, 0, 12, 24}, {0, 0, 0, 0, 0, 0}, {0, 4, 9, 12, 16, 21}, {0, 3, 8, 12, 15, 20}, {0, 5, 10, 15, 19, 24}, {0, 7, 14, 16, 23, 28}};
      p[18] = 0; memcpy(p + 19, ch[0], 6); p[25] = 0; p[26] = 0x80; p[27] = 0x10; p[28] = 0x80; p[29] = 0x80;
      tail(30);
      for (int c = 0; c < 16; c++) { p[I_CHORDS + c * 7] = 0xFF; memcpy(p + I_CHORDS + c * 7 + 1, ch[c], 6); }
      break;
    }
    case IT_MIDI: p[15] = 0; p[16] = 1; p[17] = p[18] = 0xFF; p[19] = p[20] = p[21] = 0; break;
    case IT_EXT: p[18] = 0; p[19] = 0; p[20] = 1; p[21] = p[22] = 0xFF; tail(31); break;
  }
  p[I_EQ] = 0xFF;
  static const u8 md[24] = {0, 0xFF, 0, 0, 0x80, 0xFF, 0, 0xFF, 0, 0, 0x80, 0xFF, 0x30, 0xFF, 0, 0, 0x10, 0xFF, 0x30, 0xFF, 0, 0, 0x10, 0xFF};
  memcpy(p + I_MOD, md, 24);
}

// ------------------------------------------------------------------ files
static int verOf(const std::vector<u8>& b) { return ((b[11] & 15) << 8) | b[10]; }  // 0x650 = 6.5.0
static bool isM8(const std::vector<u8>& b) { return b.size() > 14 && !memcmp(b.data(), "M8VERSION", 9); }
static const char XT[9] = "M8AXEXT1";

// FX command numbering moved between firmware generations
static u8 cvtFx(int ver, u8 c) {
  if (c == 0xFF || c >= 0x80 || ver >= 0x300) return c;
  // v2 lacked RNL, RMX, TBX and OFF
  static const u8 m[23] = {0, 1, 2, 3, 4, 5, 6, 8, 9, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 24, 25};
  return c < 23 ? m[c] : (u8)(c + 4);
}
static void cvtInst(int ver, u8* p) {
  if (p[0] > 6) { p[0] = IT_NONE; return; }
  if (ver < 0x410) { u8 te = p[I_TRANSP]; p[I_TRANSP] = te & 1; u8 e = te >> 1; p[I_EQ] = (ver >= 0x400 && e < 32) ? e : 0xFF; }
  if (ver < 0x300 && p[0] != IT_MIDI) {  // v2 had fixed AHD, AHD, LFO, LFO blocks right after the parameters
    int o = p[0] == IT_FM ? 61 : p[0] == IT_SAMPLER ? 34 : 33;
    u8 a[24]; memcpy(a, p + o, 24);
    u8* m = p + I_MOD;
    for (int k = 0; k < 2; k++) { u8 *s = a + k * 6, *q = m + k * 6; q[0] = s[0] & 15; q[1] = s[1]; q[2] = s[2]; q[3] = s[3]; q[4] = s[4]; q[5] = 0xFF; }
    for (int k = 2; k < 4; k++) { u8 *s = a + k * 6, *q = m + k * 6; q[0] = 0x30 | (s[1] & 15); q[1] = s[4]; q[2] = s[0]; q[3] = s[2]; q[4] = s[3]; q[5] = 0xFF; }
  }
}

std::string songFromBytes(Song& s, const std::vector<u8>& b) {
  if (!isM8(b) || b.size() < 0x1A970) return "NOT AN M8 SONG FILE";
  int ver = verOf(b);
  auto def = std::make_unique<Song>();
  s.clear();
  size_t n = std::min<size_t>(b.size(), SONG_SIZE);
  // only copy the regions that the file's firmware version defined
  size_t upto = ver >= 0x650 ? n : ver >= 0x410 ? std::min<size_t>(n, O_GPPQ) : ver >= 0x250 ? std::min<size_t>(n, O_EQ) : std::min<size_t>(n, O_SCALE);
  memcpy(s.d, b.data(), upto);
  if (ver >= 0x400 && ver < 0x410)  // 32 instrument EQs followed by mix + 3 sends
    for (int e = 0; e < 36; e++) { size_t o = O_EQ + e * 18; if (o + 18 <= b.size()) memcpy(s.eq(e < 32 ? e : EQ_MIX + e - 32), b.data() + o, 18); }
  memcpy(s.d, def->d, 14);
  if (ver < 0x600) memcpy(s.mix() + MX_ATK, def->d + O_MIX + MX_ATK, 3);
  if (ver < 0x610) { s.mix()[MX_OTT] = 0; memcpy(s.fx() + FX_RH, def->d + O_FXSET + FX_RH, 4); }
  if (ver < 0x300) {
    for (int i = 0; i < N_PHRASE * 16; i++) { u8* p = s.phrase(0) + i * 9; for (int k = 0; k < 3; k++) p[3 + k * 2] = cvtFx(ver, p[3 + k * 2]); }
    for (int i = 0; i < N_TABLE * 16; i++) { u8* p = s.table(0) + i * 8; for (int k = 0; k < 3; k++) p[2 + k * 2] = cvtFx(ver, p[2 + k * 2]); }
  }
  for (int i = 0; i < N_INST; i++) {
    cvtInst(ver, s.inst(i));
    if (ver < 0x410 && s.inst(i)[I_EQ] < 128 && s.eqDefault(s.inst(i)[I_EQ])) s.inst(i)[I_EQ] = 0xFF;
  }
  for (int i = 0; i < N_SCALE; i++) { float t; memcpy(&t, s.scale(i) + 42, 4); if (!(t > 220 && t < 880)) { t = 440; memcpy(s.scale(i) + 42, &t, 4); } }
  s.setTempo(s.tempo());
  if (b.size() >= SONG_SIZE + 8 + 647 && !memcmp(&b[SONG_SIZE], XT, 8)) {
    const u8* e = &b[SONG_SIZE + 8];
    memcpy(s.hyperShape, e, 128); memcpy(s.rowMark, e + 128, 256); memcpy(s.chainMark, e + 384, 256); memcpy(&s.workSeconds, e + 640, 4);
    s.ctrlSurface = e[644]; s.defGroove = e[645] & 31; s.defScale = e[646] & 15;
  }
  return "";
}
std::vector<u8> songToBytes(Song& s) {
  std::vector<u8> b(s.d, s.d + SONG_SIZE);
  b.insert(b.end(), XT, XT + 8);
  b.insert(b.end(), s.hyperShape, s.hyperShape + 128);
  b.insert(b.end(), s.rowMark, s.rowMark + 256);
  b.insert(b.end(), s.chainMark, s.chainMark + 256);
  u8 w[4]; memcpy(w, &s.workSeconds, 4);
  b.insert(b.end(), w, w + 4);
  b.push_back(s.ctrlSurface); b.push_back(s.defGroove); b.push_back(s.defScale);
  return b;
}
std::string instFromBytes(Song& s, int slot, const std::vector<u8>& b) {
  if (!isM8(b) || b.size() < 14 + INST_SIZE) return "NOT AN M8 INSTRUMENT";
  int ver = verOf(b);
  u8* p = s.inst(slot);
  memcpy(p, &b[14], INST_SIZE); cvtInst(ver, p);
  s.clearTable(slot);
  if (b.size() >= 14 + INST_SIZE + 128) {
    memcpy(s.table(slot), &b[14 + INST_SIZE], 128);
    for (int r = 0; r < 16; r++) for (int k = 0; k < 3; k++) s.table(slot, r)[2 + k * 2] = cvtFx(ver, s.table(slot, r)[2 + k * 2]);
  }
  bool hadEq = p[I_EQ] < 128;
  p[I_EQ] = 0xFF;
  if (hadEq && b.size() >= 0x165 + 18) { int e = s.freeEq(); if (e >= 0) { memcpy(s.eq(e), &b[0x165], 18); p[I_EQ] = (u8)e; } }
  s.hyperShape[slot] = (b.size() >= 0x165 + 19 && b[0x165 + 18] < 12) ? b[0x165 + 18] : 0;
  return "";
}
static std::vector<u8> hdr() { static const u8 h[14] = {'M', '8', 'V', 'E', 'R', 'S', 'I', 'O', 'N', 0, 0x50, 6, 0, 0x10}; return std::vector<u8>(h, h + 14); }
std::vector<u8> instToBytes(Song& s, int slot) {
  std::vector<u8> b = hdr();
  u8* p = s.inst(slot);
  b.insert(b.end(), p, p + INST_SIZE);
  b.insert(b.end(), s.table(slot), s.table(slot) + 128);
  const u8* e = p[I_EQ] < 128 ? s.eq(p[I_EQ]) : EQ_INST;
  b.insert(b.end(), e, e + 18);
  if (s.hyperShape[slot]) b.push_back(s.hyperShape[slot]);
  return b;
}
std::string scaleFromBytes(Song& s, int slot, const std::vector<u8>& b) {
  if (!isM8(b) || b.size() < 14 + 42) return "NOT AN M8 SCALE";
  memcpy(s.scale(slot), &b[14], 42);
  float t = 440; if (b.size() >= 14 + 46) memcpy(&t, &b[56], 4);
  if (!(t > 220 && t < 880)) t = 440;
  memcpy(s.scale(slot) + 42, &t, 4);
  return "";
}
std::vector<u8> scaleToBytes(Song& s, int slot) { auto b = hdr(); b.insert(b.end(), s.scale(slot), s.scale(slot) + SCALE_SIZE); return b; }
std::string themeFromBytes(Theme& t, const std::vector<u8>& b) { if (!isM8(b) || b.size() < 14 + 39) return "NOT AN M8 THEME"; memcpy(t.c, &b[14], 39); return ""; }
std::vector<u8> themeToBytes(const Theme& t) { auto b = hdr(); b.insert(b.end(), &t.c[0][0], &t.c[0][0] + 39); return b; }

bool readFile(const std::string& path, std::vector<u8>& out) {
  FILE* f = fopen(path.c_str(), "rb");
  if (!f) return false;
  fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
  if (n < 0) { fclose(f); return false; }
  out.resize(n);
  size_t r = n ? fread(out.data(), 1, n, f) : 0;
  fclose(f);
  return r == (size_t)n;
}
// write to a temp file then rename, so a crash never truncates an existing song
bool writeFile(const std::string& path, const std::vector<u8>& b) {
  std::string tmp = path + ".tmp";
  FILE* f = fopen(tmp.c_str(), "wb");
  if (!f) return false;
  bool ok = fwrite(b.data(), 1, b.size(), f) == b.size();
  ok = (fclose(f) == 0) && ok;
  if (!ok) { remove(tmp.c_str()); return false; }
#ifdef _WIN32
  remove(path.c_str());
#endif
  return rename(tmp.c_str(), path.c_str()) == 0;
}
