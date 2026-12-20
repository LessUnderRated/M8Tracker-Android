#include "engine.h"
#include <chrono>
#if defined(__aarch64__)
struct FlushDenormals { uint64_t o; FlushDenormals() { asm volatile("mrs %0, fpcr" : "=r"(o)); asm volatile("msr fpcr, %0" : : "r"(o | (1ull << 24))); } ~FlushDenormals() { asm volatile("msr fpcr, %0" : : "r"(o)); } };
#elif defined(__x86_64__) || defined(_M_X64)
#include <xmmintrin.h>
struct FlushDenormals { unsigned o; FlushDenormals() { o = _mm_getcsr(); _mm_setcsr(o | 0x8040); } ~FlushDenormals() { _mm_setcsr(o); } };
#else
struct FlushDenormals { FlushDenormals() {} };
#endif

static const int TABLE_HZ = 240;  // samples between TIC:FF rows = 200Hz at 48k

Engine::Engine(Song& song) : s(song) { resetAll(); }

void Engine::resetAll() {
  for (int t = 0; t < 8; t++) {
    Track& k = tr[t]; k = Track(); k.rng.s = 0x1234567u + t * 7919u; memset(k.seen, 0, sizeof k.seen); memset(k.pend, 0xFF, 9);
    Voice& v = vc[t]; v.type = IT_NONE; v.inst = -1; v.active = false; memset(v.ins, 0, INST_SIZE); v.smp.s = nullptr; v.smp.on = false; v.lastL = v.lastR = v.resL = v.resR = 0;
    for (int& c : v.ccSent) c = -1;
    trkGain[t] = 0;
  }
  anyOn = false; reloadLive();
}
void Engine::reloadLive() { memcpy(lm, s.mix(), MX_SIZE); memcpy(lf, s.fx(), FX_SIZE); bpm = s.tempo(); songTsp = (int8_t)s.d[O_TRANSPOSE]; freeze = false; mixEq = EQ_MIX; globalScale = s.defScale & 15; globalKey = s.d[O_KEY] % 12; }
void Engine::poke(int inst, int off) { for (auto& v : vc) if (v.inst == inst && v.type == s.inst(inst)[0]) v.ins[off] = s.inst(inst)[off]; }

// ------------------------------------------------------------------ samples
std::shared_ptr<Sample> Engine::loadSample(const std::string& rel, std::string& err) {
  auto it = cache.find(rel); if (it != cache.end()) return it->second;
  auto p = std::make_shared<Sample>(); std::string full = rel.empty() || rel[0] != '/' ? root + "/" + rel : root + rel;
  if (!wavRead(full, *p, err)) return nullptr;
  p->path = rel; cache[rel] = p; return p;
}
int Engine::bindSamples() {
  int bad = 0; std::map<std::string, std::shared_ptr<Sample>> keep;
  for (int i = 0; i < N_INST; i++) {
    u8* p = s.inst(i); std::shared_ptr<Sample> sp;
    if (p[0] == IT_SAMPLER) { std::string path = getStr(p + I_PATH, 128); if (!path.empty()) { std::string e; sp = loadSample(path, e); if (!sp) bad++; else keep[path] = sp; } }
    if (smp[i] != sp) { for (auto& v : vc) if (v.inst == i) { v.smp.on = false; v.smp.s = nullptr; } smp[i] = sp; }
  }
  cache.swap(keep); return bad;
}
void Engine::previewSample(std::shared_ptr<Sample> p) { pv = p; pvPos = 0; pvOn = p != nullptr; }

// ---------------------------------------------------------------- transport
void Engine::checkOn() { bool a = false; for (auto& k : tr) a |= k.on; if (anyOn && !a) finished = true; anyOn = a; }
void Engine::startTrack(int t) {
  Track& k = tr[t]; k.on = true; k.first = true; k.left = 0; k.gpos = 0; k.groove = s.defGroove & 31; k.passes = 0; k.rowsPlayed = 0; k.queue = -1; k.queueStop = false; k.early = false; k.earlyAt = -1; k.remix = -1; k.sng = 0;
  k.pendT = k.kil = k.off = k.retT = -1; k.scale = -1; k.tab = TableRun(); k.aux = TableRun(); k.lastInst = -1; for (auto& l : k.lane) l = FxLane(); memset(k.seen, 0, sizeof k.seen);
  k.rng.s = 0x1234567u + t * 7919u;
}
void Engine::joinTracks(int ref) {
  const Track& r = tr[ref]; if (r.mode != PM_SONG || live) return;
  for (int t = 0; t < 8; t++) {
    if (tr[t].on || s.row(r.songRow)[t] >= N_CHAIN) continue; startTrack(t); Track& k = tr[t]; k.mode = PM_SONG; k.startRow = r.startRow; if (!enterSongRow(t, r.songRow)) { k.on = false; continue; }
    const u8* c = s.chain(k.chain, r.chainRow); if (c[0] != 0xFF) { k.chainRow = r.chainRow; k.tsp = (int8_t)c[1]; setPhrase(t, c[0]); } }
}
void Engine::playSong(int row, int mask, int last, int repeat) {
  stop(); reloadLive(); finished = false; endRow = last; repeats = repeat; playSeconds = 0; subCount = 0; subLeft = 0;
  for (int t = 0; t < 8; t++) if ((mask >> t) & 1) { startTrack(t); tr[t].mode = PM_SONG; tr[t].startRow = row; if (!enterSongRow(t, row)) tr[t].on = false; }
  anyOn = true; checkOn();
  if (anyOn && (s.midi()[MS_TROUT])) sendMidi(0, 0xFA, 0, 0, 1);
}
void Engine::playChain(int t, int c, int row) {
  stop(); reloadLive(); finished = false; endRow = -1; subCount = 0; subLeft = 0; playSeconds = 0; startTrack(t); Track& k = tr[t]; k.mode = PM_CHAIN; k.chain = c; k.chainRow = row;
  if (c >= N_CHAIN || s.chain(c, row)[0] == 0xFF) { k.chainRow = 0; if (c >= N_CHAIN || s.chain(c, 0)[0] == 0xFF) { k.on = false; return; } }
  setPhrase(t, s.chain(c, k.chainRow)[0]); k.tsp = (int8_t)s.chain(c, k.chainRow)[1]; anyOn = true;
}
void Engine::playPhrase(int t, int p, int tsp) {
  stop(); reloadLive(); finished = false; endRow = -1; subCount = 0; subLeft = 0; playSeconds = 0; startTrack(t); Track& k = tr[t]; k.mode = PM_PHRASE; setPhrase(t, p); k.tsp = tsp; anyOn = true;
}
void Engine::cue(int t, int row) {
  Track& k = tr[t]; if (s.row(row)[t] == 0xFF) return;
  if (k.on && k.mode == PM_SONG) { k.queue = row; k.queueStop = false; return; }
  // not playing: line up with a running track if there is one
  int ref = -1; for (int i = 0; i < 8; i++) if (tr[i].on) ref = i;
  if (ref < 0) { reloadLive(); subCount = 0; subLeft = 0; playSeconds = 0; finished = false; endRow = -1; }
  startTrack(t); k.mode = PM_SONG; k.startRow = row; if (!enterSongRow(t, row)) { k.on = false; return; }
  if (ref >= 0) { int c = std::max(0, tr[ref].left); int step = 6 * SUBS; c += std::max(0, 15 - tr[ref].phRow) * step; k.left = c; }
  anyOn = true;
}
void Engine::cueStop(int t) { if (!tr[t].on) return; if (tr[t].queue >= 0) tr[t].queue = -1; else tr[t].queueStop = true; }
void Engine::stopTrack(int t) { Track& k = tr[t]; k.on = false; k.queue = -1; k.queueStop = false; k.pendT = k.retT = k.kil = k.off = -1; }
void Engine::stop() {
  bool was = anyOn;
  for (int t = 0; t < 8; t++) { stopTrack(t); kill(t); tr[t].tab.tbl = tr[t].aux.tbl = -1; tr[t].midiNote = -1; }
  anyOn = false;
  if (was && s.midi()[MS_TROUT]) sendMidi(0, 0xFC, 0, 0, 1);
  if (was) { float b = s.tempo(); bpm = b; memcpy(lm, s.mix(), MX_SIZE); memcpy(lf, s.fx(), FX_SIZE); freeze = false; }
}
void Engine::preview(int t, int inst, int note, int vel) { if (inst < 0 || inst >= N_INST) return; trigger(t, note, vel, inst, true); }
void Engine::previewOff(int t) { release(t); }
int Engine::shownNote(int t) const {
  const Voice& v = vc[t]; if (!v.active) return -1;
  if (v.type != IT_MIDI && v.peak < .0015f && v.age > 40) return -1;
  int n = (int)std::lround(v.note) - 24; return n < 0 ? 0 : n > 127 ? 127 : n;
}

// ---------------------------------------------------------------- sequencer
void Engine::setPhrase(int t, int p) { Track& k = tr[t]; k.phrase = p; k.phRow = 0; if (p < N_PHRASE) k.seen[p]++; }
bool Engine::enterSongRow(int t, int row) {
  Track& k = tr[t]; if (row < 0 || row > 255) return false;
  int c = s.row(row)[t]; if (c >= N_CHAIN || s.chain(c, 0)[0] == 0xFF) return false;
  k.songRow = row; k.chain = c; k.chainRow = 0; k.tsp = (int8_t)s.chain(c, 0)[1]; setPhrase(t, s.chain(c, 0)[0]); return true;
}
// moves to the following phrase. false = track has ended
bool Engine::nextPhrase(int t) {
  Track& k = tr[t];
  if (k.mode == PM_PHRASE) { setPhrase(t, k.phrase); return true; }
  auto take = [&]() {  // live cue
    if (k.queueStop) { k.queueStop = false; return -1; }
    if (k.queue >= 0) { int q = k.queue; k.queue = -1; k.startRow = q; return enterSongRow(t, q) ? 1 : -1; }
    return 0;
  };
  if (s.d[O_QUANT] >= 1) { int r = take(); if (r) return r > 0; }
  int nr = k.chainRow + 1;
  if (nr < 16 && s.chain(k.chain, nr)[0] != 0xFF) { k.chainRow = nr; k.tsp = (int8_t)s.chain(k.chain, nr)[1]; setPhrase(t, s.chain(k.chain, nr)[0]); return true; }
  if (k.mode == PM_CHAIN) { if (s.chain(k.chain, 0)[0] == 0xFF) return false; k.chainRow = 0; k.tsp = (int8_t)s.chain(k.chain, 0)[1]; setPhrase(t, s.chain(k.chain, 0)[0]); return true; }
  int r = take(); if (r) return r > 0;
  int row = k.songRow + 1;
  if (endRow >= 0 && row > endRow) { if (k.passes++ < repeats) return enterSongRow(t, k.startRow); return false; }
  if (enterSongRow(t, row)) return true;
  if (offline) { if (k.passes++ < repeats) return enterSongRow(t, k.startRow); return false; }
  row = k.songRow; while (row > 0 && s.row(row - 1)[t] != 0xFF) row--;  // loop to the top of this block of chains
  return enterSongRow(t, row);
}
void Engine::resolveRow(int t, const u8* src, u8* o) {
  memcpy(o, src, 9); Track& k = tr[t]; int seen = k.phrase < 255 ? std::max(0, k.seen[k.phrase] - 1) : 0;
  auto blk = [&](int from, int to) { for (int i = from; i < to; i++) { if (i < 3) o[i] = 0xFF; else { o[3 + (i - 3) * 2] = 0xFF; } } };  // cells: 0 N,1 V,2 I,3-5 FX
  for (int c = 2; c >= 0; c--) {
    u8 cmd = o[3 + c * 2], v = o[4 + c * 2]; int hi = v >> 4, lo = v & 15;
    if (cmd == F_CHA) { if (k.rng.range(15) >= hi) blk(0, 3 + c); if (k.rng.range(15) >= lo) blk(4 + c, 6); }
    else if (cmd == F_NTH) { if (seen % (hi + 1) != hi % (hi + 1) && hi) blk(0, 3 + c); if (seen % (lo + 1) != lo && lo) blk(4 + c, 6); }
    else if (cmd == F_RNL) {
      if (c > 0) { if (o[1 + c * 2] != 0xFF) { int a = o[2 + c * 2]; o[2 + c * 2] = (u8)(a + (k.rng.range(hi + 1) << 4) + k.rng.range(lo + 1)); } }
      else { if (o[2] < N_INST && hi) o[2] = (u8)std::min(127, o[2] + k.rng.range(hi + 1)); if (o[0] < 0x80 && lo) o[0] = (u8)std::min(127, o[0] + k.rng.range(lo + 1)); }
      o[3 + c * 2] = 0xFE;
    }
  }
}
static int findFx(const u8* r, u8 c) { for (int i = 0; i < 3; i++) if (r[3 + i * 2] == c) return i; return -1; }

void Engine::nextRow(int t) {
  Track& k = tr[t]; bool wasEarly = k.early; k.early = false;
  for (int guard = 0; guard < 600; guard++) {
    if (!k.first) {
      k.phRow++; k.gpos++;
      if (k.sng) { int r = k.songRow + k.sng; k.sng = 0; if (k.mode == PM_SONG && r >= 0 && r < 256 && s.row(r)[t] != 0xFF && enterSongRow(t, r)) k.gpos = 0; }
      else if (k.phRow > 15) { if (!nextPhrase(t)) { stopTrack(t); release(t); checkOn(); return; } k.gpos = 0; if (joinIdle) joinTracks(t); }
      else if (s.d[O_QUANT] >= 2 && (k.queue >= 0 || k.queueStop)) { static const int q[5] = {16, 16, 8, 4, 1}; if (k.phRow % q[std::min<int>(4, s.d[O_QUANT])] == 0) { if (!nextPhrase(t)) { stopTrack(t); release(t); checkOn(); return; } k.gpos = 0; } }
    }
    k.first = false;
    if (k.remix >= 0) { k.phRow = k.remix; k.remix = -1; }
    const u8* g = s.groove(k.groove & 31); if (k.gpos > 15 || g[k.gpos] == 0xFF) k.gpos = 0;
    int tk = g[k.gpos]; if (tk == 0xFF) tk = 6;
    if (tk == 0) { int nz = 0; for (int i = 0; i < 16 && g[i] != 0xFF; i++) nz |= g[i]; if (!nz) tk = 6; else continue; }
    const u8* src = s.phrase(k.phrase, k.phRow); u8 row[9];
    if (!wasEarly) resolveRow(t, src, row); else { memcpy(row, src, 9); }
    int h = findFx(row, F_HOP);
    if (h >= 0 && !wasEarly) {
      u8 v = row[4 + h * 2];
      if (v == 0xFF) { stopTrack(t); release(t); checkOn(); return; }
      if (!nextPhrase(t)) { stopTrack(t); release(t); checkOn(); return; }
      k.phRow = v & 15; k.gpos = 0; k.first = true; continue;
    }
    k.left = tk * SUBS * 24 / s.groovePPQ(k.groove & 31); if (k.left < 1) k.left = 1;
    k.rowsPlayed++;
    if (!wasEarly) {
      int d = findFx(row, F_DEL), m = findFx(row, F_MTT);
      int sub = d >= 0 ? row[4 + d * 2] * SUBS : 0; if (m >= 0 && row[4 + m * 2] < 0x80) sub += row[4 + m * 2];
      playRow(t, row, sub);
    }
    k.earlyAt = -1;  // negative micro timing on the following row
    if (k.phRow < 15) { const u8* nx = s.phrase(k.phrase, k.phRow + 1); int m = findFx(nx, F_MTT); if (m >= 0 && nx[4 + m * 2] >= 0x80) k.earlyAt = std::min(k.left - 1, 256 - nx[4 + m * 2]); }
    return;
  }
  stopTrack(t); checkOn();
}
void Engine::playRow(int t, const u8* r, int sub) {
  Track& k = tr[t];
  if (sub > 0) { memcpy(k.pend, r, 9); k.pendT = sub; } else execRow(t, r);
}
void Engine::execRow(int t, const u8* r) {
  Track& k = tr[t]; Voice& v = vc[t];
  int note = r[0], vel = r[1], inst = r[2];
  for (int c = 0; c < 3; c++) if (r[3 + c * 2] == F_INS) inst = r[4 + c * 2] & 127;
  if (note != 0xFF || inst != 0xFF) k.retT = -1;
  if (note >= 0x80 && note != 0xFF) release(t);
  else if (inst < N_INST) {
    if (note != 0xFF) k.lastNote = note;
    if (vel != 0xFF) k.lastVel = vel; else if (note != 0xFF) k.lastVel = k.lastVel;
    k.lastInst = inst; k.kil = k.off = -1; trigger(t, k.lastNote, k.lastVel, inst, true);
  } else if (note != 0xFF) {
    k.lastNote = note; if (vel != 0xFF) { k.lastVel = vel; v.vel = vel; }
    if (v.active && !v.released) { v.rawNote = note; if (v.type == IT_MIDI || v.type == IT_EXT) { extOff(t); extOn(t); } }
  } else if (vel != 0xFF) { k.lastVel = vel; v.vel = vel; }
  for (int c = 2; c >= 0; c--) laneExec(t, k.lane[c], r[3 + c * 2], r[4 + c * 2], 0, c);
}

static bool relative(u8 c, const Voice& v) {
  if (c < 0x80) return false;
  int i = c - 0x80;
  if (i >= 18 && i < 38) { int k = (i - 18) % 5, ty = v.ins[I_MOD + (i - 18) / 5 * 6] >> 4; return k != 4 && !(ty == 3 && (k == 1 || k == 2)) && !(ty == 5 && k == 1); }
  if (v.type > 6) return false;
  std::string n = fxName(c, v.ins);  // short strings, no allocation
  return !(i == 3 && v.type != IT_MIDI && v.type != IT_EXT) && n != "FIL" && n != "FLT" && n != "LIM" && n != "SNC" && n != "ERR" && n != "SLI" && n != "TRG" && n != "MPG" && n != "MPB" && n != "ADD" && n != "CHD";
}
void Engine::laneRepeat(int t, FxLane& l, int where, int col) {
  if (!l.rep || l.cmd == 0xFF) return;
  bool rel = relative(l.cmd, vc[t]) || (l.cmd == F_TPO && where);
  int nv = l.val + l.step;
  if (l.to >= 0) { int to = rel && l.val < 128 && l.step < 0 && l.to > 127 ? l.to - 256 : l.to; if ((l.step > 0 && nv >= to) || (l.step < 0 && nv <= to)) { nv = to; } }
  if (rel) { int d = nv - l.val; l.val = nv; if (d || l.step == 0) doFx(t, l.cmd, (u8)d, where, col); }
  else { l.val = std::max(0, std::min(255, nv)); doFx(t, l.cmd, l.val, where, col); }
}
void Engine::laneExec(int t, FxLane& l, u8 c, u8 v, int where, int col) {
  switch (c) {
    case 0xFF: laneRepeat(t, l, where, col); return;
    case 0xFE: case F_CHA: case F_NTH: case F_RNL: case F_MTT: case F_INS: if (c == F_INS && where) break; return;
    case F_DEL: if (where) { TableRun& tb = where == 1 ? tr[t].tab : tr[t].aux; for (int& x : tb.cnt) x -= v; } return;
    case F_HOP: return;
    case F_REP: l.rep = v != 0; l.step = (int8_t)v; l.to = -1; laneRepeat(t, l, where, col); return;
    case F_RTO: l.to = v; laneRepeat(t, l, where, col); return;
    case F_RND: if (l.cmd != 0xFF) doFx(t, l.cmd, (l.val + (tr[t].rng.range((v >> 4) + 1) << 4) + tr[t].rng.range((v & 15) + 1)) & 255, where, col); return;
  }
  l.cmd = c; l.val = v; l.rep = false; l.to = -1; doFx(t, c, v, where, col);
}

void Engine::doFx(int t, u8 c, int v, int where, int col) {
  Track& k = tr[t]; Voice& o = vc[t]; int hi = v >> 4, lo = v & 15;
  if (c < F_COUNT) {
    if (c >= F_VT1 && c <= F_VT8) { lm[MX_TRK + c - F_VT1] = (u8)v; return; }
    switch (c) {
      case F_ARP: o.arp[0] = hi; o.arp[1] = lo; o.arpOn = v != 0; o.arpStep = 0; o.arpCnt = 0; if (!v) o.arpSemi = 0; break;
      case F_ARC: o.arpCfg = v; break;
      case F_GRV: if (!where || k.on) { k.groove = v & 31; k.gpos = k.gpos & 15; } break;
      case F_GGR: for (auto& q : tr) q.groove = v & 31; break;
      case F_KIL: if (v == 0) kill(t); else k.kil = v * SUBS; break;
      case F_OFF: if (v == 0) release(t); else k.off = v * SUBS; break;
      case F_RET: k.retV = hi < 8 ? -hi : hi - 7; if (lo) { k.retOnce = false; k.retP = lo * SUBS; k.retT = k.retP; } else if (hi) { k.retOnce = true; k.retV = 0; k.retP = hi * SUBS; k.retT = k.retP; } else { k.retT = -1; retrig(t); } break;
      case F_PSL: o.slideLen = (float)v; o.slideFrom = o.note; o.slideT = 0; break;
      case F_PBN: o.bendRate = (int8_t)v / 64.f; break;
      case F_PVB: o.vibS = .012f + hi * .018f; o.vibD = lo * .07f; if (!v) o.vibD = 0; break;
      case F_PVX: o.vibS = .05f + hi * .09f; o.vibD = lo * .8f; if (!v) o.vibD = 0; break;
      case F_SCA: k.key = hi % 12; k.scale = lo; break;
      case F_SCG: globalKey = hi % 12; globalScale = lo; for (auto& q : tr) q.scale = -1; break;
      case F_SED: k.rng.s = 0x9E3779B9u * (v + 1) | 1; break;
      case F_SNG: if (!where) k.sng = (int8_t)v; break;
      case F_TBL: startTable(t, k.tab, v, 1, o.type <= 6 ? o.ins[I_TIC] : 1); break;
      case F_TBX: if (v) startTable(t, k.aux, v, 2, 1); else k.aux.tbl = -1; break;
      case F_THO: { TableRun& tb = where == 2 ? k.aux : k.tab; for (int i = 0; i < 3; i++) { tb.pos[i] = lo; tb.cnt[i] = 0; tb.hop[i] = 0; } if (!where) tableCols(t, tb, 1, 7); break; }
      case F_TIC: { TableRun& tb = where == 2 ? k.aux : k.tab; if (where) tb.tic[col] = v; else for (int& x : tb.tic) x = v; break; }
      case F_TPO: if (where) bpm = clampf(bpm + (int8_t)v, 10, 999); else if (v >= 10) bpm = (float)v; break;
      case F_TSP: songTsp = (int8_t)v; break;
      case F_RMX: for (int i = 1; i <= hi && t - i >= 0; i++) { Track& q = tr[t - i]; if (q.on) { q.remix = lo; if (q.left <= 0) continue; q.remix = -1; q.phRow = lo - 1; } } break;
      case F_INS: if (where) { int n = v & 127; if (o.active) trigger(t, o.rawNote, o.vel, n, false); } break;
      case F_NXT: if (t < 7) trigger(t + 1, o.active ? o.rawNote : k.lastNote, o.vel, v & 127, true); break;
      case F_VMV: lm[MX_VOL] = (u8)v; break;
      case F_XMM: lf[FX_XMM] = (u8)v; break; case F_XMF: lf[FX_XMF] = (u8)v; break; case F_XMW: lf[FX_XMW] = (u8)v; break; case F_XMR: lf[FX_XMR] = (u8)v; break; case F_XMT: lf[FX_MFXT] = (u8)(v & 3); break;
      case F_XDT: lf[FX_DTL] = (u8)(hi << 4); lf[FX_DTR] = (u8)(lo << 4); break; case F_XDF: lf[FX_DFB] = (u8)v; break; case F_XDW: lf[FX_DW] = (u8)v; break; case F_XDR: lf[FX_DR] = (u8)v; break;
      case F_XRS: lf[FX_RS] = (u8)v; break; case F_XRD: lf[FX_RD] = (u8)v; break; case F_XRM: lf[FX_RM] = (u8)v; break; case F_XRF: lf[FX_RF] = (u8)v; break; case F_XRW: lf[FX_RW] = (u8)v; break; case F_XRH: lf[FX_RH] = (u8)v; break; case F_XRZ: freeze = v > 0; break;
      case F_VMX: lm[MX_MFX] = (u8)v; break; case F_VDE: lm[MX_DEL] = (u8)v; break; case F_VRE: lm[MX_REV] = (u8)v; break;
      case F_DJC: lm[MX_DJF] = (u8)v; break; case F_DJR: lm[MX_DJR] = (u8)v; break; case F_DJT: lm[MX_DJT] = (u8)(v % 3); break;
      case F_VIN: lm[MX_IN1] = (u8)v; break; case F_IMX: lm[MX_I1M] = (u8)v; break; case F_IDE: lm[MX_I1D] = (u8)v; break; case F_IRE: lm[MX_I1R] = (u8)v; break;
      case F_VI2: lm[MX_IN2] = (u8)v; break; case F_IM2: lm[MX_I2M] = (u8)v; break; case F_ID2: lm[MX_I2D] = (u8)v; break; case F_IR2: lm[MX_I2R] = (u8)v; break; case F_USB: lm[MX_USB] = (u8)v; break;
      case F_OTT: lm[MX_OTT] = (u8)v; break; case F_OTC: lf[FX_OTC] = (u8)v; break; case F_OTI: lf[FX_OTI] = (u8)v; break;
      case F_EQM: mixEq = v < 128 ? v : EQ_MIX; break; case F_EQI: o.eqOver = v < 128 ? v : -1; break;
    }
    return;
  }
  if (c < 0x80 || o.type > 6) return;
  const InstDef& d = instDef(o.type); int i = c - 0x80;
  if (i >= 18 && i < 38) {
    int m = (i - 18) / 5, q = (i - 18) % 5; u8* b = o.ins + I_MOD + m * 6; int ty = b[0] >> 4;
    if (q == 4) { if (v || ty == 3) modTrig(o, m, ty == 3 ? v / 256.f : 0.f); return; }
    u8& x = b[1 + q]; bool ab = (ty == 3 && (q == 1 || q == 2)) || (ty == 5 && q == 1);
    x = ab ? (u8)v : (u8)std::max(0, std::min(255, x + (int8_t)v));
    if (ty == 0 && q == 3 && o.mod[m].stage < 3) { ModState& ms = o.mod[m]; if (b[2] == 0 && b[3] == 0) { ms.stage = 2; ms.t = 0; } }  // DEx releases a held envelope
    return;
  }
  int idx = i >= 38 ? i - 20 : i; if (idx >= 20) return;
  const char* n = d.cmd[idx]; auto is = [&](const char* a) { return !strcmp(n, a); };
  if (o.type == IT_MIDI || (o.type == IT_EXT && idx < 8) || (o.type == IT_EXT && idx >= 18)) {
    if (is("VOL")) { o.ins[15 + (o.type == IT_MIDI ? 5 : 0)] += 0; o.vel = std::max(0, std::min(127, o.vel + (int8_t)v)); return; }
    if (is("PIT")) { if (o.active) { extOff(t); o.rawNote = std::max(0, std::min(127, o.rawNote + (int8_t)v)); extOn(t); } return; }
    if (is("MPG")) { sendMidi(o.midiPort, 0xC0 | o.midiCh, v & 127, 0, 2); return; }
    if (is("MPB")) { int b = 8192 + (int8_t)v * 64; sendMidi(o.midiPort, 0xE0 | o.midiCh, b & 127, (b >> 7) & 127, 3); return; }
    if (is("ADD") || is("CHD")) {
      int add[2] = {is("ADD") ? v & 127 : hi, is("ADD") ? -1 : lo};
      for (int q = 0; q < 2; q++) if (add[q] > 0) { int nn = std::min(127, (int)std::lround(quant(t, o.rawNote + add[q], o.ins[I_TRANSP] & 1))); for (int z = 1; z < 4; z++) if (o.midiNote[z] == 255) { o.midiNote[z] = (u8)nn; sendMidi(o.midiPort, 0x90 | o.midiCh, nn, o.vel & 127, 3); break; } }
      return;
    }
    if (n[0] == 'C' && n[1] == 'C') { u8& x = o.ins[d.cmdOff[idx]]; int cur = x == 0xFF ? 0 : x; x = (u8)std::max(0, std::min(127, cur + (int8_t)v)); extCC(t, n[2] - 'A', x); return; }
  }
  if (is("SNC")) { if (o.type == IT_WAV) o.wav.ph = v; else if (o.type == IT_FM) for (auto& p : o.fm.ph) p = v / 256.f; else if (o.type == IT_HYPER) o.hyp.sync(v / 256.f); return; }
  if (is("TRG")) { if (v) o.mac.trigger(); return; }
  if (is("ERR")) { o.err = (u8)v; float e = v / 255.f; o.errP = rng.bi() * e * e * 12.f; for (auto& q : o.errV) q = rng.bi() * e * 90.f; return; }
  if (is("SLI")) { o.sliceFx = v & 127; sampleTrig(t, false); return; }
  if (is("CRD")) { o.chord = v & 15; return; }
  int off = d.cmdOff[idx]; if (off < 0) return;
  if (idx == 3 && o.type != IT_EXT) { o.ins[off] = (u8)v; if (o.type == IT_SAMPLER) sampleTrig(t, true); return; }
  if (is("FIL") || is("FLT") || is("LIM")) { o.ins[off] = (u8)v; return; }
  if (off == I_VOL || off == I_PIT) { o.ins[off] = (u8)(o.ins[off] + v); return; }
  o.ins[off] = (u8)std::max(0, std::min(255, o.ins[off] + (int8_t)v));
  if (is("STA") && o.type == IT_SAMPLER) sampleTrig(t, false);
}

// ------------------------------------------------------------------- tables
void Engine::startTable(int t, TableRun& tb, int tbl, int where, int tic) {
  bool same = tb.tbl == tbl; int keep[3] = {tb.pos[0], tb.pos[1], tb.pos[2]}; bool was = same && tic == 0;
  if (!was) tb = TableRun();
  tb.tbl = tbl;
  for (int c = 0; c < 3; c++) { tb.tic[c] = tic; const u8* e = s.table(tbl, 15); if (e[2 + c * 2] == F_TIC) tb.tic[c] = e[3 + c * 2]; }
  tb.fresh = true;
  for (int c = 0; c < 3; c++) {
    int tc = tb.tic[c], r = vc[t].rawNote;
    if (tc == 0xFC) tb.pos[c] = std::min(15, r / 12); else if (tc == 0xFD) tb.pos[c] = std::min(15, vc[t].vel >> 3); else if (tc == 0xFE) tb.pos[c] = r % 12;
    else if (was) tb.pos[c] = keep[c];
  }
  if (was) advanceTable(t, tb, where, 7); else tableCols(t, tb, where, 7);
}
// executes the current row for the columns in mask, right to left
void Engine::tableCols(int t, TableRun& tb, int where, int mask) {
  if (tb.tbl < 0) return; int tbl = tb.tbl; int block = -1;
  for (int c = 2; c >= 0; c--) {
    if (!((mask >> c) & 1)) continue;
    const u8* r = s.table(tbl, tb.pos[c]); if (block >= 0 && tb.pos[c] == block) continue;
    u8 cmd = r[2 + c * 2], v = r[3 + c * 2];
    if (cmd == F_CHA) { if (tr[t].rng.range(255) >= v) block = tb.pos[c]; continue; }
    if (cmd == F_NTH) { int hi = v >> 4, lo = v & 15; if ((tb.loops[c] + lo) % (hi + 1) != hi) block = tb.pos[c]; continue; }
    laneExec(t, tb.lane[c], cmd, v, where, c);
    if (tb.tbl != tbl) return;  // a TBL command replaced this table
  }
  if ((mask & 1) && block != tb.pos[0]) { const u8* r = s.table(tbl, tb.pos[0]); tb.tsp = (int8_t)r[0]; tb.vel = r[1] == 0xFF ? 255 : r[1]; }
}
void Engine::advanceTable(int t, TableRun& tb, int where, int mask) {
  for (int c = 0; c < 3; c++) {
    if (!((mask >> c) & 1)) continue;
    if (tb.fresh && tb.tic[c] == 0 && where && tb.loops[c] == 0 && tb.pos[c] == 0 && tb.cnt[c] == -999) { tb.cnt[c] = 0; continue; }
    int p = tb.pos[c] + 1; if (p > 15) { p = 0; tb.loops[c]++; }
    for (int g = 0; g < 8; g++) {  // hops take no time
      const u8* r = s.table(tb.tbl, p); if (r[2 + c * 2] != F_HOP) break;
      int hi = r[3 + c * 2] >> 4, lo = r[3 + c * 2] & 15;
      if (hi && tb.hop[c] >= hi) { tb.hop[c] = 0; p = p + 1; if (p > 15) { p = 0; tb.loops[c]++; } continue; }
      if (hi) tb.hop[c]++;
      if (lo <= p) tb.loops[c]++;
      if (lo == p) { tb.pos[c] = p; goto held; }
      p = lo;
    }
    tb.pos[c] = p; continue;
  held: mask &= ~(1 << c);
  }
  if (mask) tableCols(t, tb, where, mask);
}
void Engine::tickTable(int t, TableRun& tb, int where, bool fast) {
  if (tb.tbl < 0) return; int m = 0;
  if (tb.fresh) { tb.fresh = false; if (!fast) return; }
  for (int c = 0; c < 3; c++) { int tc = tb.tic[c]; if (fast) { if (tc == 0xFF) m |= 1 << c; } else if (tc >= 1 && tc <= 0xFB) { if (++tb.cnt[c] >= tc) { tb.cnt[c] = 0; m |= 1 << c; } } }
  if (m) advanceTable(t, tb, where, m);
}

// ------------------------------------------------------------------- voices
float Engine::quant(int t, int note, bool uses) const {
  if (!uses) return note + 24.f;
  const Track& k = tr[t]; int sc = k.scale >= 0 ? k.scale : globalScale, key = k.scale >= 0 ? k.key : globalKey; const u8* p = s.scale(sc & 15);
  int map = p[0] | p[1] << 8; int rel = note - key + 120, pc = rel % 12, i = 0;
  if (!(map & 0xFFF)) return note + 24.f;
  while (i < 12 && !((map >> ((pc - i + 12) % 12)) & 1)) i++;
  int dg = (pc - i + 12) % 12; float off = (int8_t)p[2 + dg * 2] + (int8_t)p[3 + dg * 2] / 100.f;
  return note - i + 24.f + off;
}
void Engine::sampleTrig(int t, bool keep) { Voice& v = vc[t]; if (v.type != IT_SAMPLER) return; OscIn o; float md[D_COUNT] = {0}; fillOsc(t, o, md); v.dezip = true; v.smp.trigger(o, v.sliceFx, keep); }
void Engine::modTrig(Voice& v, int m, float ph) {
  ModState& q = v.mod[m]; int ty = v.ins[I_MOD + m * 6] >> 4;
  if (ty == 3) { q.ph = ph; q.stage = 0; q.rnd = rng.uni(); q.drunk = .5f; return; }
  q.start = (ty == 1 && v.active) ? q.v : 0; q.t = 0; q.stage = 0; q.held = true;
}
void Engine::trigEnvs(int src) { for (auto& v : vc) if (v.active) for (int m = 0; m < 4; m++) { const u8* b = v.ins + I_MOD + m * 6; if ((b[0] >> 4) == 4 && b[5] == src) { v.mod[m].stage = 0; v.mod[m].t = 0; v.mod[m].start = 0; } } }
void Engine::trigger(int t, int note, int vel, int inst, bool table) {
  Voice& v = vc[t]; Track& k = tr[t]; const u8* p = s.inst(inst); if (p[0] > 6) return;
  bool same = v.inst == inst && v.type == p[0], cont = same && v.active && !v.killing;
  if (v.type == IT_MIDI || v.type == IT_EXT) extOff(t);
  if (!same) { v.filt.reset(); v.eq.reset(); v.eq.have = false; v.wav.haveKey = false; for (int& c : v.ccSent) c = -1; v.pgSent = v.bkSent = -1; for (auto& m : v.mod) m = ModState(); }
  bool midiLike = p[0] == IT_MIDI;
  int tsp = (p[I_TRANSP] & 1) ? k.tsp + songTsp : 0; if (!k.on) tsp = (p[I_TRANSP] & 1) ? songTsp : 0;
  v.type = p[0]; v.inst = inst; memcpy(v.ins, p, INST_SIZE); v.rawNote = std::max(0, std::min(127, note + tsp)); v.vel = std::min(vel, 127);
  bool wasAct = v.active; v.active = true; v.released = false; v.killing = false; v.killFade = 1; v.age = 0; v.dezip = true; v.eqOver = -1; v.chord = 0; v.sliceFx = -1; v.err = 0; v.errP = 0; for (auto& e : v.errV) e = 0;
  v.bend = v.bendRate = 0; v.vibD = 0; v.arpOn = false; v.arpSemi = 0; v.arpCfg = 1; v.slideLen = 0; if (!wasAct) v.vol = 0;
  if (v.type == IT_HYPER) v.chord = v.ins[18] & 15;
  for (int m = 0; m < 4; m++) { int b = v.ins[I_MOD + m * 6], ty = b >> 4, tg = v.ins[I_MOD + m * 6 + 3]; if (ty == 4) { if (!same) v.mod[m].stage = 9; } else if (ty == 3) { if (!same || tg) modTrig(v, m, 0); } else modTrig(v, m, 0); }
  trigEnvs(inst); trigEnvs(0x80 + t);
  if (table) startTable(t, k.tab, inst, 1, v.ins[I_TIC]);
  if (v.type == IT_WAV) v.wav.trigger(!cont); else if (v.type == IT_MACRO) v.mac.trigger(); else if (v.type == IT_FM) v.fm.trigger(!cont);
  else if (v.type == IT_SAMPLER) { v.smp.s = smp[inst].get(); if (v.sliceFx < 0) sampleTrig(t, cont); }
  if (midiLike || v.type == IT_EXT) extOn(t);
}
void Engine::retrig(int t) {
  Voice& v = vc[t]; if (v.inst < 0 || v.type > 6 || (!v.active && tr[t].retT < 0)) return;
  v.active = true; v.released = false; v.killing = false; v.killFade = 1; v.dezip = true; v.age = 0;
  for (int m = 0; m < 4; m++) if ((v.ins[I_MOD + m * 6] >> 4) < 3) modTrig(v, m, 0);
  trigEnvs(v.inst); trigEnvs(0x80 + t);
  if (v.type == IT_MACRO) v.mac.trigger(); else if (v.type == IT_FM) v.fm.trigger(false); else if (v.type == IT_SAMPLER) sampleTrig(t, false);
  else if (v.type == IT_MIDI || v.type == IT_EXT) { extOff(t); extOn(t); }
}
void Engine::release(int t) {
  Voice& v = vc[t]; tr[t].retT = -1; tr[t].off = -1; if (!v.active || v.released) return; v.released = true;
  bool adsr = false; for (int m = 0; m < 4; m++) if ((v.ins[I_MOD + m * 6] >> 4) == 1) { adsr = true; ModState& q = v.mod[m]; q.stage = 3; q.t = 0; q.rel = q.v; }
  if (v.type == IT_MIDI || v.type == IT_EXT) extOff(t);
  if (!adsr || v.type == IT_MIDI) kill(t);
}
void Engine::kill(int t) {
  Voice& v = vc[t]; tr[t].retT = -1; tr[t].kil = -1; tr[t].tab.tbl = -1; if (!v.active) return; v.killing = true; v.released = true;
  if (v.type == IT_MIDI || v.type == IT_EXT) { extOff(t); if (v.type == IT_MIDI) v.active = false; }
}
void Engine::arpTick(Voice& v) {
  if (!v.arpOn) return; int sp = v.arpCfg & 15; if (sp < 1) sp = 1; if (v.arpCnt++ % sp) return;
  int md = (v.arpCfg >> 4) & 3, oc = ((v.arpCfg >> 6) & 3) + 1, n = 3 * oc, i = v.arpStep++;
  if (md == 1) i = n - 1 - i % n; else if (md == 2) { int c = 2 * n - 2; i = i % c; if (i >= n) i = c - i; } else if (md == 3) i = rng.range(n); else i %= n;
  static const int z = 0; (void)z; int b = i % 3; v.arpSemi = (b == 0 ? 0 : v.arp[b - 1]) + 12 * (i / 3);
}

// returns 0..1 for envelopes, LFO 0..1 (or -1..1 for pitch/pan)
float Engine::modValue(Voice& v, int m, float dt) {
  const u8* b = v.ins + I_MOD + m * 6; ModState& q = v.mod[m]; int ty = b[0] >> 4; float rt = q.rateMul;
  auto ramp = [&](float len) { if (len < .02f) { q.t = 1; return 1.f; } q.t += dt * rt / len; return std::min(q.t, 1.f); };
  switch (ty) {
    case 0: case 4: {
      if (q.stage == 0) { float x = ramp(b[2]); q.v = q.start + (1 - q.start) * x; if (x >= 1) { q.stage = 1; q.t = 0; } else break; }
      if (q.stage == 1) { q.v = 1; if (ty == 0 && !b[2] && !b[3] && !b[4]) break; float x = ramp(b[3]); if (x >= 1) { q.stage = 2; q.t = 0; } else break; }
      if (q.stage == 2) { float x = ramp(b[4]); float y = 1 - x; q.v = y * y * (.35f + .65f * y); if (x >= 1) { q.v = 0; q.stage = 9; } break; }
      q.v = 0; break; }
    case 1: {
      float sus = b[4] / 255.f;
      if (q.stage == 0) { float x = ramp(b[2]); q.v = q.start + (1 - q.start) * x; if (x >= 1) { q.stage = 1; q.t = 0; } else break; }
      if (q.stage == 1) { float x = ramp(b[3]), y = 1 - x; q.v = sus + (1 - sus) * y * y; if (x >= 1) q.stage = 2; break; }
      if (q.stage == 2) { q.v = sus; break; }
      if (q.stage == 3) { float x = ramp(b[5] == 0xFF ? 255.f : b[5]), y = 1 - x; q.v = q.rel * y * y; if (x >= 1) { q.v = 0; q.stage = 9; } break; }
      q.v = 0; break; }
    case 2: {  // drum: peak, dip, swell (body), decay
      float pk = b[2] / 255.f, tp = .12f + pk * 1.1f, dk = pk * .75f;
      if (q.stage == 0) { float x = ramp(tp); q.v = 1 - dk * x * x; if (x >= 1) { q.stage = 1; q.t = 0; } break; }
      if (q.stage == 1) { float x = ramp(b[3]); q.v = 1 - dk * (1 - SINT(std::min(1.f, x * 2) * .25f)); if (x >= 1) { q.stage = 2; q.t = 0; q.rel = q.v; } break; }
      if (q.stage == 2) { float x = ramp(b[4]), y = 1 - x; q.v = q.rel * y * y * y; if (x >= 1) { q.v = 0; q.stage = 9; } break; }
      q.v = 0; break; }
    case 3: {
      int sh = b[2] % 20, f = b[4]; bool tk = sh >= 10; sh %= 10; float per = tk ? std::max(.5f, (float)f) : std::max(.5f, (float)f) * 6.f;
      int tg = b[3] & 3; if (q.stage == 0) q.ph += dt * rt / per;
      if (q.ph >= 1) { if (tg == 2) { q.ph = .99999f; q.stage = 1; } else if (tg == 3) { q.ph = 0; q.stage = 1; } else q.ph -= std::floor(q.ph); q.rnd = rng.uni(); }
      float x = q.ph, y = 0;
      switch (sh) {
        case 0: y = x < .5f ? 2 * x : 2 - 2 * x; break; case 1: y = .5f - .5f * SINT(x + .25f); break; case 2: y = 1 - x; break; case 3: y = x; break; case 4: y = (1 - x) * (1 - x) * (1 - x); break; case 5: y = x * x * x; break;
        case 6: y = x < .5f ? 1.f : 0.f; break; case 7: y = x < .5f ? 0.f : 1.f; break; case 8: y = q.rnd; break;
        default: q.drunk = clampf(q.drunk + rng.bi() * std::sqrt(std::min(1.f, dt * rt / per)) * .6f, 0, 1); y = q.drunk;
      }
      q.v = y; break; }
    default: { float x = (b[2] == 0 ? v.rawNote : v.vel) / 127.f; q.v = lerpf(b[3] / 255.f, b[4] / 255.f, x); }
  }
  return q.v;
}
void Engine::modulate(int t, float dt, float* md, float& vm, bool& envEnd) {
  Voice& v = vc[t]; const InstDef& d = instDef(v.type); float nAmt[4] = {1, 1, 1, 1}, nRate[4] = {1, 1, 1, 1}; envEnd = false; bool anyVol = false, aliveVol = false;
  for (int m = 0; m < 4; m++) {
    const u8* b = v.ins + I_MOD + m * 6; int ty = std::min(b[0] >> 4, 5), di = b[0] & 15; if (di >= d.nDest || !di) { modValue(v, m, dt); continue; }
    int dst = d.destId[di]; float x = modValue(v, m, dt), am = b[1], k = v.mod[m].amtMul; bool bip = ty == 4 || (dst == D_PIT && ty != 3); float a = bip ? (am - 128) / 127.f : am / 255.f; if (a > 1) a = 1; a *= k;
    if (dst == D_VOL) {
      if (ty <= 2) { vm *= x * a; anyVol = true; if (v.mod[m].stage != 9) aliveVol = true; }
      else if (ty == 3) vm *= 1 - a * x; else if (ty == 4) vm *= clampf(1 + a * x, 0, 2); else vm *= 1 - a + a * x;
    } else if (dst == D_PIT) {
      int sh = b[2] % 10; if (ty == 3) { bool bi = sh < 2 || sh > 7; float y = bi ? 2 * x - 1 : x; md[D_PIT] += y * a * std::sqrt(std::fabs(a)) * 24.f; }
      else if (ty == 5) md[D_PIT] += x * a * 64.f; else md[D_PIT] += x * (a < 0 ? -1 : 1) * std::pow(std::fabs(a), 1.6f) * 64.f;
    } else if (dst >= D_MAMT && dst <= D_MBINV) {
      int n = (m + 1) & 3; float y = x * std::fabs(a);
      if (dst != D_MRATE) nAmt[n] = y; if (dst == D_MRATE || dst == D_MBOTH) nRate[n] = .25f + y * 4.f; if (dst == D_MBINV) nRate[n] = .25f + (1 - y) * 4.f;
    } else if (dst == D_PAN) { int sh = b[2] % 10; float y = (ty == 3 && (sh < 2 || sh > 7)) ? 2 * x - 1 : x; md[D_PAN] += y * a * 128.f; }
    else md[dst] += x * a * 255.f;
  }
  for (int m = 0; m < 4; m++) { v.mod[m].amtMul = nAmt[m]; v.mod[m].rateMul = nRate[m]; }
  if (anyVol && !aliveVol) envEnd = true;
}
void Engine::fillOsc(int t, OscIn& o, const float* md) {
  Voice& v = vc[t]; const InstDef& d = instDef(v.type); memset(&o, 0, sizeof o);
  o.ins = v.ins; o.note = v.note + md[D_PIT] + v.errP + v.bend + (v.vibD > 0 ? SINT(v.vibPh) * v.vibD : 0.f); o.bpm = bpm; o.rawNote = v.rawNote; o.hyperShape = v.inst >= 0 ? s.hyperShape[v.inst] : 0;
  float a4; memcpy(&a4, s.scale((tr[t].scale >= 0 ? tr[t].scale : globalScale) & 15) + 42, 4); o.tune = a4 / 440.f;
  if (v.type != IT_SAMPLER || (v.ins[18] % 15) < 9) o.note += (v.ins[I_FIN] - 128) / (v.type == IT_SAMPLER ? 16.f : 128.f);
  for (int i = 0; i < 4; i++) if (d.p[i] >= 0) o.p[i] = clampf(v.ins[d.p[i]] + md[D_P1 + i] + v.errV[i], 0, 255);
  bool sc = v.ins[I_TRANSP] & 1;
  if (v.type == IT_FM) for (int i = 0; i < 4; i++) for (int k = 0; k < 2; k++) { int m = v.ins[39 + k * 4 + i]; if (m >= 9 && m <= 12) { float q = o.p[m - 9], f = q - std::floor(q); int n = (int)q; float base = quant(t, v.rawNote, sc); o.opPit[i] += quant(t, v.rawNote + n, sc) - base + (n < 100 ? f : 0); } }
  if (v.type == IT_HYPER) {
    const u8* c = v.ins + I_CHORDS + v.chord * 7; o.chordMask = c[0] & 63; int ks = v.ins[25];
    Track& k = tr[t]; int os = k.scale; if (ks) k.scale = ks & 15; float b = quant(t, v.rawNote, sc);
    for (int i = 0; i < 6; i++) o.chordNotes[i] = sc || ks ? quant(t, v.rawNote + (int8_t)c[1 + i], true) - b : (float)(int8_t)c[1 + i];
    k.scale = os;
  }
}

static float g2(float v) { v /= 255.f; return v * v; }
void Engine::renderVoice(int t, float bus[4][2][BLK], float trk[2][BLK], int n, const float* iL, const float* iR) {
  Voice& v = vc[t]; Track& k = tr[t]; float L[BLK], R[BLK]; float tg = audible(t) ? lm[MX_TRK + t] / 224.f : 0.f; tg *= tg; float t0 = trkGain[t], td = (tg - t0) / n; trkGain[t] = tg;
  memset(trk[0], 0, n * 4); memset(trk[1], 0, n * 4);
  if (!v.active || v.type > 6) {
    if (std::fabs(v.resL) + std::fabs(v.resR) > 1e-4f || v.lastL || v.lastR) { if (v.lastL || v.lastR) { v.resL += v.lastL; v.resR += v.lastR; v.lastL = v.lastR = 0; } for (int i = 0; i < n; i++) { v.resL *= .985f; v.resR *= .985f; trk[0][i] = v.resL; trk[1][i] = v.resR; bus[0][0][i] += v.resL * t0; bus[0][1][i] += v.resR * t0; } }
    v.peak *= .9f; return;
  }
  float ticks = n / (float)(subLen() * SUBS), md[D_COUNT] = {0}, vm = 1; bool envEnd; v.age++;
  modulate(t, ticks, md, vm, envEnd);
  // pitch target from sequencer, tables, arp
  int off = (int8_t)v.ins[I_PIT]; bool sc = v.ins[I_TRANSP] & 1; if (v.type == IT_MIDI) off = 0;
  float tp = quant(t, std::max(0, std::min(127, v.rawNote + off + k.tab.tsp * (k.tab.tbl >= 0) + k.aux.tsp * (k.aux.tbl >= 0) + v.arpSemi)), sc);
  if (tp != v.target) { v.target = tp; if (v.slideLen > 0) { v.slideFrom = v.note; v.slideT = 0; } }
  if (v.slideLen > 0 && v.slideT < 1) { v.slideT = std::min(1.f, v.slideT + ticks / v.slideLen); v.note = lerpf(v.slideFrom, v.target, v.slideT); } else v.note = v.target;
  v.bend += v.bendRate * ticks; v.vibPh = frac(v.vibPh + v.vibS * ticks);
  if (v.type == IT_MIDI || v.type == IT_EXT) {
    for (int c = 0; c < (v.type == IT_MIDI ? 10 : 4); c++) if (md[D_CC0 + c] != 0) { int b = v.ins[(v.type == IT_MIDI ? 23 : 24) + c * 2]; extCC(t, c, (int)clampf((b == 0xFF ? 0 : b) + md[D_CC0 + c] * .5f, 0, 127)); }
    int bend = 8192 + (int)clampf((v.bend + (v.vibD > 0 ? SINT(v.vibPh) * v.vibD : 0)) * 4096.f, -8192, 8191); if (std::abs(bend - v.bendSent) > 24) { v.bendSent = bend; sendMidi(v.midiPort, 0xE0 | v.midiCh, bend & 127, (bend >> 7) & 127, 3); }
    if (v.type == IT_MIDI) return;
  }
  OscIn o; fillOsc(t, o, md);
  switch (v.type) {
    case IT_WAV: v.wav.render(o, L, R, n); break; case IT_MACRO: v.mac.render(o, L, R, n); break; case IT_SAMPLER: v.smp.render(o, L, R, n); break; case IT_FM: v.fm.render(o, L, R, n); break; case IT_HYPER: v.hyp.render(o, L, R, n); break;
    case IT_EXT: { int in = v.ins[18] % 7; for (int i = 0; i < n; i++) { float a = iL ? iL[i] : 0, b = iR ? iR[i] : 0; L[i] = in == 2 || in == 5 ? b : a; R[i] = in == 1 || in == 4 ? a : b; } break; }
  }
  const u8* q = v.ins + instDef(v.type).tail; int lim = q[4] % 9; float amp = 1 + clampf(q[3] + md[D_AMP], 0, 255) / 255.f * 15.f; bool ampOn = q[3] > 0 || md[D_AMP] > .5f || (lim >= 1 && lim <= 3);
  if (lim < 4 && ampOn) for (int i = 0; i < n; i++) { L[i] = shapeAmp(lim, L[i] * amp); R[i] = shapeAmp(lim, R[i] * amp); }
  v.filt.process(q[0] % 12, clampf(q[1] + md[D_CUT], 0, 255), clampf(q[2] + md[D_RES], 0, 255), L, R, n);
  if (lim >= 4 && (q[3] > 0 || md[D_AMP] > .5f || lim > 4)) for (int i = 0; i < n; i++) { L[i] = shapeAmp(lim, L[i] * amp); R[i] = shapeAmp(lim, R[i] * amp); }
  int eqi = v.eqOver >= 0 ? v.eqOver : v.ins[I_EQ]; if (eqi < 128) { v.eq.set(s.eq(eqi)); v.eq.process(L, R, n); }
  bool takeover = false; for (int m = 0; m < 4; m++) if ((v.ins[I_MOD + m * 6] >> 4) == 5 && v.ins[I_MOD + m * 6 + 2] == 2 && (v.ins[I_MOD + m * 6] & 15)) takeover = true;
  float ve = takeover ? 1.f : clampf((float)(v.vel + (int8_t)v.ins[I_VOL]), 0, 127) / 127.f; if (k.tab.tbl >= 0) ve *= k.tab.vel / 255.f > 1 ? 1 : (k.tab.vel == 255 ? 1.f : std::min(k.tab.vel, 127) / 127.f); if (k.aux.tbl >= 0 && k.aux.vel != 255) ve *= std::min(k.aux.vel, 127) / 127.f;
  float vol = ve * std::sqrt(ve) * vm; float pan = clampf(q[5] + md[D_PAN], 0, 255) / 255.f; float gl = std::min(1.f, 2 * (1 - pan)), gr = std::min(1.f, 2 * pan); if (std::fabs(q[5] + md[D_PAN] - 128) < 1) gl = gr = 1;
  float dry = g2(q[6]), sm = g2(q[7]), sd = g2(q[8]), sv = g2(q[9]);
  if (v.age <= 1) { v.gL = gl; v.gR = gr; v.gM = sm; v.gD = sd; v.gV = sv; if (vm > .5f || v.vol == 0) v.vol = vol; }
  float dv = (vol - v.vol) / n, dl = (gl * dry - v.gL * 0) * 0, pk = 0; (void)dl; static thread_local float lastDry[8]; float d0 = v.age <= 1 ? dry : lastDry[t], dd = (dry - d0) / n; lastDry[t] = dry;
  float kf = v.killing ? -1.f / 144.f : 0.f, dm = (sm - v.gM) / n, ddl = (sd - v.gD) / n, drv = (sv - v.gV) / n, dgl = (gl - v.gL) / n, dgr = (gr - v.gR) / n;
  for (int i = 0; i < n; i++) {
    v.vol += dv; v.gL += dgl; v.gR += dgr; d0 += dd; v.gM += dm; v.gD += ddl; v.gV += drv; t0 += td; if (kf) v.killFade = std::max(0.f, v.killFade + kf);
    float g = v.vol * v.killFade, l = fin(L[i]) * g * v.gL, r = fin(R[i]) * g * v.gR;
    if (v.dezip) { v.dezip = false; v.resL = v.lastL + v.resL - l; v.resR = v.lastR + v.resR - r; float a = clampf(v.resL, -2, 2), b = clampf(v.resR, -2, 2); v.resL = a; v.resR = b; }
    v.lastL = l; v.lastR = r; v.resL *= .985f; v.resR *= .985f; l += v.resL; r += v.resR; pk = std::max(pk, std::max(std::fabs(l), std::fabs(r)));
    trk[0][i] = l; trk[1][i] = r; float T = t0;
    bus[0][0][i] += l * d0 * T; bus[0][1][i] += r * d0 * T; bus[1][0][i] += l * v.gM * T; bus[1][1][i] += r * v.gM * T; bus[2][0][i] += l * v.gD * T; bus[2][1][i] += r * v.gD * T; bus[3][0][i] += l * v.gV * T; bus[3][1][i] += r * v.gV * T;
  }
  v.peak = std::max(pk, v.peak * .95f);
  // an instrument table that holds commands can bring a finished voice back, an empty one cannot
  bool idle = k.retT < 0 && k.aux.tbl < 0 && (k.tab.tbl < 0 || s.tableEmpty(k.tab.tbl)) && std::fabs(v.resL) < 1e-3f;
  if ((v.killing && v.killFade <= 0) || (envEnd && idle) || (v.type == IT_SAMPLER && !v.smp.on && idle)) { v.active = false; if (v.type == IT_EXT) extOff(t); }
}

// -------------------------------------------------------------------- clock
void Engine::tickTrack(int t) {
  Track& k = tr[t];
  if (k.on) {
    if (k.left <= 0) nextRow(t);
    if (k.on) {
      if (k.earlyAt >= 0 && k.left == k.earlyAt && k.phRow < 15) { u8 r[9]; resolveRow(t, s.phrase(k.phrase, k.phRow + 1), r); if (findFx(r, F_HOP) < 0) { k.early = true; execRow(t, r); } k.earlyAt = -1; }
      k.left--;
    }
  }
  if (k.pendT >= 0) { if (k.pendT == 0) { k.pendT = -1; execRow(t, k.pend); } else k.pendT--; }
  if (k.kil >= 0) { if (k.kil == 0) { k.kil = -1; kill(t); } else k.kil--; }
  if (k.off >= 0) { if (k.off == 0) { k.off = -1; release(t); } else k.off--; }
  if (k.retT >= 0) { if (k.retT == 0) { if (k.retV) vc[t].vel = std::max(0, std::min(127, vc[t].vel + k.retV * 4)); int p = k.retP; bool once = k.retOnce; retrig(t); k.retT = once ? -1 : p - 1; } else k.retT--; }
}
void Engine::globalTick() { for (int t = 7; t >= 0; t--) { tickTable(t, tr[t].tab, 1, false); tickTable(t, tr[t].aux, 2, false); arpTick(vc[t]); } }
void Engine::subTick() {
  if (subCount % SUBS == 0) { globalTick(); if (!offline && s.midi()[MS_SYNCOUT]) sendMidi(0, 0xF8, 0, 0, 1); }
  for (int t = 7; t >= 0; t--) tickTrack(t);  // right to left so RMX and NXT act on settled neighbours
  for (auto& k : tr) k.tab.fresh = k.tab.fresh && (subCount % SUBS) == 0, k.aux.fresh = k.aux.fresh && (subCount % SUBS) == 0;
  subCount++;
}

static void stereoPeak(float* m, const float* L, const float* R, int n, float g) { float a = 0, b = 0; for (int i = 0; i < n; i++) { a = std::max(a, std::fabs(L[i])); b = std::max(b, std::fabs(R[i])); } a *= g; b *= g; m[0] = a > m[0] ? a : m[0] * .985f + a * .015f; m[1] = b > m[1] ? b : m[1] * .985f + b * .015f; }

void Engine::renderBlock(float* out, int n, const float* in) {
  float bus[4][2][BLK]; memset(bus, 0, sizeof bus); float iL[BLK] = {0}, iR[BLK] = {0}, trk[2][BLK];
  if (in) {
    for (int i = 0; i < n; i++) { iL[i] = in[i * 2]; iR[i] = in[i * 2 + 1]; }
    if (gateDb > 0) { float p = 0; for (int i = 0; i < n; i++) p = std::max(p, std::max(std::fabs(iL[i]), std::fabs(iR[i]))); float th = std::pow(10.f, -gateDb / 20.f); gateEnv += (p > th ? .5f : .02f) * ((p > th ? 1.f : 0.f) - gateEnv); for (int i = 0; i < n; i++) { iL[i] *= gateEnv; iR[i] *= gateEnv; } }
  }
  int sps = specSrc;
  auto tapSpec = [&](const float* a, const float* b, float g) { u32 w = specW.load(std::memory_order_relaxed); for (int i = 0; i < n; i++) spec[(w + i) & 4095] = (a[i] + b[i]) * .5f * g; specW.store(w + n, std::memory_order_release); };
  auto tapRec = [&](const float* a, const float* b, float g) {
    size_t w = recN.load(std::memory_order_relaxed); float p = 0; for (int i = 0; i < n; i++) p = std::max(p, std::max(std::fabs(a[i]), std::fabs(b[i]))); recPeak = std::max(p * g, recPeak * .99f);
    if (recArmed) { if (p * g < recArm) return; recArmed = false; }
    for (int i = 0; i < n && w + 2 <= rec.size(); i++) { rec[w++] = a[i] * g; rec[w++] = b[i] * g; } if (w + 2 > rec.size()) recFull = true; recN.store(w, std::memory_order_release); };
  bool ron = recOn.load(std::memory_order_acquire); const u32 mw0 = mscopeW.load(std::memory_order_relaxed);
  for (int t = 0; t < 8; t++) {
    renderVoice(t, bus, trk, n, iL, iR); float g = lm[MX_TRK + t] / 224.f; stereoPeak(mTrk[t], trk[0], trk[1], n, audible(t) ? g * g * .6f : 0);
    if (sps == t) tapSpec(trk[0], trk[1], 1); if (scopeTrack == t) { u32 w = scopeW; float p = 0; for (int i = 0; i < n; i++) { p = trk[0][i] + trk[1][i]; if ((i & 3) == 3) scope[(w++) & 1023] = p * .5f; } scopeW = w; }
    { float mg = audible(t) ? g * g * .5f : 0; u32 w = mw0; for (int i = 3; i < n; i += 4) mscope[t][(w++) & 2047] = (trk[0][i] + trk[1][i]) * mg; }
    if (ron && recSrc == 4 + t) tapRec(trk[0], trk[1], recVol);
  }
  mscopeW.store(mw0 + n / 4, std::memory_order_release);
  // input monitoring and sends
  if (in) {
    bool dual = lm[MX_IN2] != 0xFF; float g1 = g2(lm[MX_IN1]) + g2(lm[MX_USB]) * (lm[MX_USB] > 0), gg2 = dual ? g2(lm[MX_IN2]) : g1; stereoPeak(mIn, iL, iR, n, g1);
    float a[3], b[3]; for (int k = 0; k < 3; k++) { a[k] = g2(lm[MX_I1M + k]); b[k] = dual ? g2(lm[MX_I2M + k]) : a[k]; }
    if (g1 > 0 || gg2 > 0) for (int i = 0; i < n; i++) {
      float l = iL[i] * g1, r = iR[i] * gg2; if (dual) { bus[0][0][i] += (l + r) * .7f; bus[0][1][i] += (l + r) * .7f; } else { bus[0][0][i] += l; bus[0][1][i] += r; }
      for (int k = 0; k < 3; k++) { bus[1 + k][0][i] += l * a[k] + (dual ? r * b[k] : 0); bus[1 + k][1][i] += r * b[k] + (dual ? l * a[k] : 0); }
    }
    if (ron && recSrc < 3) tapRec(recSrc == 2 ? iR : iL, recSrc == 1 ? iL : iR, recVol);
  } else { mIn[0] *= .98f; mIn[1] *= .98f; if (ron && recSrc < 3) tapRec(iL, iR, 1); }
  // sends: modfx, delay, reverb
  eqs[1].set(s.eq(EQ_MFX)); eqs[2].set(s.eq(EQ_DEL)); eqs[3].set(s.eq(EQ_REV)); float tk = (float)(subLen() * SUBS);
  for (int k = 0; k < 3; k++) {
    float *L = bus[1 + k][0], *R = bus[1 + k][1];
    if (!fxOn[k]) continue;
    eqs[1 + k].process(L, R, n);
    if (sps == 9 + k) tapSpec(L, R, 1);
    if (k == 0) mfx.process(lf[FX_MFXT] & 3, lf[FX_XMM], lf[FX_XMF], lf[FX_XMW], L, R, n);
    else if (k == 1) del.process(std::max(1, (int)lf[FX_DTL]) / 16.f * 6 * tk, std::max(1, (int)lf[FX_DTR]) / 16.f * 6 * tk, lf[FX_DFB], lf[FX_DW], L, R, n);
    else rev.process(lf[FX_RS], lf[FX_RD], lf[FX_RH], lf[FX_RM], lf[FX_RF], lf[FX_RW], freeze, L, R, n);
    if (k < 2) { float g = g2(lf[k ? FX_DR : FX_XMR]); if (g > 0) for (int i = 0; i < n; i++) { bus[3][0][i] += L[i] * g; bus[3][1][i] += R[i] * g; } }
    float v = lm[MX_MFX + k] / 224.f; v *= v; for (int i = 0; i < n; i++) { bus[0][0][i] += L[i] * v; bus[0][1][i] += R[i] * v; }
    stereoPeak(mFx[k], L, R, n, v);
  }
  float *L = bus[0][0], *R = bus[0][1];
  ott.process(lm[MX_OTT], lf[FX_OTI], lf[FX_OTC], L, R, n);
  if (eqOn) { eqs[0].set(s.eq(mixEq)); eqs[0].process(L, R, n); }
  if (sps == 8) tapSpec(L, R, 1);
  float pre = 0; for (int i = 0; i < n; i++) pre = std::max(pre, std::max(std::fabs(L[i]), std::fabs(R[i])));
  lim.minGr = 1; if (limOn) { int rl = lm[MX_REL]; lim.process(lm[MX_LIM], lm[MX_ATK] / 255.f * 100.f, rl ? 4 + (rl / 255.f) * (rl / 255.f) * 996.f : 0, rl == 0, L, R, n); }
  if (lm[MX_CLIP]) for (int i = 0; i < n; i++) { L[i] = sat(L[i]); R[i] = sat(R[i]); }
  dj.process(lm[MX_DJF], lm[MX_DJR], lm[MX_DJT] % 3, L, R, n);
  if (!offline && pvOn && pv && pv->frames() > 1) {  // browser / editor audition, bypasses the sequencer
    double r = (double)pv->rate / SR; int c = pv->ch, fr = pv->frames();
    for (int i = 0; i < n; i++) { int q = (int)pvPos; if (q + 1 >= fr) { pvOn = false; break; } float f = (float)(pvPos - q); L[i] += lerpf(pv->d[q * c], pv->d[(q + 1) * c], f) * .7f; R[i] += lerpf(pv->d[q * c + c - 1], pv->d[(q + 1) * c + c - 1], f) * .7f; pvPos += r; }
  }
  if (metroBeats > 0) for (int i = 0; i < n; i++) {  // count-in click
    if (metroT <= 0) { if (--metroBeats < 0) break; metroT += SR * 60.0 / bpm; metroAmp = g2((float)metroVol); } metroT -= 1; metroPh = frac(metroPh + ((metroBeats & 3) == 3 ? 1760.f : 1320.f) / SR); metroAmp *= .9985f; float y = SINT(metroPh) * metroAmp * .5f; L[i] += y; R[i] += y; }
  float mv = lm[MX_VOL] / 224.f; mv *= mv; if (!lm[MX_VOL]) mv = 0; float pk = 0;
  for (int i = 0; i < n; i++) { float l = fin(L[i]) * mv, r = fin(R[i]) * mv; pk = std::max(pk, std::max(std::fabs(l), std::fabs(r))); L[i] = l; R[i] = r; out[i * 2] = clampf(l, -1, 1); out[i * 2 + 1] = clampf(r, -1, 1); }
  stereoPeak(mMix, L, R, n, 1); if (pk > 1.f) clipped = true; peakHold = std::max(peakHold, pk);
  if (ron && recSrc == 3) tapRec(L, R, recVol);
  if (scopeTrack < 0) { u32 w = scopeW; for (int i = 3; i < n; i += 4) scope[(w++) & 1023] = (L[i] + R[i]) * .5f; scopeW = w; }
  hPk = std::max(hPk, pre); if (++histC >= 12) { histC = 0; u32 w = histW; hist[w & 511][0] = hPk; hist[w & 511][1] = lim.gr; histW = w + 1; hPk = 0; }
}

void Engine::renderLocked(float* out, const float* in, int frames) {
  FlushDenormals ftz;
  MidiMsg m; while (midiQ.pop(m)) handleMidi(m);
  int done = 0;
  while (done < frames) {
    if (subLeft <= 0) {
      if (extSync && anyOn) { if (clkBudget >= 1) { clkBudget -= 1; subTick(); subLeft += clkAvg * SR / SUBS * (clkBudget > SUBS * 1.5 ? .6 : 1.0); } else subLeft = 8; }
      else { subTick(); subLeft += subLen(); }
    }
    if (hzLeft <= 0) { for (int t = 7; t >= 0; t--) { tickTable(t, tr[t].tab, 1, true); tickTable(t, tr[t].aux, 2, true); } hzLeft += TABLE_HZ; }
    int n = std::min(std::min(frames - done, BLK), std::max(1, (int)std::ceil(std::min<double>(subLeft, 1e6)))); n = std::min(n, std::max(1, hzLeft));
    renderBlock(out + done * 2, n, in ? in + done * 2 : nullptr);
    done += n; subLeft -= n; hzLeft -= n; if (anyOn) playSeconds += n / (double)SR; clkAge += n / (double)SR;
  }
  if (extSync && clkAge > 1.5) extSync = false;  // clock went away: fall back to internal tempo
}
void Engine::render(float* out, const float* in, int frames) {
  std::unique_lock<std::mutex> l(lock, std::try_to_lock);
  if (!l.owns_lock()) { memset(out, 0, sizeof(float) * 2 * frames); return; }
  auto a = std::chrono::steady_clock::now(); renderLocked(out, in, frames);
  float us = std::chrono::duration<float, std::micro>(std::chrono::steady_clock::now() - a).count(), c = us / (frames * 1e6f / SR); cpu = cpu * .95f + c * .05f;
}

// --------------------------------------------------------------------- MIDI
void Engine::sendMidi(int port, u8 a, u8 b, u8 c, int n) { if (offline) return; midiOut.push(MidiMsg{{a, b, c}, (u8)n, (u8)port}); if (port == 3) midiQ.push(MidiMsg{{a, b, c}, (u8)n, 3}); }
void Engine::extCC(int t, int i, int val) {
  Voice& v = vc[t]; if (v.ccSent[i] == val) return; int o = v.type == IT_MIDI ? 22 + i * 2 : 23 + i * 2; if (v.ins[o] > 127) return; v.ccSent[i] = val; sendMidi(v.midiPort, 0xB0 | v.midiCh, v.ins[o], (u8)(val & 127), 3);
}
void Engine::extOn(int t) {
  Voice& v = vc[t]; bool mi = v.type == IT_MIDI; const u8* p = v.ins + (mi ? 15 : 19); v.midiPort = mi ? p[0] & 3 : (p[0] - 1) & 3; v.midiCh = (p[1] - 1) & 15; int bk = p[2], pg = p[3];
  if (!audible(t) || (!mi && !p[0])) return;  // EXTERNAL port 00 is NONE
  if (bk < 128 && bk != v.bkSent) { v.bkSent = bk; sendMidi(v.midiPort, 0xB0 | v.midiCh, 0, (u8)bk, 3); } if (pg < 128 && pg != v.pgSent) { v.pgSent = pg; sendMidi(v.midiPort, 0xC0 | v.midiCh, (u8)pg, 0, 2); }
  for (int c = 0; c < (mi ? 10 : 4); c++) { int val = v.ins[(mi ? 23 : 24) + c * 2]; if (val < 128) extCC(t, c, val); }
  int n = std::max(0, std::min(127, (int)std::lround(quant(t, std::max(0, std::min(127, v.rawNote + tr[t].tab.tsp * (tr[t].tab.tbl >= 0))), v.ins[I_TRANSP] & 1)))); v.midiNote[0] = (u8)n; sendMidi(v.midiPort, 0x90 | v.midiCh, (u8)n, (u8)std::max(1, v.vel & 127), 3);
}
void Engine::extOff(int t) { Voice& v = vc[t]; for (auto& n : v.midiNote) if (n != 255) { sendMidi(v.midiPort, 0x80 | v.midiCh, n, 0, 3); n = 255; } }
void Engine::applyMap(int typ, int idx, int v) {
  v = std::max(0, std::min(255, v));
  if (typ < 128) { if (idx > 0 && idx < 0x57) { s.inst(typ)[idx] = (u8)v; poke(typ, idx); } }
  else if (typ == 0x80 && idx < MX_SIZE) { s.mix()[idx] = lm[idx] = (u8)v; } else if (typ == 0x81 && idx < FX_SIZE) { s.fx()[idx] = lf[idx] = (u8)v; }
  else if (typ == 0x82) { if (idx == 0) { bpm = 40.f + v; s.setTempo(bpm); } else { s.d[O_TRANSPOSE] = (u8)(v - 128); songTsp = v - 128; } }
}
void Engine::handleMidi(const MidiMsg& m) {
  u8 st = m.b[0]; const u8* ms = s.midi(); bool internal = m.port == 3;
  if (st >= 0xF8) {
    if (st == 0xF8 && ms[MS_SYNCIN]) { if (clkAge < .5) { double f = clkAvg == 0 ? 1 : .12; clkAvg += f * (clkAge - clkAvg); bpm = (float)clampf((float)(60.0 / (clkAvg * 24)), 10, 999); } clkAge = 0; extSync = true; clkBudget = std::min(clkBudget + SUBS, 64.0); }
    else if (st == 0xFA && ms[MS_TRIN]) { playSong(0); clkBudget = 0; } else if (st == 0xFB && ms[MS_TRIN]) { if (!anyOn) playSong(0); } else if (st == 0xFC && ms[MS_TRIN]) stop();
    return;
  }
  if (st == 0xF2 && (ms[MS_TRIN] & 2)) { int pos = m.b[1] | m.b[2] << 7; int row = std::min(255, pos / 16); if (anyOn) playSong(row); return; }
  int ch = (st & 15) + 1, ty = st & 0xF0; bool on = ty == 0x90 && m.b[2] > 0, off = ty == 0x80 || (ty == 0x90 && !m.b[2]);
  int cm = ms[MS_CCCH];  // 0 = all
  if (ty == 0xB0 && (cm == 0 || cm > 16 || cm == ch)) {
    for (int i = 0; i < N_MAP; i++) { const u8* p = s.map(i); if (p[0] && p[1] == m.b[1] && (p[0] == 17 || p[0] == ch)) applyMap(p[3], p[4], p[5] + (p[6] - p[5]) * m.b[2] / 127); }
    midiEvt.push(m);
  }
  if ((on || off) && cm == ch) {
    int n = m.b[1]; if (n < 8) { midiEvt.push(m); return; }
    if (on && n >= 12 && n < 20) { mute = mute ^ (1 << (n - 12)); return; } if (on && n >= 20 && n < 28) { solo = solo ^ (1 << (n - 20)); return; }
  }
  if (on && ms[MS_CUECH] == ch) { int r = m.b[1]; for (int t = 0; t < 8; t++) cue(t, r); return; }
  bool used = false;
  if (on || off || ty == 0xC0) {  // tracks driven from outside
    int md = ms[MS_MODE]; int pick = -1;
    for (int t = 0; t < 8; t++) {
      if (ms[MS_TCH + t] != ch) continue; used = true;
      if (ty == 0xC0) { if (ms[MS_PG]) s.midi()[MS_TINST + t] = m.b[1] & 127; continue; }
      int nt = std::max(0, std::min(127, (int)m.b[1] - 24));
      if (md == 2) { if (off) { if (tr[t].midiNote == m.b[1]) { release(t); tr[t].midiNote = -1; } } else if (pick < 0 && tr[t].midiNote < 0) pick = t; continue; }
      if (on) { bool leg = md == 1 && tr[t].midiNote >= 0 && vc[t].active; tr[t].midiNote = m.b[1]; if (leg) { vc[t].rawNote = nt; } else trigger(t, nt, m.b[2], ms[MS_TINST + t] & 127, true); }
      else if (tr[t].midiNote == m.b[1]) { release(t); tr[t].midiNote = -1; }
    }
    if (md == 2 && on && used) { if (pick < 0) { for (int t = 0; t < 8; t++) if (ms[MS_TCH + t] == ch && (pick < 0 || vc[t].age > vc[pick].age)) pick = t; } if (pick >= 0) { tr[pick].midiNote = m.b[1]; trigger(pick, std::max(0, (int)m.b[1] - 24), m.b[2], ms[MS_TINST + pick] & 127, true); } }
  }
  if ((on || off) && !internal && (ms[MS_RECCH] == 0 ? false : (ms[MS_RECCH] == ch || ms[MS_RECCH] > 16)) && !used) midiEvt.push(m);
}
