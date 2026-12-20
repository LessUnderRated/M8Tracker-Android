// The 61 scanning wavetables (shapes 09..45). VOX:BRAIDS, HRM:PLAITS01 and
// HRM:PLAITS02 come from Mutable Instruments' MIT licensed ROMs. The rest are
// generated here to match the character their names describe, and can be
// replaced by the user with WaveEdit style 64x256 wav files (see synth.h).
#include "braids/resources.h"
#include "synth.h"
#include <atomic>
#include <memory>
#include <thread>
#include <vector>

const SinTab SINT;
extern const int16_t plaits_waves[192][132];

struct WT { int8_t w[64][256]; };
static WT* bank = nullptr;
static std::atomic<bool> started{false};

static float S(float x) { return SINT(x); }
static float tri(float x) { x = frac(x); return x < .25f ? 4 * x : x < .75f ? 2 - 4 * x : 4 * x - 4; }
static float saw(float x) { return 2 * frac(x + .5f) - 1; }
static float sqr(float x, float d = .5f) { return frac(x) < d ? 1.f : -1.f; }
static float fold(float x) { return tri(x * .25f); }
static float hashf(int a, int b) { uint32_t h = (uint32_t)a * 374761393u + (uint32_t)b * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return ((h ^ (h >> 16)) & 0xFFFFFF) / 8388608.f - 1.f; }
static float vnoise(float x, int seed, int per) { int i = (int)std::floor(x); float f = x - i; f = f * f * (3 - 2 * f); return lerpf(hashf(i % per, seed), hashf((i + 1) % per, seed), f); }

// additive spectra: amplitude of harmonic h (1..48) at scan w
static float amp(int t, float w, int h) {
  float H = (float)h;
  auto peak = [&](float c, float bw) { float d = (H - c) / bw; return std::exp(-d * d); };
  switch (t) {
    case 0x22: return (h % 2 ? 1.f : w) / H * (1 + .6f * S(H * w * .5f));                            // ASYMMTRY
    case 0x23: return peak(1 + w * 22, 1.2f) + .35f / H;                                            // BLEEN
    case 0x24: { float a = 0; for (int k = 1; k <= 32; k *= 2) if (h % k == 0) a += std::pow(.35f + .6f * w, std::log2((float)k) + 1); return a / std::sqrt(H); }  // FRACTAL
    case 0x25: return 1.f / std::pow(H, 4.f - 2.6f * w);                                            // GENTLE
    case 0x26: { float c = w * 15 + 1; int a = (int)c; float f = c - a; return (h == a ? 1 - f : 0) + (h == a + 1 ? f : 0) + (h == 1 ? .4f : 0); }  // HARMONIC
    case 0x27: return (1 + S(H * (.08f + w * .3f))) / (H * .8f + .5f);                               // HYPNOTIC
    case 0x28: { int s = 1 + (int)(w * 8); return h % s == 1 % s ? 1.f / std::sqrt(H) : .08f / H; }  // ITERATIV
    case 0x29: return peak(2 + 14 * w, 3.f) * .8f + 1.f / H * (1 - .5f * w);                          // MICROWAV
    case 0x2C: { float tlt = 1 - std::fabs(2 * w - 1); return std::pow(H, -2.6f + 2.1f * tlt); }      // RISEFALL
    case 0x2D: return (h == 1 || h == 2 || h == 3 || h == 4 || h == 6 || h == 8 || h == 12 || h == 16) ? std::exp(-std::fabs(std::log2(H) - 4 * w) * 1.1f) : 0.f;  // TONAL
    case 0x2E: return peak(1 + 10 * w, 1.3f) + peak(20 - 16 * w, 1.6f) * .7f;                         // TWINE
    case 0x32: { float f1 = 2 + 7 * w, f2 = 18 - 9 * w; return peak(f1, 1.4f) + .6f * peak(f2, 1.8f) + .2f / H; }  // FORMANT
    case 0x39: return std::fabs(S(H * H * (.011f + .05f * w))) / std::pow(H, .7f);                    // RINGS
    case 0x3A: return (h % 2 == 0 || h == 1) ? (.4f + .6f * std::fabs(S(H * .13f + w))) / std::pow(H, .8f - .4f * w) : .05f;  // SHIMMER
    case 0x3B: { float x = hashf(h, (int)(w * 7)), y = hashf(h, (int)(w * 7) + 1); return std::fabs(lerpf(x, y, frac(w * 7))) / std::sqrt(H); }  // SPECTRAL
    case 0x3F: case 0x45: {  // VOCAL, VOXSYNTH: formants a e i o u on a 110Hz fundamental
      static const float F[6][3] = {{730, 1090, 2440}, {530, 1840, 2480}, {270, 2290, 3010}, {570, 840, 2410}, {300, 870, 2240}, {730, 1090, 2440}};
      float p = w * 4.99f; int i = (int)p; float f = p - i, a = 0, f0 = t == 0x3F ? 110.f : 150.f;
      for (int k = 0; k < 3; k++) { float c = lerpf(F[i][k], F[i + 1][k], f) / f0; a += peak(c, t == 0x3F ? 1.1f : 1.9f) * (1.f - .28f * k); }
      return a + .12f / H; }
    default: return 1.f / H;
  }
}
static bool additive(int t) { return (t >= 0x22 && t <= 0x29) || (t >= 0x2C && t <= 0x2E) || t == 0x32 || (t >= 0x39 && t <= 0x3B) || t == 0x3F || t == 0x45; }

// direct waveform functions
static float wave(int t, float w, float x) {
  switch (t) {
    case 0x09: { float q = std::exp2(5.f - 4.2f * w); return std::round(S(x) * q) / q; }                        // CRUSH
    case 0x0A: return fold(S(x) * (1 + 7 * w));                                                                // FOLDING
    case 0x0B: return S(x + w * 1.2f * S(x * 2)) * .7f + .3f * S(x * (1 + (int)(w * 7)));                        // FREQ
    case 0x0C: return S(x) * (1 - w * .6f) + w * .6f * vnoise(x * 48, 3, 48);                                   // FUZZY
    case 0x0D: { float e = std::exp(-8 * w * frac(x)); return S(x) * e + .5f * S(x * 3 + w) * (1 - e); }         // GHOST
    case 0x0E: { int n = 4 + (int)(w * 12); float p = frac(x) * n; int i = (int)p; return hashf(i, n); }         // GRAPHIC
    case 0x0F: { float p = w * 3.99f; float a[5] = {S(x), tri(x), saw(x), sqr(x), S(x)}; int i = (int)p; return lerpf(a[i], a[i + 1], p - i); }  // LFOPLAY
    case 0x10: return S(x + .25f * S(x + w) + .18f * w * S(3 * x));                                             // LIQUID
    case 0x11: { float p = w * 2.99f; float a[4] = {S(x), tri(x) * 1.f, saw(x), sqr(x, .25f)}; int i = (int)p; return lerpf(a[i], a[i + 1], p - i); }  // MORPHING
    case 0x12: return S(x + .6f * w * S(x * 3 + .2f)) * (.7f + .3f * S(x * 5 + w));                              // MYSTIC
    case 0x13: { float p = frac(x); float k = .5f - .46f * w; p = p < k ? p * .5f / k : .5f + (p - k) * .5f / (1 - k); return saw(p) * .6f + S(p) * .5f; }  // STICKY
    case 0x14: return S(x) * .6f + .5f * S(2 * x + w) * w + .3f * S(3 * x - w * 2) * (1 - w);                    // TIDAL
    case 0x15: { float d = .5f - .45f * w; return sqr(x, d) * .5f + S(x) * .5f; }                                // TIDY
    case 0x16: return sat((S(x) + .25f * w) * (1 + 9 * w));                                                     // TUBE
    case 0x17: { float p = frac(x); return std::pow(std::fabs(S(p * .5f)), .3f + 4 * w) * 2 - 1; }               // UMBRELLA
    case 0x18: { float p = frac(x); return S(p * (1 + 7 * w * (1 - p))); }                                       // UNWIND
    case 0x19: return S(x * 1 + .3f * w * saw(x * 4)) * .7f + .3f * sqr(x * 3 + w, .3f) * w;                      // VIRAL
    case 0x1A: { float a = S(x), b = S(x * 2 + .1f), c = S(x * 4 + w); return a + w * b * .8f + w * w * c * .7f; }  // WAVES
    case 0x1B: { float p = frac(x); return std::exp(-p * (2 + 12 * w)) * S(p * (2 + 10 * w)); }                  // DRIP
    case 0x1C: { float p = frac(x); return S(p * 8 * (.4f + w)) * (1 - p) * (.6f + .4f * sqr(x * 2)); }          // FROGGY
    case 0x1D: { float p = frac(x); return S(p + .2f * S(p * 7) * w) * (p < .5f ? 1 : 1 - .7f * w) + .2f * S(11 * p); }  // INSONIC
    case 0x1E: { float p = frac(x) * 2 - 1; float r = std::sqrt(std::max(0.f, 1 - p * p)); return (r * 2 - 1) * (1 - w) + w * S(r * 2); }  // RADIUS
    case 0x1F: { float p = frac(x); return S(p * p * (1 + 11 * w)) * .8f + .25f * vnoise(p * 64, 9, 64) * w; }    // SCRATCH
    case 0x20: { float q = 1 - w * .9f; return S(x) * q + (1 - q) * saw(x) * .8f; }                              // SMOOTH
    case 0x21: return S(x + .35f * S(x + w * 2) * S(w * 3));                                                    // WOBBLE
    case 0x2F: return S(x + .5f * S(7 * x + w) * w) * .8f + .2f * S(13 * x);                                     // ALIEN
    case 0x30: { float p = std::floor(frac(x) * 32) / 32; return S(p * (1 + (int)(w * 6)) + .25f * sqr(p * 8) * w); }  // CYBERNET
    case 0x31: return lerpf(S(x), vnoise(x * (4 + (int)(w * 28)), 21, 4 + (int)(w * 28)), w);                    // DISORDR
    case 0x33: return S(x + (1 + w * 2) * S(x * 2) * .4f + w * S(x * 5) * .3f);                                   // HYPER
    case 0x34: { int n = 3 + (int)(w * 20); return saw(x) * .5f + .5f * tri(x * n) * (1 - frac(x)); }              // JAGGED
    case 0x35: return saw(x) * (1 - w) + w * sqr(x * 2, .3f) * .6f + .4f * S(x * 3) * w;                          // MIXED
    case 0x36: return S(x) * S(x * (1 + w * 8)) * (w > 0 ? 1.f : 1.f);                                            // MULTIPLY
    case 0x37: return S(x + .8f * vnoise(x * 6 + 0, 40, 6) * w) * (1 - .4f * w) + .3f * vnoise(x * 24, 41, 24) * w;  // NOWHERE
    case 0x38: { float p = frac(x * (1 + (int)(w * 5))); return std::fabs(S(p * 1.5f)) * std::exp(-2 * p) * 2 - .6f; }  // PINBALL
    case 0x3C: return S(x * .5f + .5f * S(x + w * .5f)) * S(x + w) + .25f * S(6 * x) * w;                         // SPOOKY
    case 0x3D: { float p = frac(x), k = w * 2; float a = p < .5f ? S(p) : -std::pow(std::fabs(S(p)), 1 + 3 * k); return lerpf(a, sqr(p), w * .6f); }  // TRANSFRM
    case 0x3E: { float p = frac(x); p = p + .48f * w * S(p * 2) * .5f; return tri(p) * .5f + S(p * 3) * .5f * w + .5f * S(p); }  // TWISTED
    case 0x40: return S(x) * .5f + .5f * (S(x * 2 + w) + S(x * 3 + w * 3) + S(x * 5 - w * 2)) * .5f;                // WASHED
    case 0x41: return S(x + .7f * w * S(x + .4f * S(x * 2)));                                                    // WONDER
    case 0x42: { float p = frac(x); return S(p + w * p * (1 - p) * 4) * (.5f + .5f * S(p * .5f)) * 1.6f; }          // WOWEE
    case 0x43: { float p = frac(x); return S((1 + 12 * w) * std::log2(1 + p * 3) * .5f) * (1 - p * .8f); }          // ZAP
    default: return S(x);
  }
}

static void normalise(const float* f, int8_t* out) {
  float mean = 0, pk = 1e-6f;
  for (int i = 0; i < 256; i++) mean += f[i];
  mean /= 256;
  for (int i = 0; i < 256; i++) pk = std::max(pk, std::fabs(f[i] - mean));
  for (int i = 0; i < 256; i++) out[i] = (int8_t)std::lround((f[i] - mean) / pk * 127.f);
}
static void build(int t, WT& o) {
  float f[256];
  for (int s = 0; s < 64; s++) {
    float w = s / 63.f;
    if (t == 0x44) {  // braids ROM waves, 128 samples + guard, unsigned
      const uint8_t* src = braids::wt_waves + (s * 4) * 129;
      for (int i = 0; i < 256; i++) f[i] = (i & 1) ? (src[i / 2] + src[i / 2 + 1]) * .5f - 128.f : src[i / 2] - 128.f;
    } else if (t == 0x2A || t == 0x2B) {  // plaits ROM is stored integrated
      const int16_t* src = plaits_waves[(t - 0x2A) * 64 + s];
      for (int i = 0; i < 256; i++) { int k = i / 2; float a = (float)(src[k + 1] - src[k]), b = (float)(src[k + 2] - src[k + 1]); f[i] = (i & 1) ? (a + b) * .5f : a; }
    } else if (additive(t)) {
      memset(f, 0, sizeof f);
      for (int h = 1; h <= 48; h++) { float a = amp(t, w, h); if (std::fabs(a) < .002f) continue; float ph = (t == 0x3F || t == 0x45) ? 0.f : hashf(h, t) * .12f; for (int i = 0; i < 256; i++) f[i] += a * S(h * i / 256.f + ph); }
    } else {
      for (int i = 0; i < 256; i++) { float a = 0; for (int k = 0; k < 4; k++) a += wave(t, w, (i + k * .25f) / 256.f); f[i] = a; }
    }
    normalise(f, o.w[s]);
  }
}
void wtInit(bool wait) {
  if (started.exchange(true)) return;
  bank = new WT[61]();
  auto job = [] { for (int t = 0; t < 61; t++) build(t + 9, bank[t]); };
  if (wait) job(); else std::thread(job).detach();
}
const int8_t* wtWave(int table, int idx) { return bank ? bank[clampf((float)table - 9, 0, 60) < 0 ? 0 : std::min(std::max(table - 9, 0), 60)].w[idx & 63] : nullptr; }
bool wtLoadUser(int table, const float* mono, int frames) {
  if (!bank || table < 9 || table > 0x45 || frames < 256) return false;
  int waves = std::max(1, std::min(64, frames / 256));
  for (int s = 0; s < 64; s++) {
    float p = waves == 1 ? 0 : s * (waves - 1) / 63.f; int a = (int)p, b = std::min(a + 1, waves - 1); float m = p - a, f[256];
    for (int i = 0; i < 256; i++) f[i] = lerpf(mono[a * 256 + i], mono[b * 256 + i], m);
    normalise(f, bank[table - 9].w[s]);
  }
  return true;
}
