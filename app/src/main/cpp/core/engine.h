// Sequencer, voices, modulation, mixer. One Engine renders 48kHz stereo.
#pragma once
#include "effects.h"
#include "synth.h"
#include <atomic>
#include <functional>
#include <map>
#include <mutex>

enum PlayMode { PM_STOP, PM_SONG, PM_CHAIN, PM_PHRASE };
constexpr int SUBS = 8;  // sub-ticks per 24PPQN tick (192 PPQN)

struct MidiMsg { u8 b[3]; u8 n; u8 port; };  // port: 0 midi+usb, 1 midi, 2 usb, 4 control surface
template <class T, int N> struct Ring {      // single producer / single consumer
  T d[N]; std::atomic<u32> w{0}, r{0};
  bool push(const T& v) { u32 a = w.load(std::memory_order_relaxed); if (a - r.load(std::memory_order_acquire) >= (u32)N) return false; d[a % N] = v; w.store(a + 1, std::memory_order_release); return true; }
  bool pop(T& v) { u32 a = r.load(std::memory_order_relaxed); if (a == w.load(std::memory_order_acquire)) return false; v = d[a % N]; r.store(a + 1, std::memory_order_release); return true; }
};

struct ModState { float v = 0, t = 0, ph = 0, rnd = 0, drunk = .5f, start = 0, rel = 0, amtMul = 1, rateMul = 1; int stage = 9; bool held = true; };

struct FxLane {  // remembers the last command of one column for REP/RTO/RND
  u8 cmd = 0xFF; int val = 0; bool rep = false; int step = 0, to = -1;
};
struct TableRun {
  int tbl = -1, tsp = 0, vel = 255; bool fresh = false;
  int pos[3] = {0, 0, 0}, cnt[3] = {0, 0, 0}, tic[3] = {1, 1, 1}, hop[3] = {0, 0, 0}, loops[3] = {0, 0, 0};
  FxLane lane[3];
};

struct Voice {
  int type = IT_NONE, inst = -1; u8 ins[INST_SIZE];
  bool active = false, released = false, fresh = false;
  int rawNote = 36, vel = 100, age = 0;
  float note = 60, target = 60, slideFrom = 60, slideT = 0, slideLen = 0, bend = 0, bendRate = 0, vibS = 0, vibD = 0, vibPh = 0;
  bool arpOn = false; int arp[2] = {0, 0}, arpCnt = 0, arpStep = 0, arpCfg = 1, arpSemi = 0;
  ModState mod[4];
  WavVoice wav; MacroVoice mac; SamplerVoice smp; FmVoice fm; HyperVoice hyp; VoiceFilter filt; Eq3 eq;
  int chord = 0, sliceFx = -1, eqOver = -1; u8 err = 0; float errP = 0, errV[4] = {0, 0, 0, 0};
  float gL = 0, gR = 0, gM = 0, gD = 0, gV = 0, vol = 0;                   // smoothed gains
  float lastL = 0, lastR = 0, resL = 0, resR = 0; bool dezip = false;      // click removal on retrigger
  float killFade = 1; bool killing = false; float peak = 0;
  u8 midiNote[4] = {255, 255, 255, 255}; int midiCh = 0, midiPort = 0, ccSent[10], pgSent = -1, bkSent = -1, bendSent = 8192;
};

struct Track {
  bool on = false; PlayMode mode = PM_STOP;
  int songRow = 0, chainRow = 0, phRow = 0, chain = 0xFF, phrase = 0xFF, tsp = 0, startRow = 0;
  int left = 0, groove = 0, gpos = 0, queue = -1, remix = -1, sng = 0, passes = 0, rowsPlayed = 0; bool first = true, queueStop = false, early = false; int earlyAt = -1;
  u8 pend[9]; int pendT = -1; int kil = -1, off = -1, retT = -1, retP = 0, retV = 0; bool retOnce = false;
  FxLane lane[3]; TableRun tab, aux; int scale = -1, key = 0; Rng rng;
  int lastNote = 36, lastInst = -1, lastVel = 100, midiNote = -1; u16 seen[256];
};

class Engine {
 public:
  Song& s;
  explicit Engine(Song& song);
  std::mutex lock;  // held by the audio callback; take it for structural edits

  void render(float* out, const float* in, int frames);        // realtime entry. in: interleaved stereo or null
  void renderLocked(float* out, const float* in, int frames);

  // transport: callers hold lock
  void playSong(int row, int trackMask = 0xFF, int lastRow = -1, int repeat = 0);
  void playChain(int track, int chain, int row);
  void playPhrase(int track, int phrase, int tsp);
  void cue(int track, int row);
  void cueStop(int track);
  void stop();
  void preview(int track, int inst, int note, int vel);
  void previewOff(int track);
  void previewSample(std::shared_ptr<Sample> smp);
  void previewStop() { pvOn = false; }
  bool playing() const { return anyOn; }
  bool previewing() const { return pvOn; }
  double previewPos() const { return pvPos; }
  void reloadLive();                                             // copies mixer/effect bytes from the song into the live state
  void poke(int inst, int off);                                  // pushes an edited instrument byte to sounding voices
  void resetAll();

  // samples
  std::string root;  // content folder
  std::shared_ptr<Sample> loadSample(const std::string& rel, std::string& err);
  int bindSamples();  // loads every sample the song uses, returns number that failed
  std::shared_ptr<Sample> smp[N_INST];
  std::map<std::string, std::shared_ptr<Sample>> cache;

  void midiIn(const u8* b, int n) { MidiMsg m{{0, 0, 0}, (u8)n, 0}; for (int i = 0; i < n && i < 3; i++) m.b[i] = b[i]; midiQ.push(m); }
  Ring<MidiMsg, 1024> midiOut, midiQ, midiEvt;  // midiEvt: messages forwarded to the ui (record notes, CC learn, keys)

  // live state
  u8 lm[MX_SIZE], lf[FX_SIZE]; float bpm = 120; int songTsp = 0; bool freeze = false; int mixEq = EQ_MIX;
  Track tr[8]; Voice vc[8]; std::atomic<u8> mute{0}, solo{0}; bool joinIdle = false;  // tracks filled in while the song plays start with the next phrase
  bool live = false, anyOn = false, finished = false; int endRow = -1, repeats = 0;
  int globalScale = 0, globalKey = 0; double playSeconds = 0;

  // render options
  bool fxOn[3] = {true, true, true}, limOn = true, eqOn = true, offline = false; int onlyTrack = -1;

  // metering (written by audio, read by ui)
  float mTrk[8][2] = {{0}}, mFx[3][2] = {{0}}, mMix[2] = {0, 0}, mIn[2] = {0, 0}, peakHold = 0; bool clipped = false;
  float mscope[8][2048] = {{0}}; std::atomic<u32> mscopeW{0};  // every track on its own, 12 kHz, silent when muted
  float scope[1024] = {0}; std::atomic<u32> scopeW{0}; int scopeTrack = -1;  // -1 = mix
  float spec[4096] = {0}; std::atomic<u32> specW{0}; int specSrc = -1;        // what the EQ view analyses: 0-7 track, 8 mix, 9-11 sends
  float hist[512][2] = {{0}}; std::atomic<u32> histW{0}; float hPk = 0; int histC = 0;
  std::atomic<float> cpu{0};
  int gateDb = 0; float gateEnv = 0;  // line-in gate, 0 = off
  int metroVol = 0xE0, metroBeats = 0; double metroT = 0; float metroPh = 0, metroAmp = 0;  // count-in clicks

  // recording tap. src: 0 stereo in, 1 left, 2 right, 3 mix, 4.. tracks 1-8
  std::atomic<bool> recOn{false}, recFull{false}; int recSrc = 0; float recVol = 1, recArm = 0, recPeak = 0; bool recArmed = false; std::vector<float> rec; std::atomic<size_t> recN{0};

  bool extSync = false;
  bool audible(int t) const { if (onlyTrack >= 0) return t == onlyTrack; u8 so = solo; return so ? (so >> t) & 1 : !((mute >> t) & 1); }
  int shownNote(int t) const;                  // sounding note or -1
  void applyMap(int typ, int idx, int v);      // mapping write from CC or touch, v 0..255
  void sendMidi(int port, u8 a, u8 b, u8 c, int n);
  float quant(int t, int note, bool usesScale) const;

 private:
  ModFx mfx; DelayFx del; ReverbFx rev; Ott ott; Limiter lim; DjFilter dj; Eq3 eqs[4]; Rng rng;
  double subLeft = 0; u32 subCount = 0; int hzLeft = 0; double clkBudget = 0, clkAge = 1, clkAvg = 0.0208;
  std::shared_ptr<Sample> pv; double pvPos = 0; bool pvOn = false; float trkGain[8];
  double subLen() const { return SR * 60.0 / (bpm * 24.0 * SUBS); }
  void subTick(); void tickTrack(int t); void globalTick(); void joinTracks(int ref); void startTrack(int t);
  void nextRow(int t); bool enterSongRow(int t, int row); bool nextPhrase(int t); void setPhrase(int t, int p);
  void resolveRow(int t, const u8* src, u8* out); void playRow(int t, const u8* src, int sub); void execRow(int t, const u8* r);
  void laneExec(int t, FxLane& ln, u8 c, u8 v, int where, int col); void laneRepeat(int t, FxLane& ln, int where, int col); void doFx(int t, u8 c, int v, int where, int col);
  void tableCols(int t, TableRun& tb, int where, int mask); void advanceTable(int t, TableRun& tb, int where, int mask); void tickTable(int t, TableRun& tb, int where, bool fast); void startTable(int t, TableRun& tb, int tbl, int where, int tic);
  void trigger(int t, int note, int vel, int inst, bool table); void retrig(int t); void release(int t); void kill(int t); void modTrig(Voice& v, int m, float startPhase); void trigEnvs(int src);
  float modValue(Voice& v, int m, float dt); void modulate(int t, float dt, float* md, float& volMul, bool& envEnd);
  void renderVoice(int t, float bus[4][2][BLK], float trk[2][BLK], int n, const float* iL, const float* iR);
  void renderBlock(float* out, int n, const float* in); void sampleTrig(int t, bool keep); void fillOsc(int t, OscIn& o, const float* md);
  void extOn(int t); void extOff(int t); void extCC(int t, int slot, int v); void handleMidi(const MidiMsg& m); void arpTick(Voice& v); void stopTrack(int t); int grooveLen(int t); void checkOn();
};
