// Song data model. The song is held in memory as the raw .m8s v6.5 byte image,
// so files written by real hardware round-trip without losing unknown fields.
#pragma once
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;

enum InstType { IT_WAV = 0, IT_MACRO = 1, IT_SAMPLER = 2, IT_MIDI = 3, IT_FM = 4, IT_HYPER = 5, IT_EXT = 6, IT_NONE = 0xFF };

// file offsets
enum : int {
  O_VERSION = 10, O_DIR = 0x0E, O_TRANSPOSE = 0x8E, O_TEMPO = 0x8F, O_QUANT = 0x93, O_NAME = 0x94,
  O_MIDI = 0xA0, O_KEY = 0xBB, O_MIX = 0xCE, O_GROOVE = 0xEE, O_SONG = 0x2EE, O_PHRASE = 0xAEE,
  O_CHAIN = 0x9A5E, O_TABLE = 0xBA3E, O_INST = 0x13A3E, O_FXSET = 0x1A5C1, O_MAP = 0x1A5FE,
  O_SCALE = 0x1AA7E, O_EQ = 0x1AD5E, O_GPPQ = 0x1B6A6, SONG_SIZE = 0x1B6C6
};

// mixer block offsets relative to O_MIX
enum : int { MX_VOL = 0, MX_LIM = 1, MX_TRK = 2, MX_MFX = 10, MX_DEL = 11, MX_REV = 12, MX_IN1 = 13, MX_IN2 = 14, MX_USB = 15,
  MX_I1M = 16, MX_I1D, MX_I1R, MX_I2M, MX_I2D, MX_I2R, MX_UM, MX_UD, MX_UR, MX_DJF = 25, MX_DJR, MX_DJT, MX_ATK, MX_REL, MX_CLIP, MX_OTT, MX_SIZE = 32 };
// effect block offsets relative to O_FXSET
enum : int { FX_XMM = 0, FX_XMF = 1, FX_XMW = 2, FX_XMR = 3, FX_DTL = 9, FX_DTR = 10, FX_DFB = 11, FX_DW = 12, FX_DR = 13,
  FX_RS = 17, FX_RD = 18, FX_RM = 19, FX_RF = 20, FX_RW = 21, FX_RH = 22, FX_OTI = 23, FX_OTC = 24, FX_MFXT = 25, FX_SIZE = 26 };
// midi settings relative to O_MIDI
enum : int { MS_SYNCIN = 0, MS_TRIN = 1, MS_SYNCOUT = 2, MS_TROUT = 3, MS_RECCH = 4, MS_RECVEL = 5, MS_RECDK = 6, MS_CCCH = 7, MS_CUECH = 8,
  MS_TCH = 9, MS_TINST = 17, MS_PG = 25, MS_MODE = 26 };

// instrument byte offsets (common)
enum : int { I_TYPE = 0, I_NAME = 1, I_TRANSP = 13, I_TIC = 14, I_VOL = 15, I_PIT = 16, I_FIN = 17, I_EQ = 62, I_MOD = 63, I_PATH = 0x57, I_CHORDS = 0x57, INST_SIZE = 215 };

constexpr int N_PHRASE = 255, N_CHAIN = 255, N_INST = 128, N_TABLE = 256, N_GROOVE = 32, N_SCALE = 16, N_EQ = 132, N_MAP = 128;
constexpr int EQ_MIX = 128, EQ_MFX = 129, EQ_DEL = 130, EQ_REV = 131;
constexpr int SCALE_SIZE = 46;

struct Song {
  u8 d[SONG_SIZE];
  // extension data: saved in a trailing chunk that the hardware does not read
  u8 hyperShape[N_INST];
  u8 rowMark[256];
  u8 chainMark[256];
  u32 workSeconds;
  u8 ctrlSurface, defGroove, defScale, pad;

  Song() { clear(); }
  void clear();
  u8* row(int r) { return d + O_SONG + r * 8; }
  u8* chain(int c, int r = 0) { return d + O_CHAIN + c * 32 + r * 2; }
  u8* phrase(int p, int r = 0) { return d + O_PHRASE + p * 144 + r * 9; }
  u8* table(int t, int r = 0) { return d + O_TABLE + t * 128 + r * 8; }
  u8* inst(int i) { return d + O_INST + i * INST_SIZE; }
  u8* groove(int g) { return d + O_GROOVE + g * 16; }
  u8* scale(int s) { return d + O_SCALE + s * SCALE_SIZE; }
  u8* eq(int e) { return d + O_EQ + e * 18; }
  u8* map(int m) { return d + O_MAP + m * 9; }
  u8* mix() { return d + O_MIX; }
  u8* fx() { return d + O_FXSET; }
  u8* midi() { return d + O_MIDI; }
  float tempo() const { float f; memcpy(&f, d + O_TEMPO, 4); return (f >= 10 && f <= 999) ? f : 120.f; }
  void setTempo(float f) { memcpy(d + O_TEMPO, &f, 4); }
  int groovePPQ(int g) const { static const int t[4] = {24, 48, 96, 192}; return t[d[O_GPPQ + g] & 3]; }

  bool chainEmpty(int c);
  bool phraseEmpty(int p);
  bool chainHasNotes(int c);
  bool tableEmpty(int t);
  int freeChain(int from = 0), freePhrase(int from = 0), freeInst(int from = 0), freeTable(int from = 128), freeGroove(int from = 1), freeEq(int from = 0);
  void clearInst(int i), clearTable(int t), clearPhrase(int p), clearChain(int c), clearEq(int e), clearScale(int s);
  bool eqDefault(int e);
};

std::string getStr(const u8* p, int n);
void putStr(u8* p, int n, const std::string& s, u8 pad = 0);
void initInstrument(u8* ins, int type);  // sets per-type defaults, keeps name

// file io. Errors are returned as text, empty = ok.
std::string songFromBytes(Song& s, const std::vector<u8>& b);
std::vector<u8> songToBytes(Song& s);
std::string instFromBytes(Song& s, int slot, const std::vector<u8>& b);
std::vector<u8> instToBytes(Song& s, int slot);
std::string scaleFromBytes(Song& s, int slot, const std::vector<u8>& b);
std::vector<u8> scaleToBytes(Song& s, int slot);
struct Theme { u8 c[13][3]; };
std::string themeFromBytes(Theme& t, const std::vector<u8>& b);
std::vector<u8> themeToBytes(const Theme& t);
bool readFile(const std::string& path, std::vector<u8>& out);
bool writeFile(const std::string& path, const std::vector<u8>& b);
