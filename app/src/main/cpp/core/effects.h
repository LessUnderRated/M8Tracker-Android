// Send effects and master bus processing. All process stereo blocks in place.
#pragma once
#include "dsp.h"
#include <vector>

struct ModFx {  // chorus, phaser, flanger, comb
  std::vector<float> buf[2]; int w = 0; float ph = 0, ap[2][8], apb[2] = {0, 0}, dly[2] = {0, 0}, lpz[2] = {0, 0};
  ModFx() { buf[0].assign(8192, 0); buf[1].assign(8192, 0); memset(ap, 0, sizeof ap); }
  void process(int type, float depth, float freq, float width, float* L, float* R, int n);
};
struct DelayFx {  // ping pong
  std::vector<float> buf[2]; int w = 0; float tl = 0, tr = 0;
  DelayFx() { buf[0].assign(1 << 18, 0); buf[1].assign(1 << 18, 0); }
  void clear() { std::fill(buf[0].begin(), buf[0].end(), 0.f); std::fill(buf[1].begin(), buf[1].end(), 0.f); }
  void process(float timeL, float timeR, float fb, float width, float* L, float* R, int n);  // times in samples
};
struct ReverbFx {  // 8 line modulated FDN with input diffusion, shimmer in the feedback path
  std::vector<float> ln[8], df[4], sh; int lw = 0, dw = 0, sw = 0; float lp[8], hp[8], mph = 0, sph = 0, sz = -1, len[8], shOut = 0, shLp = 0;
  ReverbFx();
  void clear();
  void process(float size, float decay, float shimmer, float depth, float freq, float width, bool freeze, float* L, float* R, int n);
};
struct Ott {  // three band upward/downward compressor
  struct Lr { Biquad a, b; void set(int t, float hz) { a.design(t, hz, .7071f, 0); b.design(t, hz, .7071f, 0); } float run(int c, float x) { return b.run(c, a.run(c, x)); } };
  Lr l1, h1, l2, h2; Biquad ap; float env[3] = {0, 0, 0}, gain[3] = {1, 1, 1}; bool init = false;
  void process(float amt, float time, float color, float* L, float* R, int n);
};
struct Limiter {
  float env = 0, gr = 1, autoRel = 0;
  float minGr = 1;  // for metering, reset by reader
  void process(float amt, float atkMs, float relMs, bool autoR, float* L, float* R, int n);
};
struct DjFilter {
  Svf a, b; float cur = 128; bool idle = true;
  void process(float cut, float res, int type, float* L, float* R, int n);
};
