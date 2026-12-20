// Host tests for the engine. Usage: m8host <outdir> [examples folder of m8-file-parser]
#include "engine.h"
#include <chrono>
#include <cstdio>
#include <memory>
static int fails = 0;
int uiTest(const std::string& out), uiShots(const std::string& out), tutTest(const std::string& out, int mode);
#define CHECK(c, ...) do { if (!(c)) { fails++; printf("FAIL %s:%d ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

struct Stat { float rms, peak, dc; float hz; };
static Stat stat(const std::vector<float>& b, size_t from = 0) {
  double e = 0, d = 0; float p = 0; size_t n = 0; int zc = 0; float last = 0; size_t first = 0, lst = 0;
  for (size_t i = from * 2; i + 1 < b.size(); i += 2) { float x = b[i]; e += x * x; d += x; p = std::max(p, std::fabs(x)); if (last < 0 && x >= 0) { zc++; if (!first) first = n; lst = n; } last = x; n++; }
  return {(float)std::sqrt(e / n), p, (float)(d / n), zc > 1 ? (zc - 1) * SR / (lst - first) : 0};
}
static std::vector<float> run(Engine& e, float sec) { std::vector<float> o((size_t)(sec * SR) * 2); size_t n = o.size() / 2, i = 0; while (i < n) { int c = (int)std::min<size_t>(192, n - i); e.renderLocked(&o[i * 2], nullptr, c); i += c; } return o; }
static void save(const std::string& p, const std::vector<float>& d) { Sample s; s.ch = 2; s.rate = 48000; s.bits = 16; s.d = d; wavWrite(p, s); }
static void note(Song& s, int ph, int r, int n, int v, int i) { u8* p = s.phrase(ph, r); p[0] = (u8)n; p[1] = (u8)v; p[2] = (u8)i; }
static void fx(Song& s, int ph, int r, int c, int cmd, int v) { u8* p = s.phrase(ph, r); p[3 + c * 2] = (u8)cmd; p[4 + c * 2] = (u8)v; }

int main(int argc, char** argv) {
  setvbuf(stdout, nullptr, _IONBF, 0);
  std::string out = argc > 1 ? argv[1] : ".", ex = argc > 2 ? argv[2] : "";
  if (argc > 3) { wtInit(true); if (argv[3][0] == 't') { int b = 0; for (int m = argv[3][1] ? argv[3][1] - '0' : 0; m < (argv[3][1] ? argv[3][1] - '0' + 1 : 4); m++) b += tutTest(out, m); return b; } return argv[3][0] == 's' ? uiShots(out) : uiTest(out); }  // any third argument: UI tests only
  wtInit(true);
  auto S = std::make_unique<Song>(); auto E = std::make_unique<Engine>(*S); Song& s = *S; Engine& e = *E;

  // 1. every instrument type makes sound at the right pitch. C-4 must be 261.6Hz
  for (int type : {IT_WAV, IT_MACRO, IT_FM, IT_HYPER}) {
    s.clear(); initInstrument(s.inst(0), type); u8* p = s.inst(0);
    if (type == IT_WAV) { p[18] = 6; p[19] = 0xFF; } if (type == IT_FM) p[31] = p[33] = p[35] = 0; if (type == IT_MACRO) { p[18] = 5; p[19] = 0; p[20] = 0x80; } if (type == IT_HYPER) { p[I_CHORDS] = 1; p[27] = 0; p[29] = 0x80; }
    e.resetAll(); e.preview(0, 0, 36, 0x64); auto o = run(e, 1.f); Stat a = stat(o, 12000);
    printf("%-9s rms %.3f peak %.3f dc %+.3f hz %.1f\n", instDef(type).name, a.rms, a.peak, a.dc, a.hz); CHECK(a.rms > .02f, "silent"); CHECK(std::fabs(a.hz - 261.63f) < 4.f, "pitch %.1f", a.hz);
  }
  // 2. all macro shapes, wav shapes, fm algos, filters render finite audio
  int silent = 0;
  for (int sh = 0; sh < 48; sh++) { s.clear(); initInstrument(s.inst(0), IT_MACRO); s.inst(0)[18] = (u8)sh; e.resetAll(); e.preview(0, 0, 36, 0x7F); auto o = run(e, .5f); Stat a = stat(o); if (a.rms < .002f) { silent++; printf("quiet macro %s %.5f\n", MACRO_SHAPES[sh], a.rms); } CHECK(std::isfinite(a.rms) && a.peak <= 1.f, "macro %d", sh); }
  for (int sh = 0; sh < 70; sh++) { s.clear(); initInstrument(s.inst(0), IT_WAV); s.inst(0)[18] = (u8)sh; s.inst(0)[19] = 0xFF; s.inst(0)[22] = sh >= 9 ? 0x60 : 0; e.resetAll(); e.preview(0, 0, 36, 0x7F); auto o = run(e, .2f); Stat a = stat(o); if (a.rms < .01f) { silent++; printf("quiet wav %s %.5f\n", WAV_SHAPES[sh], a.rms); } }
  for (int al = 0; al < 12; al++) for (int w = 0; w < 77; w += 5) { s.clear(); initInstrument(s.inst(0), IT_FM); u8* p = s.inst(0); p[18] = (u8)al; for (int k = 0; k < 4; k++) { p[19 + k] = (u8)w; p[31 + k * 2] = 0x80; p[32 + k * 2] = 0x80; } e.resetAll(); e.preview(0, 0, 36, 0x7F); Stat a = stat(run(e, .1f)); CHECK(std::isfinite(a.rms), "fm %d %d", al, w); }
  for (int f = 0; f < 12; f++) for (int l = 0; l < 9; l++) { s.clear(); initInstrument(s.inst(0), IT_WAV); u8* p = s.inst(0); p[18] = 4; p[23] = (u8)f; p[24] = 0x80; p[25] = 0xFF; p[26] = 0xFF; p[27] = (u8)l; e.resetAll(); e.preview(0, 0, 36, 0x7F); Stat a = stat(run(e, .3f)); CHECK(std::isfinite(a.rms) && a.rms > (f == 5 ? .0005f : .005f), "filter %d lim %d rms %f", f, l, a.rms); }
  for (int h = 0; h < 12; h++) { s.clear(); initInstrument(s.inst(0), IT_HYPER); s.hyperShape[0] = (u8)h; e.resetAll(); e.preview(0, 0, 36, 0x7F); Stat a = stat(run(e, .3f)); CHECK(a.rms > .01f, "hyper %d %f", h, a.rms); }
  printf("quiet shapes: %d\n", silent);

  // 3. timing: 120bpm, 16 steps = 2s. offline song of 2 rows = 4s exactly
  s.clear(); initInstrument(s.inst(0), IT_WAV); for (int r = 0; r < 16; r += 4) note(s, 0, r, 36, 0x64, 0); s.chain(0, 0)[0] = 0; s.row(0)[0] = 0; s.row(1)[0] = 0;
  { e.resetAll(); e.offline = true; e.playSong(0, 0xFF, 1); size_t n = 0; float b[64]; while (e.playing() && n < 48000 * 10) { e.renderLocked(b, nullptr, 8); n += 8; } printf("2 rows: %.4fs\n", n / SR); CHECK(std::fabs(n / SR - 4.f) < .003f, "length %f", n / SR); e.offline = false; }
  // groove with a zero step: 8,8,8,0 keeps the bar length
  { u8* g = s.groove(0); g[0] = g[1] = g[2] = 8; g[3] = 0; e.resetAll(); e.offline = true; e.playSong(0, 0xFF, 0); size_t n = 0; float b[64]; while (e.playing() && n < 480000) { e.renderLocked(b, nullptr, 8); n += 8; } printf("triplet row: %.4fs\n", n / SR); CHECK(std::fabs(n / SR - 2.f) < .003f, "len %f", n / SR); e.offline = false; }
  // HOP00 on row C gives 12 steps
  { s.groove(0)[0] = s.groove(0)[1] = 6; s.groove(0)[2] = 0xFF; fx(s, 0, 12, 0, F_HOP, 0); e.resetAll(); e.offline = true; e.playSong(0, 0xFF, 0); size_t n = 0; float b[64]; while (e.playing() && n < 480000) { e.renderLocked(b, nullptr, 8); n += 8; } printf("hop row: %.4fs\n", n / SR); CHECK(std::fabs(n / SR - 1.5f) < .003f, "len %f", n / SR); e.offline = false; }
  // relative FX, REP and RTO on cutoff
  { s.clear(); initInstrument(s.inst(0), IT_WAV); s.inst(0)[24] = 0x10; note(s, 0, 0, 36, 0x64, 0); fx(s, 0, 1, 0, 0x89, 0x10); fx(s, 0, 2, 0, F_REP, 0x10); fx(s, 0, 4, 0, F_RTO, 0x40); s.chain(0, 0)[0] = 0; s.row(0)[0] = 0; e.resetAll(); e.playSong(0); run(e, 1.2f); printf("cutoff after REP/RTO: %02X\n", e.vc[0].ins[24]); CHECK(e.vc[0].ins[24] == 0x50, "cut %02X", e.vc[0].ins[24]); }
  // table arpeggio + KIL
  { s.clear(); initInstrument(s.inst(0), IT_WAV); s.table(0, 1)[0] = 12; s.table(0, 2)[2] = F_HOP; note(s, 0, 0, 36, 0x64, 0); fx(s, 0, 4, 0, F_KIL, 0); s.chain(0, 0)[0] = 0; s.row(0)[0] = 0; e.resetAll(); e.playSong(0); run(e, .03f); float n1 = e.vc[0].note; run(e, .02f); float n2 = e.vc[0].note; printf("table notes %.0f %.0f\n", n1, n2); CHECK(n1 != n2, "table not stepping"); run(e, .6f); CHECK(!e.vc[0].active, "KIL"); }
  // sampler: root pitch, reverse, loops, slices
  { auto sm = std::make_shared<Sample>(); sm->rate = 44100; sm->d.resize(44100); for (int i = 0; i < 44100; i++) sm->d[i] = .7f * SINT(i * 441.f / 44100.f); sm->cues = {0, 11025, 22050, 33075};
    for (int m = 0; m < 15; m++) { s.clear(); initInstrument(s.inst(0), IT_SAMPLER); s.inst(0)[18] = (u8)m; if (m >= 9) s.inst(0)[17] = m >= 12 ? 120 : 8; if (m >= 6 && m <= 8) { s.inst(0)[22] = 100; } e.resetAll(); e.smp[0] = sm; e.preview(0, 0, 36, 0x7F); auto o = run(e, .5f); Stat a = stat(o, 4000); printf("sampler %-8s rms %.3f hz %.1f\n", PLAY_MODES[m], a.rms, a.hz); CHECK(a.rms > .05f, "mode %d", m); }
    s.inst(0)[18] = 0; s.inst(0)[19] = 1; s.inst(0)[17] = 0x80; e.resetAll(); e.smp[0] = sm; e.preview(0, 0, 2, 0x7F); run(e, .1f); CHECK(e.vc[0].smp.pos > 22050 && e.vc[0].smp.pos < 33075, "slice pos %f", e.vc[0].smp.pos); run(e, .3f); CHECK(!e.vc[0].active, "slice end"); e.smp[0] = nullptr; }
  // wav round trip
  { Sample a; a.ch = 2; a.rate = 44100; a.bits = 24; a.d = {0.f, .5f, -.5f, .25f, .1f, -.1f}; a.cues = {0, 1}; a.loopStart = 0; a.loopEnd = 2; CHECK(wavWrite(out + "/rt.wav", a), "write"); Sample b; std::string er; CHECK(wavRead(out + "/rt.wav", b, er), "%s", er.c_str()); CHECK(b.d.size() == 6 && std::fabs(b.d[1] - .5f) < 1e-5f && b.cues.size() == 2 && b.loopEnd == 2, "wav rt"); }

  // 4. real song files round-trip byte for byte and play
  if (ex.empty()) printf("SKIP: real song files, no examples folder given\n");
  else for (const char* f : {"songs/EMPTY65.m8s", "songs/CommandMappingV4/CMDMAPPING_6_5.m8s", "songs/DGLTMX.m8s", "songs/Bundle/FDUB3.m8s", "songs/V6EMPTY.m8s", "songs/V4EMPTY.m8s", "songs/DEFAULT.m8s", "songs/TEST-FILE.m8s"}) {
    std::vector<u8> b; if (!readFile(ex + "/" + f, b)) { CHECK(false, "open %s", f); continue; }
    std::string er = songFromBytes(s, b); CHECK(er.empty(), "%s %s", f, er.c_str()); auto w = songToBytes(s); int diff = 0; if (b[11] == 6 && b[10] == 0x50) { for (size_t i = 142; i < b.size(); i++) if (b[i] != w[i] && !(i >= O_SCALE && i < O_EQ)) diff++; CHECK(diff == 0, "%s differs %d", f, diff); }
    int used = 0; for (int i = 0; i < 128; i++) used += s.inst(i)[0] != IT_NONE; int rows = 0; for (int r = 0; r < 256; r++) for (int t = 0; t < 8; t++) if (s.row(r)[t] != 0xFF) rows = r + 1;
    e.resetAll(); e.playSong(0); auto t0 = std::chrono::steady_clock::now(); auto o = run(e, 12.f); float ms = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - t0).count(); Stat a = stat(o);
    printf("%-48s v%d.%d '%s' %.1fbpm inst %d rows %d | rms %.3f peak %.3f cpu %.1f%%\n", f, b[11] & 15, b[10] >> 4, getStr(s.d + O_NAME, 12).c_str(), s.tempo(), used, rows, a.rms, a.peak, ms / 120.f); CHECK(std::isfinite(a.rms), "nan");
    std::string nm = f; for (auto& c : nm) if (c == '/') c = '_'; if (a.rms > .001f) save(out + "/" + nm + ".wav", o);
  }
  if (!ex.empty()) for (const char* f : {"instruments/FMDUBSTABEQ_4_1.m8i", "instruments/FMDUBSTAB_4_0.m8i"}) { std::vector<u8> b; readFile(ex + "/" + f, b); s.clear(); std::string er = instFromBytes(s, 0, b); CHECK(er.empty(), "%s", er.c_str()); e.resetAll(); e.preview(0, 0, 36, 0x64); Stat a = stat(run(e, .5f)); printf("%s '%s' type %s eq %02X rms %.3f\n", f, getStr(s.inst(0) + 1, 12).c_str(), instDef(s.inst(0)[0]).name, s.inst(0)[I_EQ], a.rms); CHECK(a.rms > .005f, "inst silent"); }

  // 5. a dense stress song with every effect on, 8 tracks
  s.clear(); Rng r; int types[8] = {IT_WAV, IT_MACRO, IT_FM, IT_HYPER, IT_WAV, IT_MACRO, IT_FM, IT_HYPER};
  for (int t = 0; t < 8; t++) { initInstrument(s.inst(t), types[t]); u8* q = s.inst(t) + instDef(types[t]).tail; q[0] = (u8)(1 + t % 7); q[1] = 0xA0; q[2] = 0x60; q[7] = q[8] = q[9] = 0x80; s.inst(t)[I_MOD] = 1; s.inst(t)[I_MOD + 4] = 0x20; s.inst(t)[18] = types[t] == IT_MACRO ? 14 + t : 0; for (int k = 0; k < 16; k++) if (r.uni() < .6f) { note(s, t, k, 24 + r.range(30), 0x50, t); fx(s, t, k, 0, r.range(F_COUNT), r.range(256)); if (s.phrase(t, k)[3] == F_HOP || s.phrase(t, k)[3] == F_TPO || s.phrase(t, k)[3] == F_VMV || s.phrase(t, k)[3] == F_TSP) s.phrase(t, k)[3] = 0xFF; fx(s, t, k, 1, 0x80 + r.range(40), r.range(256)); } s.chain(t, 0)[0] = (u8)t; s.row(0)[t] = (u8)t; }
  s.mix()[MX_OTT] = 0x40; s.mix()[MX_LIM] = 0x40; s.fx()[FX_RH] = 0x60; e.resetAll(); e.playSong(0); auto t0 = std::chrono::steady_clock::now(); auto o = run(e, 20.f); float ms = std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - t0).count(); Stat a = stat(o); printf("stress rms %.3f peak %.3f cpu %.1f%% of one core\n", a.rms, a.peak, ms / 200.f); CHECK(std::isfinite(a.rms) && a.rms > .01f, "stress"); save(out + "/stress.wav", o);
  fails += uiTest(out);
  printf(fails ? "%d FAILED\n" : "ALL PASSED\n", fails); return fails != 0;
}
