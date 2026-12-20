#include "defs.h"
#include <cstdarg>
#include <cstdio>
std::string fmt(const char* f, ...) { char b[256]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); return b; }
std::string hex2(int v) { return fmt("%02X", v & 255); }
static const char* NN[12] = {"C-", "C#", "D-", "D#", "E-", "F-", "F#", "G-", "G#", "A-", "A#", "B-"};
std::string noteName(int n) { if (n < 0 || n == 0xFF) return "---"; if (n >= 0x80) return "OFF"; return fmt("%s%X", NN[n % 12], n / 12 + 1); }

const char* const WAV_SHAPES[70] = {"PULSE 12%", "PULSE 25%", "PULSE 50%", "PULSE 75%", "SAW", "TRIANGLE", "SINE", "NOISE PITCHED", "NOISE",
  "WT-OSC:CRUSH", "WT-OSC:FOLDING", "WT-OSC:FREQ", "WT-OSC:FUZZY", "WT-OSC:GHOST", "WT-OSC:GRAPHIC", "WT-OSC:LFOPLAY", "WT-OSC:LIQUID", "WT-OSC:MORPHING", "WT-OSC:MYSTIC",
  "WT-OSC:STICKY", "WT-OSC:TIDAL", "WT-OSC:TIDY", "WT-OSC:TUBE", "WT-OSC:UMBRELLA", "WT-OSC:UNWIND", "WT-OSC:VIRAL", "WT-OSC:WAVES", "WT-BNK:DRIP", "WT-BNK:FROGGY", "WT-BNK:INSONIC",
  "WT-BNK:RADIUS", "WT-BNK:SCRATCH", "WT-BNK:SMOOTH", "WT-BNK:WOBBLE", "WT-HRM:ASYMMTRY", "WT-HRM:BLEEN", "WT-HRM:FRACTAL", "WT-HRM:GENTLE", "WT-HRM:HARMONIC", "WT-HRM:HYPNOTIC",
  "WT-HRM:ITERATIV", "WT-HRM:MICROWAV", "WT-HRM:PLAITS01", "WT-HRM:PLAITS02", "WT-HRM:RISEFALL", "WT-HRM:TONAL", "WT-HRM:TWINE", "WT-EFX:ALIEN", "WT-EFX:CYBERNET", "WT-EFX:DISORDR",
  "WT-EFX:FORMANT", "WT-EFX:HYPER", "WT-EFX:JAGGED", "WT-EFX:MIXED", "WT-EFX:MULTIPLY", "WT-EFX:NOWHERE", "WT-EFX:PINBALL", "WT-EFX:RINGS", "WT-EFX:SHIMMER", "WT-EFX:SPECTRAL",
  "WT-EFX:SPOOKY", "WT-EFX:TRANSFRM", "WT-EFX:TWISTED", "WT-EFX:VOCAL", "WT-EFX:WASHED", "WT-EFX:WONDER", "WT-EFX:WOWEE", "WT-EFX:ZAP", "WT-VOX:BRAIDS", "WT-VOX:VOXSYNTH"};
const char* const MACRO_SHAPES[48] = {"CSAW", "MORPH", "SAW SQUARE", "SINE TRIANGLE", "BUZZ", "SQUARE SUB", "SAW SUB", "SQUARE SYNC", "SAW SYNC", "TRIPLE SAW", "TRIPLE SQUARE", "TRIPLE TRIANGLE",
  "TRIPLE SIN", "TRIPLE RING", "SAW SWARM", "SAW COMB", "TOY", "DIGITAL FILTER LP", "DIGITAL FILTER PK", "DIGITAL FILTER BP", "DIGITAL FILTER HP", "VOSIM", "VOWEL", "VOWEL FOF", "HARMONICS", "FM",
  "FEEDBACK FM", "CHAOTIC FEEDBACK FM", "PLUCKED", "BOWED", "BLOWN", "FLUTED", "STRUCK BELL", "STRUCK DRUM", "KICK", "CYMBAL", "SNARE", "WAVETABLES", "WAVE MAP", "WAV LINE", "WAV PARAPHONIC",
  "FILTERED NOISE", "TWIN PEAKS NOISE", "CLOCKED NOISE", "GRANULAR CLOUD", "PARTICLE NOISE", "DIGITAL MOD", "MORSE NOISE"};
const char* const HYPER_SHAPES[12] = {"SAW", "SOFT SAW", "DARK SAW", "SQUARE SOFT", "TRIANGLE", "SINE", "SINE 3X", "SINE FB", "SINE FOLD", "SINE RING", "SINE HALF", "SINE ORGAN"};
const char* const PLAY_MODES[15] = {"FWD", "REV", "FWDLOOP", "REVLOOP", "FWD PP", "REV PP", "OSC", "OSC REV", "OSC PP", "REPITCH", "REP REV", "REP PP", "REP BPM", "BPM REV", "BPM PP"};
const char* const FM_SHAPES[77] = {"SIN", "SW2", "SW3", "SW4", "SW5", "SW6", "TRI", "SAW", "SQR", "PUL", "IMP", "NOI", "NLP", "NHP", "NBP", "CLK", "W09", "W0A", "W0B", "W0C", "W0D", "W0E", "W0F", "W10", "W11", "W12", "W13",
  "W14", "W15", "W16", "W17", "W18", "W19", "W1A", "W1B", "W1C", "W1D", "W1E", "W1F", "W20", "W21", "W22", "W23", "W24", "W25", "W26", "W27", "W28", "W29", "W2A", "W2B", "W2C", "W2D", "W2E", "W2F", "W30", "W31", "W32", "W33",
  "W34", "W35", "W36", "W37", "W38", "W39", "W3A", "W3B", "W3C", "W3D", "W3E", "W3F", "W40", "W41", "W42", "W43", "W44", "W45"};
const char* const FM_ALGOS[12] = {"A>B>C>D", "[A+B]>C>D", "[A>B+C]>D", "[A>B+A>C]>D", "[A+B+C]>D", "[A>B>C]+D", "[A>B>C]+[A>B>D]", "[A>B]+[C>D]", "[A>B]+[A>C]+[A>D]", "[A>B]+[A>C]+D", "[A>B]+C+D", "A+B+C+D"};
const char* const FILTERS[12] = {"OFF", "LOWPASS", "HIGHPAS", "BANDPAS", "BANDSTP", "LP > HP", "ZDF LP", "ZDF HP", "WAV LP", "WAV HP", "WAV BP", "WAV BS"};
const char* const LIMITS[9] = {"CLIP", "SIN", "FOLD", "WRAP", "POST", "POST:AD", "POST:W1", "POST:W2", "POST:W3"};
const char* const MOD_TYPES[6] = {"AHD ENV", "ADSR ENV", "DRUM ENV", "LFO", "TRIG ENV", "TRACKING"};
const char* const LFO_SHAPES[20] = {"TRI", "SIN", "RAMP DN", "RAMP UP", "EXP DN", "EXP UP", "SQU DN", "SQU UP", "RANDOM", "DRUNK", "TRI T", "SIN T", "RAMPD T", "RAMPU T", "EXPD T", "EXPU T", "SQ. D T", "SQ. U T", "RAND T", "DRNK T"};
const char* const LFO_TRIGS[4] = {"FREE", "RETRIG", "HOLD", "ONCE"};
const char* const EQ_TYPES[7] = {"LOWCUT", "LOWSHELF", "BELL", "BANDPASS", "HI.SHELF", "HI.CUT", "ALLPASS"};
const char* const EQ_MODES[5] = {"STEREO", "MID", "SIDE", "LEFT", "RIGHT"};
const char* const MFX_TYPES[4] = {"CHORUS", "PHASER", "FLANGER", "COMB"};
const char* const DJ_TYPES[3] = {"LP/HP", "LP/BS", "BS/HP"};

#define SENDS "SMX", "SDL", "SRV"
#define TAILD "CUTOFF", "RES", "AMP", "PAN", "MOD AMT", "MOD RATE", "MOD BOTH", "MOD BINV"
#define TAILI D_CUT, D_RES, D_AMP, D_PAN, D_MAMT, D_MRATE, D_MBOTH, D_MBINV
static const InstDef DEFS[7] = {
  {"WAVSYNTH", 23, {19, 20, 21, 22}, {"VOL", "PIT", "FIN", "OSC", "SIZ", "MUL", "WRP", "SCN", "FIL", "CUT", "RES", "AMP", "LIM", "PAN", "DRY", SENDS, "SNC", "ERR"},
    {15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, -1, -1},
    {"OFF", "VOLUME", "PITCH", "SIZE", "MULT", "WARP", "SCAN", TAILD}, {D_OFF, D_VOL, D_PIT, D_P1, D_P2, D_P3, D_P4, TAILI}, 15},
  {"MACROSYN", 23, {19, 20, 21, 22}, {"VOL", "PIT", "FIN", "OSC", "TBR", "COL", "DEG", "RED", "FIL", "CUT", "RES", "AMP", "LIM", "PAN", "DRY", SENDS, "TRG", "ERR"},
    {15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, -1, -1},
    {"OFF", "VOLUME", "PITCH", "TIMBRE", "COLOR", "DEGRADE", "REDUX", TAILD}, {D_OFF, D_VOL, D_PIT, D_P1, D_P2, D_P3, D_P4, TAILI}, 15},
  {"SAMPLER", 24, {21, 22, 23, 20}, {"VOL", "PIT", "FIN", "PLY", "STA", "LOP", "LEN", "DEG", "FLT", "CUT", "RES", "AMP", "LIM", "PAN", "DRY", SENDS, "SLI", "ERR"},
    {15, 16, 17, 18, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32, 33, -1, -1},
    {"OFF", "VOLUME", "PITCH", "LOOP ST", "LENGTH", "DEGRADE", TAILD, ""}, {D_OFF, D_VOL, D_PIT, D_P1, D_P2, D_P3, TAILI, 0}, 14},
  {"MIDI OUT", -1, {-1, -1, -1, -1}, {"VOL", "PIT", "MPG", "MPB", "ADD", "CHD", "CCA", "CCB", "CCC", "CCD", "CCE", "CCF", "CCG", "CCH", "CCI", "CCJ", "", "", "", ""},
    {-1, -1, -1, -1, -1, -1, 23, 25, 27, 29, 31, 33, 35, 37, 39, 41, -1, -1, -1, -1},
    {"OFF", "CCA", "CCB", "CCC", "CCD", "CCE", "CCF", "CCG", "CCH", "CCI", "CCJ", "MOD AMT", "MOD RATE", "MOD BOTH", "MOD BINV"},
    {D_OFF, D_CC0, D_CC0 + 1, D_CC0 + 2, D_CC0 + 3, D_CC0 + 4, D_CC0 + 5, D_CC0 + 6, D_CC0 + 7, D_CC0 + 8, D_CC0 + 9, D_MAMT, D_MRATE, D_MBOTH, D_MBINV}, 15},
  {"FMSYNTH", 51, {47, 48, 49, 50}, {"VOL", "PIT", "FIN", "ALG", "FM1", "FM2", "FM3", "FM4", "FIL", "CUT", "RES", "AMP", "LIM", "PAN", "DRY", SENDS, "SNC", "ERR"},
    {15, 16, 17, 18, 47, 48, 49, 50, 51, 52, 53, 54, 55, 56, 57, 58, 59, 60, -1, -1},
    {"OFF", "VOLUME", "PITCH", "MOD1", "MOD2", "MOD3", "MOD4", TAILD}, {D_OFF, D_VOL, D_PIT, D_P1, D_P2, D_P3, D_P4, TAILI}, 15},
  {"HYPERSYN", 30, {26, 27, 28, 29}, {"VOL", "PIT", "FIN", "CRD", "CVO", "SWM", "WID", "SUB", "FIL", "CUT", "RES", "AMP", "LIM", "PAN", "DRY", SENDS, "SNC", "ERR"},
    {15, 16, 17, -1, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, -1, -1},
    {"OFF", "VOLUME", "PITCH", "SHIFT", "SWARM", "WIDTH", "SUBOSC", TAILD}, {D_OFF, D_VOL, D_PIT, D_P1, D_P2, D_P3, D_P4, TAILI}, 15},
  {"EXTERNAL", 31, {-1, -1, -1, -1}, {"VOL", "PIT", "MPB", "MPG", "CCA", "CCB", "CCC", "CCD", "FIL", "CUT", "RES", "AMP", "LIM", "PAN", "DRY", SENDS, "ADD", "CHD"},
    {15, 16, -1, -1, 24, 26, 28, 30, 31, 32, 33, 34, 35, 36, 37, 38, 39, 40, -1, -1},
    {"OFF", "VOLUME", "CUTOFF", "RES", "AMP", "PAN", "CCA", "CCB", "CCC", "CCD", "MOD AMT", "MOD RATE", "MOD BOTH", "MOD BINV", ""},
    {D_OFF, D_VOL, D_CUT, D_RES, D_AMP, D_PAN, D_CC0, D_CC0 + 1, D_CC0 + 2, D_CC0 + 3, D_MAMT, D_MRATE, D_MBOTH, D_MBINV, 0}, 14},
};
const InstDef& instDef(int t) { return DEFS[t < 0 || t > 6 ? 0 : t]; }

static const char* MC[6][5] = {{"EA#", "AT#", "HO#", "DE#", "ET#"}, {"EA#", "AT#", "DE#", "SU#", "ET#"}, {"EA#", "PK#", "BO#", "DE#", "ET#"}, {"LA#", "LO#", "LS#", "LF#", "LT#"}, {"EA#", "AT#", "HO#", "DE#", "ET#"}, {"TA#", "TS#", "TL#", "TH#", "TX#"}};

static const char* FN[F_COUNT] = {"ARP", "CHA", "DEL", "GRV", "HOP", "KIL", "RND", "RNL", "RET", "REP", "RMX", "NTH", "PSL", "PBN", "PVB", "PVX", "SCA", "SCG", "SED", "SNG", "TBL", "THO", "TIC", "TBX", "TPO", "TSP", "OFF",
  "VMV", "XMM", "XMF", "XMW", "XMR", "XDT", "XDF", "XDW", "XDR", "XRS", "XRD", "XRM", "XRF", "XRW", "XRZ", "VMX", "VDE", "VRE", "VT1", "VT2", "VT3", "VT4", "VT5", "VT6", "VT7", "VT8", "DJC", "VIN", "IMX", "IDE", "IRE",
  "VI2", "IM2", "ID2", "IR2", "USB", "DJR", "DJT", "EQM", "EQI", "INS", "RTO", "ARC", "GGR", "NXT", "XRH", "XMT", "OTT", "OTC", "OTI", "MTT"};
const u8 SEQ_ORDER[33] = {F_ARP, F_ARC, F_CHA, F_DEL, F_GRV, F_HOP, F_RND, F_RNL, F_RET, F_REP, F_RTO, F_NTH, F_PSL, F_PBN, F_PVB, F_PVX, F_SCA, F_SCG, F_SED, F_SNG, F_TBL, F_THO, F_TIC, F_TBX, F_TPO, F_TSP, F_GGR, F_RMX, F_INS, F_NXT, F_KIL, F_OFF, F_MTT};
const u8 MIX_ORDER[45] = {F_VMV, F_VMX, F_VDE, F_VRE, F_VIN, F_USB, F_EQI, F_EQM, F_VT1, F_VT1 + 1, F_VT1 + 2, F_VT1 + 3, F_VT1 + 4, F_VT1 + 5, F_VT1 + 6, F_VT1 + 7, F_XMT, F_XMM, F_XMF, F_XMW, F_XMR, F_XDT, F_XDF, F_XDW, F_XDR, F_XRS, F_XRD, F_XRM,
  F_XRF, F_XRW, F_XRH, F_XRZ, F_IMX, F_IDE, F_IRE, F_VI2, F_IM2, F_ID2, F_IR2, F_DJC, F_DJR, F_DJT, F_OTT, F_OTC, F_OTI};

std::string fxName(u8 c, const u8* ins) {
  if (c == F_NONE) return "---";
  if (c < F_COUNT) return FN[c];
  if (c < 0x80) return fmt("?%02X", c);
  int i = c - 0x80;
  if (!ins || ins[0] > 6) return fmt("I%02X", i);
  const InstDef& d = instDef(ins[0]);
  if (i < 18) return d.cmd[i][0] ? std::string(d.cmd[i]) : fmt("I%02X", i);
  if (i < 38) { int m = (i - 18) / 5, k = (i - 18) % 5; std::string s = MC[(ins[I_MOD + m * 6] >> 4) % 6][k]; s[2] = (char)('1' + m); return s; }
  if (i < 40 && d.cmd[i - 20][0]) return d.cmd[i - 20];
  return fmt("I%02X", i);
}

static const char* FH[F_COUNT] = {
  "ARPEGGIO:PLAYS FAST TICK-RATE ARP. 1ST DIGIT:SECOND NOTE. 2ND DIGIT:THIRD", "CHANCE:PROBABILITY OF EVENTS LEFT AND RIGHT OF THIS COMMAND", "DELAY:DELAY ROW BY TICKS", "GROOVE:SET TRACK GROOVE", "HOP:JUMP TO ROW ON NEXT PHRASE. FF STOPS TRACK",
  "KILL:STOP NOTE AFTER TICKS", "RANDOMIZE:RANDOMIZE PREVIOUS FX VALUE IN THIS COLUMN", "RANDOMIZE LEFT:RANDOMIZE COMMAND TO THE LEFT", "RETRIG:1ST DIGIT VOLUME RAMP. 2ND DIGIT TICKS", "REPEAT:REPEAT LAST FX ADDING THIS VALUE EACH STEP",
  "REMIX:SET ROW OF TRACKS TO THE LEFT. 1ST DIGIT TRACKS. 2ND DIGIT ROW", "NTH:TRIGGER ON NTH LOOP LEFT AND RIGHT", "PITCH SLIDE:PORTAMENTO TIME IN TICKS", "PITCH BEND:CONTINUOUS BEND UP OR DOWN", "VIBRATO:SPEED AND DEPTH", "EXTREME VIBRATO:SPEED AND DEPTH",
  "TRACK SCALE:KEY AND SCALE", "GLOBAL SCALE:KEY AND SCALE", "RANDOM SEED:RESET RANDOM VALUES", "SONG HOP:JUMP TO RELATIVE SONG ROW", "TABLE:SET INSTRUMENT TABLE", "TABLE HOP:JUMP TO TABLE ROW", "TABLE TICK RATE", "AUX TABLE:RUN A SECOND TABLE. 00 STOPS IT",
  "TEMPO:SET BPM", "GLOBAL TRANSPOSE", "NOTE OFF:RELEASE NOTE AFTER TICKS", "MIX VOLUME:SET THE MIX VOLUME", "MODFX MOD DEPTH", "MODFX MOD FREQUENCY", "MODFX STEREO WIDTH", "MODFX TO REVERB SEND", "DELAY TIME LEFT AND RIGHT", "DELAY FEEDBACK", "DELAY STEREO WIDTH",
  "DELAY TO REVERB SEND", "REVERB ROOM SIZE", "REVERB DECAY", "REVERB MOD DEPTH", "REVERB MOD FREQUENCY", "REVERB STEREO WIDTH", "REVERB FREEZE:ABOVE 00 FREEZES", "MODFX VOLUME", "DELAY VOLUME", "REVERB VOLUME", "TRACK 1 VOLUME", "TRACK 2 VOLUME", "TRACK 3 VOLUME",
  "TRACK 4 VOLUME", "TRACK 5 VOLUME", "TRACK 6 VOLUME", "TRACK 7 VOLUME", "TRACK 8 VOLUME", "DJ FILTER CUTOFF. 80 IS OFF", "INPUT VOLUME", "INPUT MODFX SEND", "INPUT DELAY SEND", "INPUT REVERB SEND", "INPUT 2 VOLUME", "INPUT 2 MODFX SEND", "INPUT 2 DELAY SEND",
  "INPUT 2 REVERB SEND", "USB INPUT VOLUME", "DJ FILTER RESONANCE", "DJ FILTER TYPE", "MIX EQ BANK", "INSTRUMENT EQ BANK", "INSTRUMENT:CHANGE INSTRUMENT", "REPEAT TO:VALUE WHERE REP STOPS", "ARP CONFIG:MODE AND TICKS", "GLOBAL GROOVE:SET GROOVE OF ALL TRACKS",
  "NEXT TRACK:PLAY INSTRUMENT ON ADJACENT TRACK. DOES NOT WORK ON TRACK 8", "REVERB SHIMMER", "MODFX TYPE", "OTT MIX AMOUNT", "OTT COLOR:DEFAULT 80", "OTT TIME:DEFAULT 80", "MICRO TIMING:1/8 TICK STEPS. 80-FF IS EARLY"};

std::string tickText(int v) { return fmt("%d STEPS %d TICKS", v / 6, v % 6); }
static const char* ARCM[4] = {"UP", "DOWN", "PINGPONG", "RANDOM"};
std::string fxHelp(u8 c, u8 v, const u8* ins, bool tbl, Song& s) {
  if (c == F_NONE) return "";
  int hi = v >> 4, lo = v & 15, sg = (int8_t)v;
  if (c < F_COUNT) switch (c) {
    case F_ARP: return fmt("ARPEGGIO: +%d, +%d SEMITONES", hi, lo);
    case F_ARC: return fmt("ARP CONFIG:%s %d OCT,%d TICKS", ARCM[hi & 3], (hi >> 2) + 1, lo ? lo : 1);
    case F_CHA: return tbl ? fmt("CHANCE:%d%% LEFT", v * 100 / 255) : fmt("CHANCE:%d%% LEFT,%d%% RIGHT", hi * 100 / 15, lo * 100 / 15);
    case F_DEL: case F_KIL: case F_OFF: case F_PSL: return std::string(c == F_DEL ? "DELAY" : c == F_KIL ? "KILL" : c == F_OFF ? "NOTE OFF" : "PITCH SLIDE") + ": " + tickText(v);
    case F_HOP: return tbl ? fmt("HOP TO ROW %X %s", lo, hi ? fmt("%d TIMES", hi).c_str() : "ALWAYS") : v == 0xFF ? std::string("STOP TRACK") : fmt("HOP TO ROW %X OF NEXT PHRASE", lo);
    case F_RET: return lo ? fmt("RETRIG EVERY %d TICKS,VOLUME %+d", lo, hi < 8 ? -hi : hi - 7) : fmt("RETRIG ONCE AFTER %d TICKS", hi);
    case F_NTH: return tbl ? fmt("LEFT 1 OF %d LOOPS,OFFSET %d", hi + 1, lo) : fmt("LEFT 1 OF %d,RIGHT 1 OF %d", hi + 1, lo + 1);
    case F_TPO: return tbl ? fmt("TEMPO %+d", sg) : fmt("TEMPO %d BPM", v);
    case F_TSP: return fmt("TRANSPOSE SONG %+d SEMITONES", sg);
    case F_SNG: return tbl ? std::string("SNG DOES NOT WORK IN TABLES") : fmt("SONG HOP %+d ROWS", sg);
    case F_REP: return v ? fmt("REPEAT: ADD %+d EACH ROW", sg) : std::string("REPEAT: STOPPED");
    case F_SCA: case F_SCG: return fmt("%s SCALE:%s %s", c == F_SCA ? "TRACK" : "GLOBAL", NN[hi % 12], getStr(s.scale(lo) + 26, 16).c_str());
    case F_RMX: return fmt("%d TRACKS LEFT TO ROW %X", hi, lo);
    case F_TIC: return v == 0 ? std::string("TIC:ADVANCE ON EACH TRIGGER") : v == 0xFC ? std::string("TIC:OCTAVE MAP") : v == 0xFD ? std::string("TIC:VELOCITY MAP") : v == 0xFE ? std::string("TIC:NOTE MAP") : v == 0xFF ? std::string("TIC:200HZ") : "TIC:" + tickText(v);
    case F_INS: case F_NXT: return fmt("%s INST %02X %s", c == F_INS ? "SET" : "NEXT TRACK", v & 127, getStr(s.inst(v & 127) + 1, 12).c_str());
    case F_MTT: return fmt("MICRO TIMING %+d/8 TICK", sg);
    case F_XMT: return fmt("MODFX TYPE:%s", MFX_TYPES[v & 3]);
    case F_DJT: return fmt("DJ FILTER TYPE:%s", DJ_TYPES[v % 3]);
    default: return FH[c];
  }
  if (!ins || ins[0] > 6) return "INSTRUMENT COMMAND";
  std::string n = fxName(c, ins);
  int i = c - 0x80;
  if (i == 3) {
    if (ins[0] == IT_WAV) return fmt("OSCILLATOR SHAPE:%s", WAV_SHAPES[v % 70]);
    if (ins[0] == IT_MACRO) return fmt("OSCILLATOR SHAPE:%s", MACRO_SHAPES[v % 48]);
    if (ins[0] == IT_SAMPLER) return fmt("PLAY MODE:%s", PLAY_MODES[v % 15]);
    if (ins[0] == IT_FM) return fmt("ALGORITHM:%s", FM_ALGOS[v % 12]);
    if (ins[0] == IT_HYPER) return fmt("CHORD BANK %X", lo);
  }
  if (n == "VOL") return fmt("VOLUME %+d (RELATIVE)", sg);
  if (n == "PIT") return fmt("PITCH %+d SEMITONES (RELATIVE)", sg);
  if (n == "FIN") return fmt("FINE TUNE %+d/128 (RELATIVE)", sg);
  if (n == "FIL" || n == "FLT") return fmt("FILTER TYPE:%s", FILTERS[v % 12]);
  if (n == "LIM") return fmt("LIMIT TYPE:%s", LIMITS[v % 9]);
  if (n == "SLI") return fmt("PLAY SLICE %d", v & 127);
  if (n == "TRG") return "TRIGGER:ABOVE 00 STRIKES THE MODEL";
  if (n == "ERR") return "ERROR:RANDOMIZE PITCH AND PARAMETERS ON EACH TRIGGER";
  if (n == "SNC") return "OSCILLATOR PHASE POSITION";
  if (i >= 18 && i < 38) {
    int m = (i - 18) / 5, k = (i - 18) % 5, t = (ins[I_MOD + m * 6] >> 4) % 6;
    if (k == 4) return fmt("MOD%d RETRIGGER", m + 1);
    if (t == 3 && k == 1) return fmt("MOD%d SHAPE:%s", m + 1, LFO_SHAPES[v % 20]);
    if (t == 3 && k == 2) return fmt("MOD%d TRIG:%s", m + 1, LFO_TRIGS[v & 3]);
    if (k > 0 && t != 5 && !(t == 1 && k == 3)) return fmt("MOD%d %s:%+d TICKS (RELATIVE)", m + 1, n.c_str(), sg);
    return fmt("MOD%d %s %+d (RELATIVE)", m + 1, n.c_str(), sg);
  }
  static const struct { const char *n, *h; } L[] = {{"SIZ", "SIZE"}, {"MUL", "MULT"}, {"WRP", "WARP"}, {"SCN", "SCAN"}, {"TBR", "TIMBRE"}, {"COL", "COLOR"}, {"DEG", "DEGRADE"}, {"RED", "REDUX"}, {"STA", "SAMPLE START"}, {"LOP", "LOOP START"}, {"LEN", "LENGTH"},
    {"CUT", "FILTER CUTOFF"}, {"RES", "FILTER RESONANCE"}, {"AMP", "AMPLIFY"}, {"PAN", "PAN"}, {"DRY", "DRY VOLUME"}, {"SMX", "MODFX SEND"}, {"SDL", "DELAY SEND"}, {"SRV", "REVERB SEND"}, {"SWM", "SWARM"}, {"CVO", "CHORD VOICE SHIFT"}, {"WID", "STEREO WIDTH"}, {"SUB", "SUB OSCILLATOR"},
    {"FM1", "FM MOD 1"}, {"FM2", "FM MOD 2"}, {"FM3", "FM MOD 3"}, {"FM4", "FM MOD 4"}};
  for (auto& e : L) if (n == e.n) return fmt("%s %+d (RELATIVE)", e.h, sg);
  if (n == "MPG") return fmt("MIDI PROGRAM CHANGE %d", v & 127);
  if (n == "MPB") return fmt("MIDI PITCH BEND %+d", sg);
  if (n == "ADD") return fmt("ADD MIDI NOTE AT +%d", v);
  if (n == "CHD") return fmt("ADD MIDI NOTES +%d,+%d", hi, lo);
  return "MIDI " + n + " VALUE (RELATIVE)";
}
