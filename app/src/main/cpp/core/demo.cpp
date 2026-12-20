// Factory content generated on first run: folders, drum samples, scales, themes, presets, one demo song.
#include "ui.h"
#include <filesystem>
#include <memory>
namespace fs = std::filesystem;

static void wr(const std::string& p, std::vector<float> d, std::vector<int> cues = {}) {
  float pk = 1e-6f; for (float f : d) pk = std::max(pk, std::fabs(f)); for (auto& f : d) f *= .95f / pk; size_t n = d.size(), fo = std::min<size_t>(200, n); for (size_t i = 0; i < fo; i++) d[n - 1 - i] *= i / (float)fo;
  Sample s; s.ch = 1; s.rate = 44100; s.bits = 16; s.d = std::move(d); s.cues = cues; wavWrite(p, s);
}
static std::vector<float> drum(int k, Rng& r) {
  const float R = 44100; std::vector<float> o; float ph = 0, a = 0, b = 0, h = 0; auto len = [&](float s) { o.resize((size_t)(s * R)); };
  switch (k) {
    case 0: len(.42f); for (size_t i = 0; i < o.size(); i++) { float t = i / R, f = 46 + 210 * std::exp(-t * 42); ph += f / R; o[i] = sat(std::sin(ph * 2 * PI_F) * std::exp(-t * 7.5f) * 1.7f) + .25f * r.bi() * std::exp(-t * 900); } break;
    case 1: len(.26f); for (size_t i = 0; i < o.size(); i++) { float t = i / R; ph += (185 + 120 * std::exp(-t * 60)) / R; float n = r.bi(); a += .55f * (n - a); b += .06f * (a - b); o[i] = std::sin(ph * 2 * PI_F) * std::exp(-t * 26) * .7f + (a - b) * std::exp(-t * 17) * .9f; } break;
    case 2: len(.07f); for (size_t i = 0; i < o.size(); i++) { float t = i / R, n = 0; static const float q[6] = {3217, 4391, 5447, 6731, 8219, 9973}; for (float f : q) n += frac(t * f) < .5f ? 1.f : -1.f; n = n / 6 + r.bi() * .8f; a += .5f * (n - a); o[i] = (n - a) * std::exp(-t * 62); } break;
    case 3: len(.38f); for (size_t i = 0; i < o.size(); i++) { float t = i / R, n = r.bi(); a += .5f * (n - a); o[i] = (n - a) * std::exp(-t * 10); } break;
    case 4: len(.3f); for (size_t i = 0; i < o.size(); i++) { float t = i / R, n = r.bi(), g = 0; for (int c = 0; c < 4; c++) { float u = t - c * .011f; if (u >= 0) g = std::max(g, std::exp(-u * (c == 3 ? 20.f : 190.f))); } a += .45f * (n - a); b += .10f * (a - b); o[i] = (a - b) * g; } break;
    case 5: len(.06f); for (size_t i = 0; i < o.size(); i++) { float t = i / R; o[i] = (std::sin(2 * PI_F * 1720 * t) + .6f * std::sin(2 * PI_F * 2510 * t)) * std::exp(-t * 95); } break;
    case 6: len(.35f); for (size_t i = 0; i < o.size(); i++) { float t = i / R; ph += (98 + 90 * std::exp(-t * 18)) / R; o[i] = std::sin(ph * 2 * PI_F) * std::exp(-t * 9); } break;
    default: len(.09f); for (size_t i = 0; i < o.size(); i++) { float t = i / R, n = r.bi(); h += .22f * (n - h); o[i] = (n - h) * std::exp(-t * 40) * std::min(1.f, t * 90); }
  }
  return o;
}
static void note(Song& s, int p, int r, int n, int v, int i) { u8* q = s.phrase(p, r); q[0] = (u8)n; q[1] = (u8)v; q[2] = (u8)i; }
static void fx(Song& s, int p, int r, int c, int cmd, int v) { u8* q = s.phrase(p, r); q[3 + c * 2] = (u8)cmd; q[4 + c * 2] = (u8)v; }
static void env(u8* p, int m, int type, int dest, int amt, int a, int b, int c, int d = 0xFF) { u8* q = p + I_MOD + m * 6; q[0] = (u8)(type << 4 | dest); q[1] = (u8)amt; q[2] = (u8)a; q[3] = (u8)b; q[4] = (u8)c; q[5] = (u8)d; }
static void nm(u8* p, const char* n) { putStr(p + I_NAME, 12, n, 0xFF); }

static void makeInstruments(Song& s) {
  auto tail = [&](int i, int fil, int cut, int res, int amp, int lim, int dry, int mx, int de, int rv) { u8* p = s.inst(i) + instDef(s.inst(i)[0]).tail; p[0] = (u8)fil; p[1] = (u8)cut; p[2] = (u8)res; p[3] = (u8)amp; p[4] = (u8)lim; p[6] = (u8)dry; p[7] = (u8)mx; p[8] = (u8)de; p[9] = (u8)rv; };
  auto smp = [&](int i, const char* n, const char* f, int dry, int rv) { u8* p = s.inst(i); initInstrument(p, IT_SAMPLER); nm(p, n); p[I_TRANSP] = 0; putStr(p + I_PATH, 128, std::string("/Samples/Factory/") + f); tail(i, 0, 255, 0, 0, 0, dry, 0, 0, rv); };
  u8* p; smp(0, "KICK", "KICK.wav", 0xE0, 0); smp(1, "SNARE", "SNARE.wav", 0xB0, 0x50); smp(2, "HAT", "HAT.wav", 0x80, 0x18); smp(3, "OPENHAT", "OPENHAT.wav", 0x78, 0x30); smp(4, "CLAP", "CLAP.wav", 0x98, 0x70);
  p = s.inst(5); initInstrument(p, IT_WAV); nm(p, "CHIPBASS"); p[18] = 4; p[19] = 0x60; p[20] = 0; p[21] = 0x30; tail(5, 6, 0x58, 0x50, 0x20, 5, 0xB8, 0, 0, 0); env(p, 0, 0, 1, 0xFF, 0, 0x08, 0x20); env(p, 1, 0, 7, 0x50, 0, 0, 0x18);
  p = s.inst(6); initInstrument(p, IT_HYPER); nm(p, "SWARMPAD"); p[27] = 0x08; p[28] = 0xC0; p[29] = 0x50; tail(6, 1, 0x88, 0x20, 0, 0, 0x88, 0x60, 0x30, 0x90); env(p, 0, 1, 1, 0xFF, 0x10, 0x60, 0xA0, 0x60); env(p, 1, 4, 1, 0x30, 0, 2, 0x0A, 0x00); env(p, 2, 3, 7, 0x28, 1, 0, 0x40); p[I_CHORDS + 7 * 1] = 0xFF;
  p = s.inst(7); initInstrument(p, IT_FM); nm(p, "GLASSBELL"); p[18] = 7; p[23] = 3; p[24] = 50; p[25] = 1; p[27] = 7; p[28] = 2; p[29] = 2; p[31] = 0x70; p[33] = 0xA0; p[35] = 0x48; p[37] = 0x48; tail(7, 0, 255, 0, 0, 0, 0x90, 0x20, 0x90, 0x80); env(p, 0, 0, 1, 0xFF, 0, 2, 0x48); p[39] = 1; p[47] = 0xFF;
  p = s.inst(8); initInstrument(p, IT_MACRO); nm(p, "PLUCK"); p[18] = 28; p[19] = 0x50; p[20] = 0x60; tail(8, 2, 0x38, 0, 0, 0, 0xA0, 0x40, 0x70, 0x60); env(p, 0, 0, 1, 0xFF, 0, 0x10, 0x30);
  p = s.inst(9); initInstrument(p, IT_WAV); nm(p, "VOXLEAD"); p[18] = 0x3F; p[19] = 0xFF; p[22] = 0x10; tail(9, 1, 0xA8, 0x30, 0, 0, 0x78, 0x50, 0x80, 0x70); env(p, 0, 1, 1, 0xFF, 2, 0x20, 0xB0, 0x18); env(p, 2, 3, 6, 0x90, 0, 1, 0x18); env(p, 3, 3, 2, 0x14, 1, 0, 0x02);
  p = s.inst(10); initInstrument(p, IT_WAV); nm(p, "ARP8BIT"); p[18] = 2; p[19] = 0x1F; tail(10, 1, 0xC0, 0x10, 0, 0, 0x58, 0x20, 0x80, 0x50); env(p, 0, 0, 1, 0xFF, 0, 1, 0x0A); env(p, 2, 3, 6, 0x60, 0, 0, 0x20); p[I_TIC] = 2; s.table(10, 1)[0] = 12; s.table(10, 2)[2] = F_HOP;
  p = s.inst(11); initInstrument(p, IT_FM); nm(p, "SUBDROP"); p[18] = 0; p[31] = 0x30; p[33] = 0x30; p[35] = 0x40; p[37] = 0xC0; tail(11, 0, 255, 0, 0x20, 5, 0xC0, 0, 0, 0); env(p, 0, 0, 1, 0xFF, 0, 0x10, 0x30); env(p, 1, 0, 2, 0xA0, 0, 0, 4);
}
static void makeSong(Song& s) {
  s.clear(); putStr(s.d + O_NAME, 12, "FIRSTLIGHT"); s.setTempo(112); s.groove(0)[0] = 7; s.groove(0)[1] = 5; makeInstruments(s);
  static const int root[4] = {33, 29, 36, 31};  // A F C G
  for (int r = 0; r < 16; r += 4) note(s, 0, r, 36, r ? 0x70 : 0x7F, 0); note(s, 0, 10, 36, 0x50, 0);  // kick
  for (int r = 0; r < 16; r += 4) note(s, 1, r, 36, r ? 0x70 : 0x7F, 0); note(s, 1, 14, 36, 0x60, 0); note(s, 1, 15, 36, 0x40, 0);
  note(s, 2, 4, 36, 0x70, 1); note(s, 2, 12, 36, 0x70, 1); note(s, 2, 15, 36, 0x28, 1); fx(s, 2, 15, 0, F_CHA, 0x80); note(s, 3, 4, 36, 0x70, 1); note(s, 3, 12, 36, 0x70, 4); note(s, 3, 14, 36, 0x50, 1); fx(s, 3, 14, 0, F_RET, 0x03);
  for (int r = 0; r < 16; r++) { note(s, 4, r, 36, r % 4 == 2 ? 0x60 : r % 2 ? 0x24 : 0x40, r % 8 == 6 ? 3 : 2); if (r % 2) fx(s, 4, r, 0, F_CHA, 0xB0); }
  for (int b = 0; b < 4; b++) {  // bass 10-13, chords 14-17, arp 18-1B
    int p = 0x10 + b, n = root[b] - 12; note(s, p, 0, n, 0x70, 5); note(s, p, 3, n, 0x50, 5); note(s, p, 6, n + 12, 0x58, 5); note(s, p, 8, n, 0x68, 5); note(s, p, 11, n, 0x50, 5); note(s, p, 14, n + 7, 0x58, 5); fx(s, p, 6, 0, F_PSL, 3); fx(s, p, 11, 1, 0x89, 0x20);
    p = 0x14 + b; note(s, p, 0, root[b], 0x60, 6); fx(s, p, 0, 0, 0x83, b == 0 ? 1 : 0); s.phrase(p, 15)[0] = 0x80; p = 0x18 + b; static const int ar[8] = {0, 7, 12, 15, 19, 15, 12, 7}; for (int r = 0; r < 16; r++) { int k = ar[r % 8]; if (b && (k == 15)) k = 16; note(s, p, r, root[b] + 12 + k, r % 4 ? 0x38 : 0x54, 8); } fx(s, p, 0, 0, 0x84, 0); fx(s, p, 1, 0, F_REP, 4); }
  static const int mel[4][8] = {{57, -1, 60, 64, -1, 62, 60, -1}, {57, -1, -1, 60, 65, -1, 64, -1}, {64, -1, 67, 72, -1, 71, 67, -1}, {62, -1, 59, 62, -1, 67, 66, 62}}; for (int b = 0; b < 4; b++) for (int k = 0; k < 8; k++) if (mel[b][k] > 0) note(s, 0x1C + b, k * 2, mel[b][k] == 66 ? 64 : mel[b][k], k ? 0x44 : 0x5C, 7);
  for (int b = 0; b < 4; b++) { note(s, 0x20 + b, 0, root[b] + 24, 0x50, 9); note(s, 0x20 + b, 8, root[b] + 24 + (b == 0 ? 3 : 4), 0xFF, 0xFF); fx(s, 0x20 + b, 8, 0, F_PSL, 6); s.phrase(0x20 + b, 14)[0] = 0x80; note(s, 0x24 + b, 0, root[b] + 24, 0x48, 10); fx(s, 0x24 + b, 0, 0, F_RET, 0x06); note(s, 0x24 + b, 12, root[b] + 31, 0x48, 10); }
  note(s, 0x28, 0, 24, 0x70, 11); fx(s, 0x29, 0, 0, F_VMX, 0xE0);
  auto ch = [&](int c, std::vector<int> v) { for (size_t i = 0; i < v.size(); i++) s.chain(c, (int)i)[0] = (u8)v[i]; }; ch(0, {0, 0, 0, 1}); ch(1, {2, 2, 2, 3}); ch(2, {4, 4, 4, 4}); ch(3, {0x10, 0x11, 0x12, 0x13}); ch(4, {0x14, 0x15, 0x16, 0x17}); ch(5, {0x18, 0x19, 0x1A, 0x1B}); ch(6, {0x1C, 0x1D, 0x1E, 0x1F}); ch(7, {0x20, 0x21, 0x22, 0x23}); ch(8, {0x24, 0x25, 0x26, 0x27}); ch(9, {0x28, 0x29, 0x29, 0x29}); ch(0xFE, {0xFE, 0xFE, 0xFE, 0xFE});
  static const int E = 0xFE, rows[9][8] = {{E, E, E, E, 4, E, 6, 9}, {E, E, 2, E, 4, 5, 6, E}, {0, E, 2, 3, 4, 5, E, E}, {0, 1, 2, 3, 4, 5, 6, E}, {0, 1, 2, 3, 4, 5, 6, 8}, {E, E, 2, E, 4, E, 7, 9}, {0, 1, 2, 3, 4, 5, 7, 8}, {0, 1, 2, 3, 4, 8, 6, 5}, {E, E, E, E, 4, E, 6, 9}}; for (int r = 0; r < 9; r++) for (int t = 0; t < 8; t++) s.row(r)[t] = (u8)rows[r][t];
  s.fx()[FX_DTL] = 0x30; s.fx()[FX_DTR] = 0x40; s.fx()[FX_DFB] = 0x70; s.fx()[FX_DR] = 0x50; s.fx()[FX_RH] = 0x18; s.fx()[FX_RD] = 0xA8; s.mix()[MX_LIM] = 0x18; s.mix()[MX_OTT] = 0x10; s.mix()[MX_TRK + 5] = 0xC8; s.mix()[MX_TRK + 6] = 0xD0;
}

const ThemePreset THEMES[8] = {
    {"DEEPSEA", {{1, 12, 27}, {20, 36, 54}, {62, 82, 100}, {88, 110, 130}, {206, 217, 232}, {150, 236, 172}, {47, 240, 186}, {40, 216, 220}, {40, 216, 170}, {70, 205, 215}, {98, 255, 204}, {203, 254, 0}, {250, 60, 10}}},
    {"OLED", {{0, 0, 0}, {34, 38, 42}, {88, 96, 104}, {124, 134, 142}, {235, 240, 244}, {150, 236, 172}, {47, 240, 186}, {40, 216, 220}, {40, 216, 170}, {70, 205, 215}, {98, 255, 204}, {203, 254, 0}, {250, 60, 10}}},
    {"MONO", {{0, 0, 0}, {38, 38, 38}, {94, 94, 94}, {134, 134, 134}, {240, 240, 240}, {255, 255, 255}, {255, 255, 255}, {255, 255, 255}, {200, 200, 200}, {205, 205, 205}, {110, 110, 110}, {190, 190, 190}, {255, 255, 255}}},
    {"SAKURA", {{0, 0, 0}, {42, 27, 35}, {116, 86, 101}, {160, 122, 140}, {250, 232, 240}, {255, 158, 196}, {255, 92, 160}, {255, 126, 182}, {186, 146, 255}, {255, 160, 200}, {255, 140, 190}, {255, 200, 120}, {255, 70, 90}}},
    {"CLASSIC", {{0, 0, 0}, {30, 30, 40}, {84, 90, 110}, {120, 126, 148}, {240, 240, 250}, {250, 220, 40}, {60, 230, 80}, {60, 210, 250}, {250, 60, 140}, {130, 190, 210}, {60, 210, 120}, {230, 220, 40}, {250, 50, 60}}},
    {"AMBER", {{16, 8, 0}, {52, 30, 6}, {120, 74, 18}, {160, 100, 26}, {255, 190, 80}, {255, 226, 150}, {255, 240, 190}, {255, 130, 20}, {255, 130, 20}, {220, 130, 30}, {150, 90, 20}, {255, 170, 40}, {255, 70, 10}}},
    {"ULTRA", {{14, 4, 30}, {42, 22, 72}, {98, 70, 150}, {130, 100, 190}, {236, 224, 255}, {255, 120, 220}, {120, 255, 200}, {255, 80, 180}, {120, 200, 255}, {170, 110, 255}, {110, 90, 255}, {230, 90, 240}, {255, 90, 90}}},
    {"PAPER", {{236, 232, 222}, {206, 200, 188}, {150, 142, 128}, {110, 102, 92}, {28, 26, 24}, {30, 110, 190}, {20, 150, 70}, {214, 30, 110}, {214, 30, 110}, {90, 84, 78}, {110, 190, 200}, {200, 180, 30}, {220, 60, 50}}}};

// The tutorial starts from six ready instruments, one per track, and nothing else
void tutorialSong(Song& s, const std::string& root) {
  s.clear(); s.setTempo(116); auto tp = std::make_unique<Song>(); Song& t = *tp; t.clear(); makeInstruments(t);
  static const int from[6] = {0, 1, 2, 5, 6, 0}; for (int i = 0; i < 6; i++) { memcpy(s.inst(i), t.inst(from[i]), INST_SIZE); s.hyperShape[i] = t.hyperShape[from[i]]; }
  std::error_code ec; auto smp = [&](int i, const char* n, const char* f, const char* alt) { nm(s.inst(i), n); std::string p = std::string("/Samples/") + f; if (!fs::exists(fs::u8path(root + p), ec)) p = std::string("/Samples/Factory/") + alt; putStr(s.inst(i) + I_PATH, 128, p); };
  smp(0, "KICK", "909/KICK.wav", "KICK.wav"); smp(1, "SNARE", "909/SNARE.wav", "SNARE.wav"); smp(2, "HAT", "909/HAT.wav", "HAT.wav"); smp(5, "KALIMBA", "MALLETS/KALIMBA C5.wav", "RIM.wav"); nm(s.inst(3), "BASS"); nm(s.inst(4), "CHORDS");
  u8* p = s.inst(2) + instDef(IT_SAMPLER).tail; p[6] = 0xA0; p[9] = 0x10; p = s.inst(5) + instDef(IT_SAMPLER).tail; p[6] = 0xB0; p[8] = 0x30; p[9] = 0x20; p = s.inst(1) + instDef(IT_SAMPLER).tail; p[9] = 0x28;
  s.inst(0)[instDef(IT_SAMPLER).tail + 6] = 0xFF; s.inst(1)[instDef(IT_SAMPLER).tail + 6] = 0xE0; p = s.inst(3) + instDef(IT_WAV).tail; p[1] = 0x70; p[3] = 0x08; p[6] = 0x80;
  p = s.inst(4); u8* c = p + I_CHORDS + (p[18] & 15) * 7; static const u8 fifth[6] = {0, 7, 12, 19, 0, 0}; c[0] = 0x0F; memcpy(c + 1, fifth, 6); memcpy(p + 19, fifth, 6);  // no third, so it fits major and minor
  for (int r = 0; r < 4; r++) s.chain(0xFE, r)[0] = 0xFE;  // four silent bars
  s.fx()[FX_DTL] = 0x30; s.fx()[FX_DTR] = 0x40; s.fx()[FX_DFB] = 0x60; s.fx()[FX_DR] = 0x40; s.fx()[FX_RD] = 0xA0; s.mix()[MX_LIM] = 0x18;
}
// Ready-made instruments for the bundled sounds: sliced drum kits (note 0 = first drum) and tuned samples
static void soundInstruments(const std::string& root) {
  std::error_code ec; auto sp = std::make_unique<Song>(); Song& s = *sp; s.clear();
  for (const char* d : {"KITS", "KEYS", "MALLETS", "STRINGS", "WINDS", "HARDCORE/SYNTHS", "HARDCORE/BASS", "HARDCORE/LOOPS"}) {
    fs::path dir = fs::u8path(root + "/Samples/" + d); if (!fs::exists(dir, ec)) continue; fs::create_directories(fs::u8path(root + "/Instruments/" + d), ec); bool kit = std::string(d) == "KITS", loop = std::string(d) == "HARDCORE/LOOPS";
    for (auto it = fs::directory_iterator(dir, ec); !ec && it != fs::directory_iterator(); it.increment(ec)) {
      std::string f = it->path().filename().u8string(); if (f.size() < 5 || f.substr(f.size() - 4) != ".wav") continue; std::string n = f.substr(0, f.size() - 4); s.clearInst(0); u8* p = s.inst(0); initInstrument(p, IT_SAMPLER); nm(p, n.substr(0, 12).c_str());
      putStr(p + I_PATH, 128, std::string("/Samples/") + d + "/" + f); u8* t = p + instDef(IT_SAMPLER).tail; t[6] = 0xB0; if (kit) { p[I_TRANSP] = 0; p[19] = 1; } else if (loop) { int bpm = 0; for (size_t q = 0; q + 1 < n.size(); q++) if (n[q] == ' ' && atoi(n.c_str() + q) >= 100) bpm = atoi(n.c_str() + q); p[I_TRANSP] = 0; if (bpm && bpm < 256) { p[18] = 12; p[I_FIN] = (u8)bpm; } }  // the name holds the tempo it was made at, so it follows the song
      else { t[9] = 0x30; env(p, 0, 1, 1, 0xFF, 0, 0x40, 0xFF, 0x20); }
      std::string o = root + "/Instruments/" + d + "/" + n + ".m8i"; if (!fs::exists(fs::u8path(o), ec)) writeFile(o, instToBytes(s, 0)); } }
}

void writeDemo(const std::string& root) {
  std::error_code ec; for (const char* d : {"/Songs/DEMOS", "/Songs/Backup", "/Instruments/Factory", "/Samples/Factory", "/Samples/Recordings", "/Scales/Factory", "/Themes", "/Renders", "/Bundles", "/System", "/Wavetables"}) fs::create_directories(fs::u8path(root + d), ec);
  if (!fs::exists(fs::u8path(root + "/System/SOUNDS.v2"), ec) && fs::exists(fs::u8path(root + "/Samples/KITS"), ec)) { soundInstruments(root); writeFile(root + "/System/SOUNDS.v2", {1}); }
  const std::string mark = root + "/System/FACTORY.v1"; if (fs::exists(fs::u8path(mark), ec)) return; Rng r; static const char* DN[8] = {"KICK", "SNARE", "HAT", "OPENHAT", "CLAP", "RIM", "TOM", "SHAKER"}; std::vector<float> kit; std::vector<int> cues;
  for (int i = 0; i < 8; i++) { auto d = drum(i, r); wr(root + "/Samples/Factory/" + DN[i] + ".wav", d); cues.push_back((int)kit.size()); float pk = 1e-6f; for (float f : d) pk = std::max(pk, std::fabs(f)); for (float f : d) kit.push_back(f * .9f / pk); kit.resize(kit.size() + 2000, 0.f); } wr(root + "/Samples/Factory/KIT8.wav", kit, cues);
  { std::vector<float> l((size_t)(44100 * 60.0 / 120 * 4), 0.f); static const char* pt[3] = {"x.....x...x.....", "....x..o....x..o", "x.x.x.x.x.x.x.xx"}; static const int id[3] = {0, 1, 2}; for (int k = 0; k < 3; k++) { auto d = drum(id[k], r); for (int st = 0; st < 16; st++) if (pt[k][st] != '.') { size_t a = l.size() * st / 16; float g = (pt[k][st] == 'o' ? .25f : 1.f) * (k == 2 ? .35f : .8f); for (size_t i = 0; i < d.size() && a + i < l.size(); i++) l[a + i] += d[i] * g; } } std::vector<int> c; for (int i = 0; i < 16; i++) c.push_back((int)(l.size() * i / 16)); wr(root + "/Samples/Factory/BREAK120.wav", l, c); }
  auto sp = std::make_unique<Song>(); Song& s = *sp; makeSong(s); writeFile(root + "/Songs/DEMOS/FIRSTLIGHT.m8s", songToBytes(s)); for (int i = 0; i < 12; i++) writeFile(root + "/Instruments/Factory/" + getStr(s.inst(i) + 1, 12) + ".m8i", instToBytes(s, i));
  static const struct { const char* n; int m; } SC[] = {{"CHROMATIC", 0xFFF}, {"MAJOR", 0xAB5}, {"MINOR", 0x5AD}, {"HARMONIC MIN", 0x9AD}, {"MELODIC MIN", 0xAAD}, {"DORIAN", 0x6AD}, {"PHRYGIAN", 0x5AB}, {"LYDIAN", 0xAD5}, {"MIXOLYDIAN", 0x6B5}, {"LOCRIAN", 0x56B}, {"MAJOR PENTA", 0x295}, {"MINOR PENTA", 0x4A9}, {"BLUES", 0x4E9}, {"WHOLE TONE", 0x555}, {"DIMINISHED", 0xB6D}, {"HIRAJOSHI", 0x18D}, {"IN SEN", 0x4A3}, {"IWATO", 0x463}, {"HUNGARIAN MIN", 0x9CD}, {"DOUBLE HARM", 0x9B3}, {"PHRYGIAN DOM", 0x5B3}, {"SUPER LOCRIAN", 0x55B}, {"OCTAVES", 0x001}, {"FIFTHS", 0x081}, {"MINOR TRIAD", 0x089}, {"MAJOR TRIAD", 0x091}};
  for (auto& q : SC) { s.clearScale(1); u8* p = s.scale(1); p[0] = (u8)q.m; p[1] = (u8)(q.m >> 8); putStr(p + 26, 16, q.n, 0xFF); writeFile(root + "/Scales/Factory/" + q.n + ".m8n", scaleToBytes(s, 1)); }
  for (auto& t : THEMES) { Theme q; memcpy(q.c, t.c, 39); writeFile(root + std::string("/Themes/") + t.n + ".m8t", themeToBytes(q)); }
  writeFile(mark, {1});
}
