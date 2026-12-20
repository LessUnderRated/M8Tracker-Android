// Names, FX command numbers and per-instrument parameter layouts.
#pragma once
#include "song.h"
// sequencer + mixer FX numbers as stored in song files
enum Fx : u8 { F_ARP, F_CHA, F_DEL, F_GRV, F_HOP, F_KIL, F_RND, F_RNL, F_RET, F_REP, F_RMX, F_NTH, F_PSL, F_PBN, F_PVB, F_PVX, F_SCA, F_SCG, F_SED, F_SNG,
  F_TBL, F_THO, F_TIC, F_TBX, F_TPO, F_TSP, F_OFF, F_VMV, F_XMM, F_XMF, F_XMW, F_XMR, F_XDT, F_XDF, F_XDW, F_XDR, F_XRS, F_XRD, F_XRM, F_XRF, F_XRW, F_XRZ,
  F_VMX, F_VDE, F_VRE, F_VT1, F_VT8 = F_VT1 + 7, F_DJC, F_VIN, F_IMX, F_IDE, F_IRE, F_VI2, F_IM2, F_ID2, F_IR2, F_USB, F_DJR, F_DJT, F_EQM, F_EQI, F_INS, F_RTO, F_ARC, F_GGR,
  F_NXT, F_XRH, F_XMT, F_OTT, F_OTC, F_OTI, F_MTT, F_COUNT, F_INST = 0x80, F_MODS = 0x92, F_EXTRA = 0xA6, F_NONE = 0xFF };
static_assert(F_DJR == 0x3F && F_MTT == 0x4D, "FX numbering must match the file format");

// canonical modulation destinations
enum Dest : u8 { D_OFF, D_VOL, D_PIT, D_P1, D_P2, D_P3, D_P4, D_CUT, D_RES, D_AMP, D_PAN, D_MAMT, D_MRATE, D_MBOTH, D_MBINV, D_CC0, D_CC9 = D_CC0 + 9, D_COUNT };

struct InstDef {
  const char* name;     // label shown for TYPE
  int tail;             // offset of filter type (then cut res amp lim pan dry mfx del rev), -1 if none
  int p[4];             // offsets of the four type specific modulation targets
  const char* cmd[20];  // FX names for 0x80.. (18) and 0xA6.. (2)
  int cmdOff[20];       // instrument byte each command changes, -1 = special
  const char* dest[15];
  u8 destId[15];
  int nDest;
};
const InstDef& instDef(int type);  // type must be 0..6
extern const char* const WAV_SHAPES[70];
extern const char* const MACRO_SHAPES[48];
extern const char* const HYPER_SHAPES[12];
extern const char* const PLAY_MODES[15];
extern const char* const FM_SHAPES[77];
extern const char* const FM_ALGOS[12];
extern const char* const FILTERS[12];
extern const char* const LIMITS[9];
extern const char* const MOD_TYPES[6];
extern const char* const LFO_SHAPES[20];
extern const char* const LFO_TRIGS[4];
extern const char* const EQ_TYPES[7];
extern const char* const EQ_MODES[5];
extern const char* const MFX_TYPES[4];
extern const char* const DJ_TYPES[3];
std::string fxName(u8 cmd, const u8* ins);  // ins may be null
struct FxInfo { std::string code, name, text, ex; };  // what the command list shows: full name, explanation, example
FxInfo fxInfo(u8 cmd, const u8* ins, bool inTable);
std::string fxHelp(u8 cmd, u8 val, const u8* ins, bool inTable, Song& s);
std::string noteName(int n);
std::string hex2(int v);
std::string fmt(const char* f, ...);
std::string tickText(int v);
extern const u8 SEQ_ORDER[33];
extern const u8 MIX_ORDER[45];
