// Sound generators. Each renders into stereo float buffers of n <= BLK frames.
#pragma once
#include "braids/macro_oscillator.h"
#include "defs.h"
#include "dsp.h"
#include <memory>
#include <string>
#include <vector>

void wtInit(bool wait);
const int8_t* wtWave(int table, int idx);                         // table = shape number 09..45
bool wtLoadUser(int table, const float* mono, int frames);  // replace a table from a 256 sample/wave file

struct Sample {
  std::string path;
  std::vector<float> d;  // interleaved
  int ch = 1, rate = 44100, bits = 16;
  int loopStart = -1, loopEnd = -1;
  std::vector<int> cues;
  int frames() const { return ch ? (int)d.size() / ch : 0; }
};
bool wavRead(const std::string& path, Sample& s, std::string& err);
bool wavReadMem(const std::vector<u8>& b, Sample& s, std::string& err);
bool wavWrite(const std::string& path, const Sample& s);  // uses s.bits (8/16/24/32f)

// values handed to a generator for one control block
struct OscIn {
  const u8* ins;       // live copy of the instrument bytes
  float note;          // MIDI note, fractional
  float p[4];          // the four type specific parameters after modulation, 0..255
  float opPit[4];      // FM operator pitch offsets after scale quantising (unused here)
  float tune;          // a4 / 440
  float bpm;
  int rawNote;         // sequencer note (0 = C-1) for slices
  int hyperShape;
  float chordNotes[6]; // semitone offsets after scale quantising
  int chordMask;
};

struct WavVoice {
  float tab[257] = {0}, integ[258] = {0};
  double ph = 0; u32 lfsr = 0x7FFF; float nph = 0, nval = 0; u8 key[10]; bool haveKey = false;
  Rng rng;
  void trigger(bool hard) { if (hard) ph = 0; }
  void render(const OscIn& in, float* L, float* R, int n);
  void build(const OscIn& in);
};
struct MacroVoice {
  braids::MacroOscillator osc; int16_t buf[24]; u8 sync[24]; int pos = 24; Decim2 dec; float hold = 0, hph = 1;
  MacroVoice() { osc.Init(); osc.set_shape(braids::MACRO_OSC_SHAPE_CSAW); memset(sync, 0, sizeof sync); }
  void trigger() { osc.Strike(); pos = 24; }
  void render(const OscIn& in, float* L, float* R, int n);
};
struct SamplerVoice {
  const Sample* s = nullptr; double pos = 0; int dir = 1; bool on = false; float hold[2] = {0, 0}, hph = 1; int slice = -1; bool first = true; float lastStart = -1;
  void trigger(const OscIn& in, int sliceFx, bool keepPos);
  void region(const OscIn& in, double& a, double& b, double& la, int& mode) const;
  void render(const OscIn& in, float* L, float* R, int n);
  double rateFor(const OscIn& in) const;
};
struct FmVoice {
  float ph[4] = {0, 0, 0, 0}, fb[4] = {0, 0, 0, 0}, lvl[4] = {0, 0, 0, 0}; float ns[4] = {0, 0, 0, 0}, nf[4] = {0, 0, 0, 0}; int clk[4] = {0, 0, 0, 0}; Decim2 dec; Rng rng;
  void trigger(bool hard) { if (hard) for (auto& p : ph) p = 0; for (auto& c : clk) c = 0; }
  void render(const OscIn& in, float* L, float* R, int n);
};
struct HyperVoice {
  float ph[6][2], sub = 0, fb[6][2], g[6]; Rng rng;
  HyperVoice() { for (int i = 0; i < 6; i++) { ph[i][0] = frac(i * .37f); ph[i][1] = frac(i * .37f + .06f); fb[i][0] = fb[i][1] = 0; g[i] = 0; } }
  void sync(float p) { for (int i = 0; i < 6; i++) ph[i][0] = ph[i][1] = p; sub = p; }
  void render(const OscIn& in, float* L, float* R, int n);
};
