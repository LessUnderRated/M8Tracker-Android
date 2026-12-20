#include "effects.h"

static inline float rd(const std::vector<float>& b, int w, float d) {  // linear interpolated delay read, size must be a power of two
  int m = (int)b.size() - 1; int i = (int)d; float f = d - i;
  return lerpf(b[(w - i) & m], b[(w - i - 1) & m], f);
}

void ModFx::process(int type, float depth, float freq, float width, float* L, float* R, int n) {
  float d = depth / 255.f, rate = .03f * std::exp2(freq / 255.f * 8.f), wd = width / 255.f;
  for (int i = 0; i < n; i++) {
    ph += rate / SR; if (ph >= 1) ph -= 1;
    float in[2] = {L[i], R[i]}, out[2];
    for (int c = 0; c < 2; c++) {
      float lfo = SINT(ph + c * .25f), y = 0;
      switch (type) {
        case 1: {  // phaser, 8 stages
          float hz = 180.f * std::exp2((lfo * .5f + .5f) * (1.f + d * 4.5f)), g = std::tan(PI_F * std::min(hz, 16000.f) / SR), a = (g - 1) / (g + 1);
          float x = in[c] + apb[c] * (.35f + .45f * d);
          for (int k = 0; k < 8; k++) { float v = a * x + ap[c][k]; ap[c][k] = x - a * v; x = v; }
          apb[c] = fin(x); y = (in[c] + x) * .7f; break; }
        case 2: {  // flanger
          float t = 24.f + (lfo * .5f + .5f) * (30.f + d * 300.f);
          y = rd(buf[c], w, t); buf[c][w] = in[c] + y * (.45f + d * .4f); y = (in[c] + y) * .75f; break; }
        case 3: {  // comb: depth tunes the comb, rate slowly sweeps it
          float t = SR / (40.f * std::exp2(d * 5.f)) * (1.f + .02f * lfo);
          y = rd(buf[c], w, t); lpz[c] += .55f * (y - lpz[c]); buf[c][w] = in[c] + lpz[c] * .88f; y = y * .6f; break; }
        default: {  // chorus, three taps
          buf[c][w] = in[c];
          for (int k = 0; k < 3; k++) y += rd(buf[c], w, 340.f + k * 170.f + SINT(ph * (1.f + k * .13f) + c * .25f + k * .333f) * (12.f + d * 260.f)) * .5f;
        }
      }
      out[c] = y;
    }
    w = (w + 1) & 8191;
    float m = (out[0] + out[1]) * .5f, s = (out[0] - out[1]) * .5f * wd;
    L[i] = m + s; R[i] = m - s;
  }
}

void DelayFx::process(float tL, float tR, float fb, float width, float* L, float* R, int n) {
  int m = (int)buf[0].size() - 1; float mx = (float)(m - 8);
  tL = clampf(tL, 32, mx); tR = clampf(tR, 32, mx);
  if (tl == 0) { tl = tL; tr = tR; }
  float f = fb / 255.f, wd = width / 255.f;
  for (int i = 0; i < n; i++) {
    tl += .0008f * (tL - tl); tr += .0008f * (tR - tr);
    if (std::fabs(tl - tL) < .5f) tl = tL;
    if (std::fabs(tr - tR) < .5f) tr = tR;
    float a = rd(buf[0], w, tl), b = rd(buf[1], w, tr), in = (L[i] + R[i]) * .5f;
    buf[0][w] = fin(sat(in + b * f * .98f)); buf[1][w] = fin(sat(a * (f < .02f ? 1.f : .98f)));
    w = (w + 1) & m;
    float mid = (a + b) * .5f, s = (a - b) * .5f * wd;
    L[i] = mid + s; R[i] = mid - s;
  }
}

static const float RL[8] = {1487, 1601, 1867, 2053, 2251, 2399, 2617, 2797};
static const int DL[4] = {142, 107, 379, 277};
ReverbFx::ReverbFx() {
  for (auto& l : ln) l.assign(8192, 0);
  for (auto& d : df) d.assign(1024, 0);
  sh.assign(8192, 0); memset(lp, 0, sizeof lp); memset(hp, 0, sizeof hp); memset(len, 0, sizeof len);
}
void ReverbFx::clear() { for (auto& l : ln) std::fill(l.begin(), l.end(), 0.f); for (auto& d : df) std::fill(d.begin(), d.end(), 0.f); std::fill(sh.begin(), sh.end(), 0.f); memset(lp, 0, sizeof lp); memset(hp, 0, sizeof hp); }
void ReverbFx::process(float size, float decay, float shimmer, float depth, float freq, float width, bool freeze, float* L, float* R, int n) {
  float sc = .25f + 1.75f * size / 255.f; if (sz < 0) sz = sc;
  float t60 = .15f * std::exp2(decay / 255.f * 7.2f), md = depth / 255.f * 28.f, mr = .05f * std::exp2(freq / 255.f * 6.f), wd = width / 255.f, shA = shimmer / 255.f * .62f;
  float g[8]; for (int k = 0; k < 8; k++) g[k] = freeze ? 1.f : std::pow(10.f, -3.f * RL[k] * sc / (SR * t60));
  float damp = freeze ? 1.f : .42f + .4f * decay / 255.f;
  for (int i = 0; i < n; i++) {
    sz += .0002f * (sc - sz); mph += mr / SR; if (mph >= 1) mph -= 1;
    float x[2] = {freeze ? 0.f : L[i], freeze ? 0.f : R[i]};
    for (int c = 0; c < 2; c++) for (int k = 0; k < 2; k++) {  // allpass diffusion
      int j = c * 2 + k; auto& d = df[j]; float z = d[(dw - DL[j]) & 1023], v = x[c] - .62f * z; d[dw] = v; x[c] = z + .62f * v;
    }
    dw = (dw + 1) & 1023;
    float y[8], sum = 0;
    for (int k = 0; k < 8; k++) {
      float t = RL[k] * sz + SINT(mph + k * .125f) * md + md + 2; y[k] = rd(ln[k], lw, std::min(t, 8180.f));
      lp[k] += damp * (y[k] - lp[k]); y[k] = lp[k];
      hp[k] += .0012f * (y[k] - hp[k]); if (!freeze) y[k] -= hp[k];
    }
    float oL = (y[0] - y[2] + y[4] - y[6]) * .42f, oR = (y[1] - y[3] + y[5] - y[7]) * .42f;
    float sv = 0;
    if (shA > 0) {  // octave-up: two crossfaded read heads moving at double speed
      sh[sw] = (oL + oR) * .5f; const float W = 4096.f; sph += 1.f / W; if (sph >= 1) sph -= 1;
      float p1 = sph, p2 = frac(sph + .5f);
      sv = rd(sh, sw, (1 - p1) * W + 1) * SINT(p1 * .5f) * SINT(p1 * .5f) + rd(sh, sw, (1 - p2) * W + 1) * SINT(p2 * .5f) * SINT(p2 * .5f);
      shLp += .45f * (sv - shLp); sv = shLp * shA; sw = (sw + 1) & 8191;
    }
    for (int k = 0; k < 8; k++) sum += y[k] * g[k];
    sum *= .25f;  // householder
    for (int k = 0; k < 8; k++) { float v = y[k] * g[k] - sum + (k & 1 ? x[1] : x[0]) * .5f + sv * (k & 2 ? -.5f : .5f); ln[k][lw] = fin(clampf(v, -4.f, 4.f)); }
    lw = (lw + 1) & 8191;
    float m = (oL + oR) * .5f, s = (oL - oR) * .5f * wd; L[i] = m + s; R[i] = m - s;
  }
}

void Ott::process(float amt, float time, float color, float* L, float* R, int n) {
  if (amt < 1) { init = false; return; }
  if (!init) { l1.set(5, 120); h1.set(0, 120); l2.set(5, 2500); h2.set(0, 2500); init = true; }
  float tm = .1f * std::exp2(time / 128.f * 3.3219f), wet = std::min(1.f, amt / 128.f), dry = amt > 128 ? 1.f - (amt - 128) / 127.f : 1.f;
  float atk = 1 - std::exp(-n / (SR * .006f * tm)), rel = 1 - std::exp(-n / (SR * .09f * tm)), col = (color - 128) / 128.f;
  float b[3][2][BLK];
  for (int i = 0; i < n; i++) for (int c = 0; c < 2; c++) {
    float x = c ? R[i] : L[i], lo = l1.run(c, x), r = h1.run(c, x); b[0][c][i] = lo; b[1][c][i] = l2.run(c, r); b[2][c][i] = h2.run(c, r);
  }
  static const float TH[3] = {-20, -24, -26}; float out[2][BLK] = {{0}};
  for (int k = 0; k < 3; k++) {
    float p = 1e-9f; for (int i = 0; i < n; i++) p = std::max(p, std::max(std::fabs(b[k][0][i]), std::fabs(b[k][1][i])));
    env[k] += (p > env[k] ? atk : rel) * (p - env[k]);
    float db = 20 * std::log10(env[k] + 1e-6f), gd = 0;
    if (db > TH[k]) gd = (TH[k] - db) * .85f; else if (db > -70) gd = std::min((TH[k] - 12 - db) * .55f, 24.f), gd = std::max(gd, 0.f); else gd = std::max(0.f, 24.f + (db + 70) * 1.2f);
    gd += k == 0 ? 8.f - col * 7 : k == 2 ? 8.f + col * 7 : 7.f;
    float tg = std::pow(10.f, gd / 20), dg = (tg - gain[k]) / n;
    for (int i = 0; i < n; i++) { gain[k] += dg; out[0][i] += b[k][0][i] * gain[k]; out[1][i] += b[k][1][i] * gain[k]; }
  }
  for (int i = 0; i < n; i++) { L[i] = L[i] * dry * (1 - wet * .5f) + out[0][i] * wet * .6f; R[i] = R[i] * dry * (1 - wet * .5f) + out[1][i] * wet * .6f; }
}

void Limiter::process(float amt, float atkMs, float relMs, bool autoR, float* L, float* R, int n) {
  if (amt < 1) { gr = 1; return; }
  float drive = std::pow(10.f, amt / 255.f * 24.f / 20.f);
  for (int i = 0; i < n; i++) {
    float l = L[i] * drive, r = R[i] * drive, p = std::max(std::fabs(l), std::fabs(r)), want = p > .98f ? .98f / p : 1.f;
    float rms = autoR ? 100.f + 800.f * (1 - gr) : relMs;
    float a = atkMs < .05f ? 1.f : 1 - std::exp(-1.f / (SR * .001f * atkMs)), re = 1 - std::exp(-1.f / (SR * .001f * std::max(rms, 1.f)));
    gr += (want < gr ? a : re) * (want - gr); minGr = std::min(minGr, gr);
    L[i] = l * gr; R[i] = r * gr;
  }
}

void DjFilter::process(float cut, float res, int type, float* L, float* R, int n) {
  if (std::fabs(cut - 128) < 1 && std::fabs(cur - 128) < 1) { if (!idle) { a.reset(); b.reset(); idle = true; } return; }
  idle = false; float q = .75f + res / 255.f * res / 255.f * 8.f;
  for (int i = 0; i < n; i++) {
    cur += .003f * (cut - cur);
    if ((i & 7) == 0) { float lo = 20000.f * std::exp2(-(128 - std::min(cur, 128.f)) / 128.f * 9.2f), hi = 20.f * std::exp2((std::max(cur, 128.f) - 128) / 127.f * 9.3f); a.set(cur < 128 ? lo : hi, q); }
    for (int c = 0; c < 2; c++) {
      float& x = c ? R[i] : L[i]; float lp, bp, hp; a.tick(c, x, lp, bp, hp);
      bool low = cur < 128, stop = (type == 1 && !low) || (type == 2 && low);
      float y = stop ? x - bp * a.k : low ? lp : hp, mix = std::min(1.f, std::fabs(cur - 128) / 4.f);
      x = lerpf(x, y, mix);
    }
  }
}
