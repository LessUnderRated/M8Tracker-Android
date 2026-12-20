#include "synth.h"

// ----------------------------------------------------------------- WAVSYNTH
void WavVoice::build(const OscIn& in) {
  const u8* p = in.ins;
  int shape = p[18] % 70, ftype = p[23];
  u8 k[10] = {(u8)shape, (u8)in.p[0], (u8)in.p[1], (u8)in.p[2], (u8)in.p[3], (u8)ftype, p[24], p[25], 0, 0};
  if (ftype < 8) k[6] = k[7] = 0;
  if (shape >= 9) { int f = (int)(in.p[3] * 4); k[4] = (u8)(f >> 2); k[8] = (u8)(f & 3); k[9] = wtWave(shape, 0) ? (u8)(wtWave(shape, 20)[64]) : 0; }
  if (haveKey && !memcmp(k, key, 10)) return;
  memcpy(key, k, 10); haveKey = true;
  const int N = std::max(2, (int)in.p[0] + 1);                 // SIZE: samples per cycle
  const float mult = 1.f + in.p[1] / 16.f;                      // MULT: repeats
  const float piv = 0.5f * (1.f - in.p[2] / 258.f);             // WARP: push towards the start
  const float scan = in.p[3];
  const int8_t *wa = nullptr, *wb = nullptr; float wm = 0;
  if (shape >= 9) { float s = scan * 63.f / 255.f; int i = (int)s; wm = s - i; wa = wtWave(shape, i); wb = wtWave(shape, std::min(63, i + 1)); }
  float mir = 1.f - scan / 128.f;                               // SCAN on basic shapes: mirror point, 0..200%
  for (int i = 0; i < 256; i++) {
    float x = std::floor(i * N / 256.f) / N;
    x = x < piv ? x * .5f / piv : .5f + (x - piv) * .5f / (1.f - piv);
    x = frac(x * mult);
    float y = 0;
    if (shape >= 9) { if (wa) { int q = (int)(x * 256.f) & 255; y = lerpf(wa[q], wb[q], wm) / 127.f; } }
    else {
      if (scan > 0) { float m = mir; if (m >= 0) { if (x > m) x = 2 * m - x; } else { x = -x + 2 * m; } x = frac(x); }
      switch (shape) {
        case 0: y = x < .125f ? 1.f : -1.f; break;
        case 1: y = x < .25f ? 1.f : -1.f; break;
        case 2: y = x < .5f ? 1.f : -1.f; break;
        case 3: y = x < .75f ? 1.f : -1.f; break;
        case 4: y = 1.f - 2.f * x; break;
        case 5: y = x < .25f ? 4 * x : x < .75f ? 2 - 4 * x : 4 * x - 4; break;
        default: y = SINT(x); break;
      }
    }
    tab[i] = std::round(y * 127.f) / 127.f;
  }
  if (ftype >= 8 && ftype < 12) {  // filter applied into the waveform itself
    Svf f; float h = std::exp2(p[24] / 255.f * 7.f), g = std::tan(PI_F * clampf(h / 256.f, .0005f, .45f));
    f.g = g; float r = p[25] / 255.f; f.k = 1.f / (.6f + r * r * 12.f);
    for (int pass = 0; pass < 3; pass++)
      for (int i = 0; i < 256; i++) { float lp, bp, hp, x = tab[i]; static thread_local float src[256]; if (pass == 0 && i == 0) memcpy(src, tab, sizeof src); x = src[i]; f.tick(0, x, lp, bp, hp); if (pass == 2) tab[i] = clampf(ftype == 8 ? lp : ftype == 9 ? hp : ftype == 10 ? bp * f.k : x - bp * f.k, -1.5f, 1.5f); }
  }
  tab[256] = tab[0]; integ[0] = 0;
  for (int i = 0; i < 257; i++) integ[i + 1] = integ[i] + tab[i & 255];
}
void WavVoice::render(const OscIn& in, float* L, float* R, int n) {
  int shape = in.ins[18] % 70;
  float hz = noteHz(in.note) * in.tune;
  if (shape == 7 || shape == 8) {
    float clk = shape == 7 ? hz * 8.f : hz * 16.f;
    float inc = clampf(clk / SR, 0.f, 24.f);
    for (int i = 0; i < n; i++) {
      float acc = 0, left = inc;  // average all clocks inside the sample period
      if (inc < 1e-6f) { L[i] = R[i] = nval; continue; }
      while (left > 0) {
        float step = std::min(left, 1.f - nph); acc += nval * step; nph += step; left -= step;
        if (nph >= .99999f) {
          nph = 0; u32 b = (lfsr ^ (lfsr >> 1)) & 1; lfsr >>= 1; lfsr |= b << 14;
          if (shape == 7) lfsr = (lfsr & ~(1u << 6)) | (b << 6);
          if (!(lfsr & 0x7FFF)) lfsr = 0x7FFF;
          nval = (lfsr & 1) ? .8f : -.8f;
        }
      }
      L[i] = R[i] = acc / inc;
    }
    return;
  }
  build(in);
  double inc = clampf(hz / SR, 0.f, .5f) * 256.0;
  auto I = [&](double x) { int k = (int)x; return integ[k] + (float)(x - k) * tab[k & 255]; };
  for (int i = 0; i < n; i++) {  // box filtered table read, keeps stepped shapes from aliasing badly
    double a = ph, b = ph + std::max(inc, 1e-4); float y;
    if (b <= 256.0) y = (float)((I(b) - I(a)) / (b - a));
    else y = (float)((integ[256] - I(a) + I(b - 256.0)) / (b - a));
    ph += inc; if (ph >= 256.0) ph -= 256.0;
    L[i] = R[i] = y * .8f;
  }
}

// ---------------------------------------------------------------- MACROSYNTH
void MacroVoice::render(const OscIn& in, float* L, float* R, int n) {
  osc.set_shape((braids::MacroOscillatorShape)(in.ins[18] % 48));
  float pitch = (in.note + 12.f * std::log2(in.tune)) * 128.f;
  osc.set_pitch((int16_t)clampf(pitch, 0.f, 16383.f));
  osc.set_parameters((int16_t)clampf(in.p[0] * 128.5f, 0, 32767), (int16_t)clampf(in.p[1] * 128.5f, 0, 32767));
  float dinc = std::exp2(-in.p[2] / 255.f * 7.f); bool deg = in.p[2] >= 1.f;
  float q = std::exp2(15.f - in.p[3] / 255.f * 14.f); bool red = in.p[3] >= 1.f;
  for (int i = 0; i < n; i++) {
    if (pos >= 24) { osc.Render(sync, buf, 24); pos = 0; }
    float y = dec.push(buf[pos] / 32768.f, buf[pos + 1] / 32768.f); pos += 2;
    if (deg) { hph += dinc; if (hph >= 1.f) { hph -= 1.f; hold = y; } y = hold; }
    if (red) y = std::floor(y * q + .5f) / q;
    L[i] = R[i] = y * .8f;
  }
}

// ------------------------------------------------------------------- SAMPLER
// instrument bytes: 18 play 19 slice 20 start 21 loop 22 len 23 degrade
void SamplerVoice::region(const OscIn& in, double& a, double& b, double& la, int& mode) const {
  int fr = s->frames(); mode = in.ins[18] % 15;
  double lo = 0, hi = fr;
  int sl = in.ins[19], idx = slice;
  if (idx >= 0 || sl == 1) {  // file cue slices
    int k = idx >= 0 ? idx : in.rawNote;
    if (!s->cues.empty()) { k = std::min(k, (int)s->cues.size() - 1); lo = s->cues[k]; hi = k + 1 < (int)s->cues.size() ? s->cues[k + 1] : fr; }
    else if (sl > 1) { k = std::min(k, sl - 1); lo = (double)fr * k / sl; hi = (double)fr * (k + 1) / sl; }
  } else if (sl > 1) { int k = std::min(in.rawNote, sl - 1); lo = (double)fr * k / sl; hi = (double)fr * (k + 1) / sl; }
  double len = hi - lo;
  double st = in.ins[20] / 256.0, lp = clampf(in.p[0], 0, 255) / 256.0, ln = clampf(in.p[1], 0, 255);
  bool osc = mode >= 6 && mode <= 8;
  if (osc) {  // LEN is the number of single-cycle waves in the file, LOOP ST picks one
    double waves = ln < 1 ? 256 : ln, wl = len / waves;
    a = lo + std::min(len - wl, (double)clampf(in.p[0], 0, 255) * wl); b = a + std::max(2.0, wl); la = a; return;
  }
  a = lo + len * st;
  b = ln >= 255 ? hi : a + std::max(16.0, (hi - a) * (ln * ln / 65025.0 * .5 + ln / 255.0 * .5));
  la = lo + len * lp;
  bool loops = (mode >= 2 && mode <= 5);
  if (loops && in.p[0] < 1 && s->loopStart >= 0 && s->loopEnd > s->loopStart && sl == 0 && slice < 0 && ln >= 255) { la = s->loopStart; b = std::min<double>(fr, s->loopEnd + 1); }
  if (loops && ln < 255) { double w = b - a; if (la > 0 && in.p[0] >= 1) { a = std::min(la, hi - w); b = a + w; la = a; } }
  if (la >= b - 2) la = std::max(lo, b - 2);
}
double SamplerVoice::rateFor(const OscIn& in) const {
  int mode = in.ins[18] % 15; double base = (double)s->rate / SR;
  if (mode >= 9) {
    double v = in.ins[17]; if (v < 1) v = 1;
    if (mode <= 11) { double steps = v, sec = steps * 60.0 / (in.bpm * 4.0); return s->frames() / (sec * SR); }  // sample lasts STEPS sixteenths
    return base * in.bpm / v;                                                                              // sample recorded at BPM
  }
  if (mode >= 6) { double a, b, la; int m; region(in, a, b, la, m); return noteHz(in.note) * in.tune * (b - a) / SR; }
  bool sliced = in.ins[19] >= 1;
  double semis = sliced ? in.note - (in.rawNote + 24) : in.note - 60.0;
  return base * std::exp2(semis / 12.0) * in.tune;
}
void SamplerVoice::trigger(const OscIn& in, int sliceFx, bool keepPos) {
  slice = sliceFx; if (!s || s->frames() < 2) { on = false; return; }
  double a, b, la; int m; region(in, a, b, la, m);
  bool osc = m >= 6 && m <= 8;
  if (osc && keepPos && on) return;
  bool rev = m == 1 || m == 3 || m == 5 || m == 7 || m == 10 || m == 13;
  dir = rev ? -1 : 1; pos = rev ? b - 1 : a; on = true; hph = 1; first = true;
}
void SamplerVoice::render(const OscIn& in, float* L, float* R, int n) {
  if (!on || !s || s->frames() < 2) { memset(L, 0, n * 4); memset(R, 0, n * 4); return; }
  double a, b, la; int m; region(in, a, b, la, m);
  double rate = rateFor(in); if (!(rate > 0)) rate = 0; rate = std::min(rate, 64.0);
  bool loop = (m >= 2 && m <= 8) , pp = m == 4 || m == 5 || m == 8 || m == 11 || m == 14;
  if (m == 11 || m == 14) loop = true;
  int fr = s->frames(), c = s->ch; const float* d = s->d.data();
  float deg = in.p[2], dinc = std::exp2(-deg / 255.f * 7.f); bool dg = deg >= 1.f;
  auto at = [&](int i, int k) { i = i < 0 ? 0 : i >= fr ? fr - 1 : i; return d[i * c + (c > 1 ? k : 0)]; };
  double lo = first ? std::min(a, la) : la;
  for (int i = 0; i < n; i++) {
    if (dir > 0 && pos >= b) {
      if (!loop) { on = false; } else if (pp) { dir = -1; pos = std::max(la, 2 * b - pos - 1); first = false; } else { double w = b - la; pos = la + std::fmod(pos - b, std::max(1.0, w)); first = false; }
    } else if (dir < 0 && pos < (loop ? la : a)) {
      double e = loop ? la : a;
      if (!loop) { on = false; } else if (pp) { dir = 1; pos = std::min(b - 1, 2 * e - pos); } else { double w = b - e; pos = b - std::fmod(e - pos, std::max(1.0, w)); if (pos >= b) pos = b - 1e-6; }
    }
    if (!on) { for (; i < n; i++) L[i] = R[i] = 0; return; }
    if (dir > 0 && loop && !first && pos < lo) pos = la;
    float v[2]; int q = (int)pos; float f = (float)(pos - q);
    if (dg) { hph += dinc; if (hph >= 1.f) { hph -= std::floor(hph); hold[0] = at(q, 0); hold[1] = at(q, 1); } v[0] = hold[0]; v[1] = hold[1]; }
    else for (int k = 0; k < 2; k++) {
      if (k && c == 1) { v[1] = v[0]; break; }
      float x0 = at(q - 1, k), x1 = at(q, k), x2 = at(q + 1, k), x3 = at(q + 2, k);
      if (loop && q + 2 >= (int)b && !pp) { int o = (int)(b - la); if (o > 2) { if (q + 1 >= (int)b) x2 = at(q + 1 - o, k); x3 = at(q + 2 - o, k); } }
      float c1 = .5f * (x2 - x0), c2 = x0 - 2.5f * x1 + 2.f * x2 - .5f * x3, c3 = .5f * (x3 - x0) + 1.5f * (x1 - x2);
      v[k] = ((c3 * f + c2) * f + c1) * f + x1;
    }
    float e = 1.f;  // short fade at a hard end so one-shots never click
    if (!loop && dir > 0) { double left = (b - pos) / std::max(rate, 1e-9); if (left < 48) e = (float)(left / 48); }
    L[i] = v[0] * e; R[i] = v[1] * e;
    pos += rate * dir;
  }
}

// ------------------------------------------------------------------ FM SYNTH
// bytes: 18 algo, 19-22 shapes, 23.. ratio/fine, 31.. level/feedback, 39-42 modA, 43-46 modB, 47-50 mod1-4
static float fmWave(int s, float x, float dt, float& ns, float& nf, int clk, Rng& r) {
  x -= std::floor(x);
  switch (s) {
    case 0: return SINT(x);
    case 1: return x < .5f ? SINT(x) : 0.f;
    case 2: return std::fabs(SINT(x));
    case 3: return frac(x * 2) < .5f ? std::fabs(SINT(x)) : 0.f;
    case 4: return x < .5f ? SINT(x * 2) : 0.f;
    case 5: return x < .5f ? std::fabs(SINT(x * 2)) : 0.f;
    case 6: return x < .25f ? 4 * x : x < .75f ? 2 - 4 * x : 4 * x - 4;
    case 7: return 2.f * x - 1.f - polyblep(x, dt);
    case 8: return (x < .5f ? 1.f : -1.f) + polyblep(x, dt) - polyblep(frac(x + .5f), dt);
    case 9: return (x < .25f ? 1.f : -1.f) + polyblep(x, dt) - polyblep(frac(x + .75f), dt);
    case 10: { float w = std::max(.03f, dt * 2); return x < w ? .5f - .5f * SINT(x / w + .25f) : 0.f; }
    case 11: return r.bi();
    case 12: case 13: case 14: { float c = clampf(dt * 8.f, .002f, .9f), w = r.bi(); ns += c * (w - ns); nf += c * (ns - nf); return s == 12 ? ns * 2.f : s == 13 ? w - ns : (ns - nf) * 3.f; }
    case 15: return clk < 48 ? 1.f - clk / 48.f : 0.f;  // CLK: one click per trigger
    default: {
      const int8_t* w = wtWave(s - 16 + 9, 0); if (!w) return 0;
      float q = x * 256.f; int i = (int)q & 255; return lerpf(w[i], w[(i + 1) & 255], q - (int)q) / 127.f; }
  }
}
void FmVoice::render(const OscIn& in, float* L, float* R, int n) {
  const u8* p = in.ins; int algo = p[18] % 12;
  float ratio[4], lev[4], fbk[4], dt[4]; int sh[4];
  for (int o = 0; o < 4; o++) {
    sh[o] = p[19 + o] % 77;
    float ra = p[23 + o * 2] + p[24 + o * 2] / 100.f, lv = 1, fb = 1, pit = in.opPit[o];
    for (int k = 0; k < 2; k++) {
      int m = p[39 + k * 4 + o]; if (m < 1 || m > 16) continue;
      float v = clampf(in.p[(m - 1) & 3], 0, 255) / 255.f;
      switch ((m - 1) >> 2) { case 0: lv *= v; break; case 1: ra += v * 16.f; break; case 2: break; default: fb *= v; }
    }
    ratio[o] = ra; lev[o] = p[31 + o * 2] / 255.f * lv; fbk[o] = p[32 + o * 2] / 255.f * fb;
    dt[o] = clampf(noteHz(in.note + pit) * in.tune * ratio[o] / (SR * 2.f), 0.f, .49f);
  }
  auto op = [&](int o, float pm) {
    float fb = fbk[o] > 0 ? this->fb[o] * fbk[o] * .9f : 0.f;
    float y = fmWave(sh[o], ph[o] + pm + fb, dt[o], ns[o], nf[o], clk[o], rng);
    this->fb[o] = (this->fb[o] + y) * .5f;
    ph[o] += dt[o]; if (ph[o] >= 1.f) ph[o] -= 1.f;
    if (clk[o] < 1000000) clk[o]++;
    return y;
  };
  const float MI = 1.6f;  // full level modulator = 1.6 cycles
  float dl[4]; for (int o = 0; o < 4; o++) dl[o] = (lev[o] - lvl[o]) / (n * 2);
  for (int i = 0; i < n; i++) {
    float o2[2];
    for (int k = 0; k < 2; k++) {
      for (int o = 0; o < 4; o++) lvl[o] += dl[o];
      float mA = lvl[0] * lvl[0] * MI, mB = lvl[1] * lvl[1] * MI, mC = lvl[2] * lvl[2] * MI, cA = lvl[0], cB = lvl[1], cC = lvl[2], cD = lvl[3], a, b, c, y = 0;
      switch (algo) {
        case 0: a = op(0, 0) * mA; b = op(1, a) * mB; c = op(2, b) * mC; y = op(3, c) * cD; break;
        case 1: a = op(0, 0) * mA; b = op(1, 0) * mB; c = op(2, a + b) * mC; y = op(3, c) * cD; break;
        case 2: a = op(0, 0) * mA; b = op(1, a) * mB; c = op(2, 0) * mC; y = op(3, b + c) * cD; break;
        case 3: a = op(0, 0) * mA; b = op(1, a) * mB; c = op(2, a) * mC; y = op(3, b + c) * cD; break;
        case 4: a = op(0, 0) * mA; b = op(1, 0) * mB; c = op(2, 0) * mC; y = op(3, a + b + c) * cD; break;
        case 5: a = op(0, 0) * mA; b = op(1, a) * mB; y = op(2, b) * cC + op(3, 0) * cD; break;
        case 6: a = op(0, 0) * mA; b = op(1, a) * mB; y = op(2, b) * cC + op(3, b) * cD; break;
        case 7: a = op(0, 0) * mA; y = op(1, a) * cB; c = op(2, 0) * mC; y += op(3, c) * cD; break;
        case 8: a = op(0, 0) * mA; y = op(1, a) * cB + op(2, a) * cC + op(3, a) * cD; break;
        case 9: a = op(0, 0) * mA; y = op(1, a) * cB + op(2, a) * cC + op(3, 0) * cD; break;
        case 10: a = op(0, 0) * mA; y = op(1, a) * cB + op(2, 0) * cC + op(3, 0) * cD; break;
        default: y = op(0, 0) * cA + op(1, 0) * cB + op(2, 0) * cC + op(3, 0) * cD; break;
      }
      o2[k] = y;
    }
    L[i] = R[i] = dec.push(o2[0], o2[1]);
  }
  for (int o = 0; o < 4; o++) { lvl[o] = lev[o]; fb[o] = fin(fb[o]); }
}

// --------------------------------------------------------------- HYPERSYNTH
static float hyWave(int s, float x, float dt, float& fb) {
  switch (s) {
    case 0: return 2 * x - 1 - polyblep(x, dt);
    case 1: { float y = 2 * x - 1 - polyblep(x, dt); fb += clampf(dt * 12, .01f, 1.f) * (y - fb); return fb * 1.1f; }
    case 2: { float y = 2 * x - 1 - polyblep(x, dt); fb += clampf(dt * 5, .004f, 1.f) * (y - fb); return fb * 1.4f; }
    case 3: { float y = (x < .5f ? 1.f : -1.f) + polyblep(x, dt) - polyblep(frac(x + .5f), dt); fb += clampf(dt * 10, .01f, 1.f) * (y - fb); return fb * .8f; }
    case 4: return x < .25f ? 4 * x : x < .75f ? 2 - 4 * x : 4 * x - 4;
    case 5: return SINT(x);
    case 6: return (SINT(x) + SINT(x * 2) * .5f + SINT(x * 3) * .33f) * .7f;
    case 7: { float y = SINT(x + fb * .35f); fb = (fb + y) * .5f; return y; }
    case 8: return std::sin(SINT(x) * 3.6f);
    case 9: return SINT(x) * SINT(x * 2.5f + .1f) * 1.2f;
    case 10: return std::max(0.f, SINT(x)) * 2.f - .64f;
    default: return (SINT(x) + .7f * SINT(x * 2) + .4f * SINT(x * 4) + .25f * SINT(x * 6) + .2f * SINT(x * 8)) * .5f;
  }
}
void HyperVoice::render(const OscIn& in, float* L, float* R, int n) {
  float shift = in.p[0], swarm = in.p[1], width = in.p[2] / 255.f, sb = in.p[3];
  float s = swarm / 255.f, t1 = shift <= 128 ? 1.f : 1.f - (shift - 128) / 127.f, t2 = shift >= 128 ? 1.f : shift / 128.f;
  float inc[6][2], pl[6][2], pr[6][2], tg[6]; int cnt = 0;
  // SWARM law: voices 1/4 peak detune at 40/C0, 2/3 fall to -12 at FF (-5 at 80), 5/6 rise to +12 (+7 at 80)
  float wob = std::fabs(SINT(s)) * .35f, split = std::fabs(SINT(s)) * .22f;
  for (int v = 0; v < 6; v++) {
    bool on = (in.chordMask >> v) & 1; if (on) cnt++;
    float off = 0;
    if (v == 1 || v == 2) off = s < .502f ? -5.f * s / .502f : -5.f - 7.f * (s - .502f) / .498f;
    else if (v >= 4) off = s < .502f ? 7.f * s / .502f : 7.f + 5.f * (s - .502f) / .498f;
    else off = v == 0 ? -wob : wob;
    float nt = in.note + in.chordNotes[v] + off * (v == 0 || v == 3 ? 1.f : 1.f);
    float d = split * (1.f + .23f * v);
    inc[v][0] = clampf(noteHz(nt - d) * in.tune / SR, 0, .45f); inc[v][1] = clampf(noteHz(nt + d) * in.tune / SR, 0, .45f);
    tg[v] = on ? (v < 3 ? t1 : t2) : 0.f;
    float p0 = (v & 1 ? .5f : -.5f) * (1.f + v * .2f) * width; p0 = clampf(p0, -1, 1);
    for (int k = 0; k < 2; k++) { float q = clampf(k ? p0 : -p0, -1, 1); pl[v][k] = std::sqrt(.5f * (1 - q)); pr[v][k] = std::sqrt(.5f * (1 + q)); }
  }
  float norm = .5f / std::sqrt((float)std::max(1, cnt));
  float subAmt = std::fabs(sb - 128.f) / 128.f, sinc = noteHz(in.note + (sb < 128 ? -24 : -12)) * in.tune / SR;
  int shp = in.hyperShape % 12;
  for (int i = 0; i < n; i++) {
    float l = 0, r = 0;
    for (int v = 0; v < 6; v++) {
      g[v] += .004f * (tg[v] - g[v]); if (g[v] < .0005f) continue;
      for (int k = 0; k < 2; k++) {
        float y = hyWave(shp, ph[v][k], std::max(inc[v][k], 1e-5f), fb[v][k]) * g[v];
        l += y * pl[v][k]; r += y * pr[v][k];
        ph[v][k] += inc[v][k]; if (ph[v][k] >= 1) ph[v][k] -= 1;
      }
    }
    l *= norm; r *= norm;
    if (subAmt > .004f) { float y = ((sub < .5f ? 1.f : -1.f) + polyblep(sub, sinc) - polyblep(frac(sub + .5f), sinc)) * subAmt * .5f; l += y; r += y; }
    sub += sinc; if (sub >= 1) sub -= 1;
    L[i] = l; R[i] = r;
  }
  for (auto& f : fb) { f[0] = fin(f[0]); f[1] = fin(f[1]); }
}
