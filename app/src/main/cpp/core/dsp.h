// Small DSP building blocks shared by the synths and effects.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
constexpr float SR = 48000.f;
constexpr int BLK = 32;  // control block: modulation runs at 1.5kHz
constexpr float PI_F = 3.14159265358979f;

inline float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
inline float lerpf(float a, float b, float t) { return a + (b - a) * t; }
inline float noteHz(float n) { return 440.f * std::exp2((n - 69.f) / 12.f); }
inline float frac(float x) { return x - std::floor(x); }
inline float sat(float x) { x = clampf(x, -3.f, 3.f); return x * (27.f + x * x) / (27.f + 9.f * x * x); }
inline float fin(float x) { return std::isfinite(x) ? x : 0.f; }

struct Rng {
  uint32_t s = 0x12345678u;
  uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
  float uni() { return (next() >> 8) * (1.f / 16777216.f); }
  float bi() { return uni() * 2.f - 1.f; }
  int range(int n) { return n <= 1 ? 0 : (int)(next() % (uint32_t)n); }
};

// 1024 point sine table, x in cycles
struct SinTab {
  float t[1025];
  SinTab() { for (int i = 0; i <= 1024; i++) t[i] = std::sin(i * 2.f * PI_F / 1024.f); }
  float operator()(float x) const { x -= std::floor(x); float f = x * 1024.f; int i = (int)f; if (i > 1023) i = 1023; return t[i] + (t[i + 1] - t[i]) * (f - i); }
};
extern const SinTab SINT;

// cutoff byte to Hz: 20Hz..20kHz exponential
inline float cutHz(float c) { return 20.f * std::exp2(clampf(c, 0, 255) * (9.9658f / 255.f)); }

// Topology-preserving state variable filter, stereo
struct Svf {
  float a[2] = {0, 0}, b[2] = {0, 0};
  float g = 0.1f, k = 1.f;
  void reset() { a[0] = a[1] = b[0] = b[1] = 0; }
  void set(float hz, float q) { g = std::tan(PI_F * clampf(hz, 10.f, SR * 0.47f) / SR); k = 1.f / q; }
  inline void tick(int ch, float in, float& lp, float& bp, float& hp) {
    float v3 = in - b[ch];
    float a1 = 1.f / (1.f + g * (g + k));
    float v1 = a1 * a[ch] + g * a1 * v3;
    float v2 = b[ch] + g * v1;
    a[ch] = 2.f * v1 - a[ch]; b[ch] = 2.f * v2 - b[ch];
    lp = v2; bp = v1; hp = in - k * v1 - v2;
  }
};

// per-voice multimode filter. types follow the FILTERS table
struct VoiceFilter {
  Svf s; float hz1[2] = {0, 0};
  float cHz = 20000.f, cRes = 0.f;
  bool fresh = true;
  void reset() { s.reset(); hz1[0] = hz1[1] = 0; fresh = true; }
  void process(int type, float cut, float res, float* L, float* R, int n) {
    if (type <= 0 || type > 7) { fresh = true; return; }
    if (fresh) { cHz = cutHz(cut); cRes = res; fresh = false; }
    float tHz = cutHz(cut), dHz = std::pow(std::max(tHz, 1.f) / std::max(cHz, 1.f), 1.f / n), dR = (res - cRes) / n;
    bool zdf = type >= 6;
    float* ch[2] = {L, R};
    for (int i = 0; i < n; i++) {
      cHz *= dHz; cRes += dR;
      if ((i & 3) == 0) {
        float r = clampf(cRes / 255.f, 0.f, 1.f);
        float q = type == 5 ? 0.707f : zdf ? 0.6f + r * r * 24.f : 0.6f + r * r * 14.f;
        s.set(zdf ? cHz * 0.95f : cHz, q);
      }
      for (int c = 0; c < 2; c++) {
        float x = ch[c][i], lp, bp, hp;
        if (zdf) x = sat(x * 1.1f - s.k * 0.f);
        s.tick(c, x, lp, bp, hp);
        if (zdf) { s.a[c] = sat(s.a[c] * 0.5f) * 2.f; }
        float y = x;
        switch (type) {
          case 1: case 6: y = lp; break;
          case 2: case 7: y = hp; break;
          case 3: y = bp * s.k; break;
          case 4: y = x - bp * s.k; break;
          case 5: {  // LP > HP: resonance drives a one pole highpass instead
            float hzc = cutHz(cRes) * 0.5f, a = 1.f - std::exp(-2.f * PI_F * hzc / SR);
            hz1[c] += a * (lp - hz1[c]); y = lp - hz1[c]; break; }
        }
        ch[c][i] = y;
      }
    }
    for (int c = 0; c < 2; c++) { s.a[c] = fin(s.a[c]); s.b[c] = fin(s.b[c]); }
  }
};

// RBJ biquad
struct Biquad {
  float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
  float z1[2] = {0, 0}, z2[2] = {0, 0};
  inline float run(int c, float x) { float y = b0 * x + z1[c]; z1[c] = b1 * x - a1 * y + z2[c]; z2[c] = b2 * x - a2 * y; return y; }
  void design(int type, float hz, float q, float db) {  // types follow EQ_TYPES
    hz = clampf(hz, 15.f, SR * 0.48f);
    float A = std::pow(10.f, db / 40.f), w = 2 * PI_F * hz / SR, cw = std::cos(w), sw = std::sin(w), al = sw / (2 * q), a0 = 1;
    float sA = 2 * std::sqrt(A) * al;
    switch (type) {
      case 0: b0 = (1 + cw) / 2; b1 = -(1 + cw); b2 = b0; a0 = 1 + al; a1 = -2 * cw; a2 = 1 - al; break;
      case 1: b0 = A * ((A + 1) - (A - 1) * cw + sA); b1 = 2 * A * ((A - 1) - (A + 1) * cw); b2 = A * ((A + 1) - (A - 1) * cw - sA);
        a0 = (A + 1) + (A - 1) * cw + sA; a1 = -2 * ((A - 1) + (A + 1) * cw); a2 = (A + 1) + (A - 1) * cw - sA; break;
      case 2: b0 = 1 + al * A; b1 = -2 * cw; b2 = 1 - al * A; a0 = 1 + al / A; a1 = -2 * cw; a2 = 1 - al / A; break;
      case 3: b0 = al; b1 = 0; b2 = -al; a0 = 1 + al; a1 = -2 * cw; a2 = 1 - al; break;
      case 4: b0 = A * ((A + 1) + (A - 1) * cw + sA); b1 = -2 * A * ((A - 1) + (A + 1) * cw); b2 = A * ((A + 1) + (A - 1) * cw - sA);
        a0 = (A + 1) - (A - 1) * cw + sA; a1 = 2 * ((A - 1) - (A + 1) * cw); a2 = (A + 1) - (A - 1) * cw - sA; break;
      case 5: b0 = (1 - cw) / 2; b1 = 1 - cw; b2 = b0; a0 = 1 + al; a1 = -2 * cw; a2 = 1 - al; break;
      default: b0 = 1 - al; b1 = -2 * cw; b2 = 1 + al; a0 = 1 + al; a1 = -2 * cw; a2 = 1 - al; break;
    }
    b0 /= a0; b1 /= a0; b2 /= a0; a1 /= a0; a2 /= a0;
  }
  float mag(float hz) const {
    float w = 2 * PI_F * hz / SR, c1 = std::cos(w), s1 = std::sin(w), c2 = std::cos(2 * w), s2 = std::sin(2 * w);
    float nr = b0 + b1 * c1 + b2 * c2, ni = b1 * s1 + b2 * s2, dr = 1 + a1 * c1 + a2 * c2, di = a1 * s1 + a2 * s2;
    return std::sqrt((nr * nr + ni * ni) / std::max(1e-12f, dr * dr + di * di));
  }
  void reset() { z1[0] = z1[1] = z2[0] = z2[1] = 0; }
};

// three band EQ driven directly by an 18 byte EQ slot
struct Eq3 {
  Biquad b[3]; uint8_t last[18]; bool act[3] = {false, false, false}; bool have = false, any = false;
  static float gainDb(const uint8_t* p) { return (int16_t)(p[3] | (p[4] << 8)) / 100.f; }
  static float freq(const uint8_t* p) { return (float)(p[1] | (p[2] << 8)); }
  static float q(const uint8_t* p) { return 0.707f * std::exp2((p[5] - 50) / 13.f); }
  static bool bandOn(const uint8_t* p) { int t = p[0] & 7; return t == 0 || t == 3 || t == 5 || t == 6 || p[3] || p[4]; }
  void set(const uint8_t* e) {
    if (have && !memcmp(e, last, 18)) return;
    memcpy(last, e, 18); have = true; any = false;
    for (int i = 0; i < 3; i++) { const uint8_t* p = last + i * 6; act[i] = bandOn(p); any |= act[i]; if (act[i]) b[i].design(p[0] & 7, freq(p), q(p), gainDb(p)); }
  }
  void process(float* L, float* R, int n) {
    if (!any) return;
    for (int i = 0; i < 3; i++) {
      if (!act[i]) continue;
      int mode = (last[i * 6] >> 5) & 7; Biquad& q = b[i];
      for (int k = 0; k < n; k++) {
        float l = L[k], r = R[k];
        switch (mode) {
          case 1: { float m = (l + r) * .5f, s = (l - r) * .5f; m = q.run(0, m); L[k] = m + s; R[k] = m - s; break; }
          case 2: { float m = (l + r) * .5f, s = (l - r) * .5f; s = q.run(0, s); L[k] = m + s; R[k] = m - s; break; }
          case 3: L[k] = q.run(0, l); break;
          case 4: R[k] = q.run(1, r); break;
          default: L[k] = q.run(0, l); R[k] = q.run(1, r);
        }
      }
      for (int c = 0; c < 2; c++) { q.z1[c] = fin(q.z1[c]); q.z2[c] = fin(q.z2[c]); }
    }
  }
  void reset() { for (auto& q : b) q.reset(); }
};

// 2:1 halfband decimator used by the 96kHz oscillators
struct Decim2 {
  float z[24] = {0}; int p = 0;
  float push(float x0, float x1) {
    static const float h[6] = {0.31307f, -0.09185f, 0.04321f, -0.02042f, 0.00846f, -0.00247f};
    z[p] = x0; p = (p + 1) % 24; z[p] = x1; p = (p + 1) % 24;
    auto at = [&](int d) { return z[(p - 1 - d + 48) % 24]; };
    float y = 0.5f * at(11);
    for (int i = 0; i < 6; i++) y += h[i] * (at(11 - (2 * i + 1)) + at(11 + (2 * i + 1)));
    return y;
  }
};

inline float polyblep(float t, float dt) {
  if (t < dt) { t /= dt; return t + t - t * t - 1.f; }
  if (t > 1.f - dt) { t = (t - 1.f) / dt; return t * t + t + t + 1.f; }
  return 0.f;
}
// amplitude stage. lim: see LIMITS. amt 0..255
inline float shapeAmp(int lim, float x) {
  switch (lim) {
    case 1: return std::sin(x * PI_F * 0.5f);
    case 2: { float y = x; for (int i = 0; i < 24 && (y > 1.f || y < -1.f); i++) y = y > 1.f ? 2.f - y : -2.f - y; return clampf(y, -1.f, 1.f); }
    case 3: { float y = (x + 1.f) * .5f; return (y - std::floor(y)) * 2.f - 1.f; }
    case 5: return sat(x);
    case 6: return std::sin(sat(x * 0.6f) * PI_F * 1.5f);
    case 7: { float y = sat(x * .5f); return y * (3.f - 4.f * y * y) * (1.f - 0.25f * std::fabs(y)); }
    case 8: { float a = std::fabs(x), y = x / (1.f + a); return clampf(y * 1.6f + 0.35f * std::sin(x * PI_F), -1.f, 1.f); }
    default: return clampf(x, -1.f, 1.f);
  }
}
