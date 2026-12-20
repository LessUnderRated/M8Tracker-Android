// Tracker user interface: views, cursor, editing, touch layout.
#pragma once
#include "engine.h"
#include "gfx.h"
#include <thread>

enum Key { K_LEFT, K_UP, K_DOWN, K_RIGHT, K_SHIFT, K_PLAY, K_OPT, K_EDIT, K_COUNT };
enum View { V_SONG, V_CHAIN, V_PHRASE, V_INST, V_TABLE, V_PROJECT, V_GROOVE, V_SCALE, V_MODS, V_POOL, V_MIXER, V_TRACKS, V_FX, // on the map
  V_EQ, V_SCOPE, V_MIDISET, V_MIDIMAP, V_SYSTEM, V_THEME, V_STATS, V_RENDER, V_SAMPLE, V_FILES, V_COUNT };
enum ThemeCol { T_BG, T_EMPTY, T_INFO, T_DEF, T_VAL, T_TITLE, T_PLAY, T_CUR, T_SEL, T_SCOPE, T_LO, T_MID, T_PEAK };

// one user action, processed by running the active view in event mode
struct Act { enum T { NONE, DIR, EDIT_DIR, EDIT_TAP, EDIT_DBL, DEFAULT, COPY, PASTE, OPT_DIR, SLIDE, MAP } t = NONE; int dx = 0, dy = 0; float f = 0; int ctl = 0; bool rep = false; };

struct Clip { int kind = 0, w = 0, h = 0; std::vector<u8> cells; std::vector<u8> kinds; };  // kind 1 song 2 chain 3 grid 4 groove

struct Sys {  // device settings, kept outside songs
  Theme theme; int weight = 1, notePreview = 1, countIn = 0, metroVol = 0xE0, keyDelay = 250, keyRep = 60, gate = 0, haptic = 1, hideTouch = 1, backlight = 0xFF, keepOn = 1, background = 1, autosave = 1; u32 totalSec = 0;
  int lowLatency = 1, input = 0, tut = 0, tutSeen = 0, font = 1, headTop = 0;  // headTop: title and meter beside the camera, waveform below them
   // tut: 1 + the tutorial step to resume
};

struct Platform {  // implemented by the Android shell
  std::function<void(bool)> micOpen;            // start/stop the input stream
  std::function<void(int)> haptic;
  std::function<void(const std::string&)> openImport, share;  // system file pickers
  std::function<void()> settingsChanged, openMidi, openPads;
};

// What the tutorial wants next: a box to point at (logical units), keys to hold, one key to tap n times, or a way to push
struct Coach { std::string act; float x = 0, y = 0, w = 0, h = 0; u32 hold = 0; int tap = -1, n = 1, move = -1; bool info = false; };

class UI {
 public:
  Engine& e; Song& s; Gfx g; Platform pf; Sys sys;
  UI(Engine& e);
  ~UI() { rCancel = true; if (rth.joinable()) rth.join(); }
  void init(const std::string& root);
  void resize(int w, int h, float density, int insL, int insT, int insR, int insB);
  void key(int k, bool down);                   // from pads, keyboards
  void touch(int id, int phase, float x, float y);  // phase 0 down 1 move 2 up 3 cancel
  void releaseAll();
  void frame(double dt);                        // advances timers and builds the vertex list
  bool animating() const;
  Col bg() const { return col(T_BG); }
  void padActive(bool on) { if (on != pad) { pad = on; relayout(); } }
  void openPath(const std::string& abs);        // file handed over by the system
  bool back();                                  // android back. false = leave the app
  void autosave(bool force);
  void goView(int v) { if (v != view) { tipOn = false; hint.clear(); hintT = 0; } if (v == V_THEME && view != V_THEME && view != V_FILES) { thRet = view; thUndo = sys.theme; } if (v == V_TRACKS && view != V_TRACKS) { trkRet = view; cur[v] = trk; } view = v; sel = false; }
  int thRet = V_SYSTEM, thSel = 0, thHsv[3] = {0, 0, 0}; Theme thUndo; u8 thBg[3] = {1, 12, 27};  // color screen: where it was opened from, chosen color, how it was, background before black
  void thRect(int i, float& x, float& y, float& w, float& h) const; void thAct(int i); void thSlide(int s, float v);
  int trkRet = V_SONG;  // where the waveforms were opened from
  void nav(int k) { static const int dx[4] = {-1, 0, 0, 1}, dy[4] = {0, -1, 1, 0}; if (k >= 0 && k < 4 && !dlg && !kbOn && !fxPop && !help && rState != 1) navView(dx[k], dy[k]); }  // right stick
  void message(const std::string& t) { say(t, 3); }
  bool mapShown() const;  // the big map of views
  void tileRect(int i, float& x, float& y, float& w, float& h) const;
  void stickPos(float& x, float& y, float& r) const { x = stX; y = stY; r = stR; }
  bool rendering() const { return rState != 0; }
  void setRender(int a, int b, const std::string& n) { rA = a; rB = b; rName = n; }
  void doBundle() { bundle(); }
  void edit(int inst) { openEditor(inst); }
  int edFrames() const { return ed.frames(); }
  Ring<MidiMsg, 512> lpQ; void padReset();  // launchpad input, filled by the midi thread
  // guided first song, tutorial.cpp
  void offerTutorial(); void tutorialMenu(); void startTutorial(); void tutNext(); void tutAuto(); static int tutCount(); int tut = -1; Coach coach(); bool tutInfo() const; void tutPrimary(); bool tutOver = false; float tutSize = 1; bool tutFresh() const { return tutOk < 0; }
  // explanations of labels, tips.cpp
  const char* tipName(int view, const std::string& label, const char** text) const; bool tipShown() const { return tipOn; } std::string tipTitle() const { return tipHead; } std::vector<std::string>* lblAll = nullptr;
  std::string hovered() const { return view == V_FILES && fcur < (int)ents.size() ? fdir + "/" + ents[fcur].n : ""; } std::string lastRandom() const { return rndLast; } bool randButton(float& x, float& y) const { for (int i = 0; i < nBtn; i++) if (btn[i].key == 102) { x = btn[i].x + btn[i].w / 2; y = btn[i].y + btn[i].h / 2; return true; } return false; }
  bool spot(int key, float& x, float& y) const { for (int i = 0; i < nBtn; i++) if (btn[i].key == key) { x = btn[i].x + btn[i].w / 2; y = btn[i].y + btn[i].h / 2; return true; } return false; }
  // column of the S C P I T row that the letters above and below belong to. Screens that span several columns keep the one you came from
  int mainCol = 0; int miniCol() const { const int h = homeView(); return h <= V_TABLE ? h : h == V_PROJECT ? std::min(mainCol, 1) : h == V_GROOVE || h == V_SCALE ? 2 : h == V_MODS || h == V_POOL ? std::max(mainCol, 3) : mainCol; }
  // the camera hole, in pixels. Waves bend around it like light around a black hole
  void setHole(float x, float y, float r) { holeX = x; holeY = y; holeR = r; } bool headUp() const { return sys.headTop && portrait && narrow; } float topMid() const { return portrait && holeR > 0 ? clampf(holeY, topBand * .4f, topBand * .62f) : topBand * .5f; }  // middle of the strip beside the camera
  float headDy() const { return headUp() ? (topMid() - g.oy) / g.sy - 48.5f : 0; }  // how far the title row moves up, logical
  bool dialogOpen() const { return dlg; } bool pressing() const { return held != 0; } bool latched() const { return latch != 0; } int buttons(int key) const { int n = 0; for (int i = 0; i < nBtn; i++) n += btn[i].key == key; return n; }
  const char* btnLabel(int key, bool& dim);  // what OPT and EDIT do right now, null when it is the usual thing
  bool fxSpot(int i, float& x, float& y) const { if (!fxPop || i >= (int)fxPos.size()) return false; x = fxPos[i].first + 18; y = fxPos[i].second + 7; return true; } int fxAt() const { return fxIdx; } float fxFit = 1; void showFx(int i) { fxIdx = i; } int fxCount() const { return fxPop ? (int)fxList.size() : 0; }
  std::string root;
  int view = V_SONG, trk = 0; int songRow = 0, songTop = 0, chainN = 0, chainRow = 0, chainCol = 0, phN = 0, phRow = 0, phCol = 0, instN = 0, tblN = 0, tblRow = 0, tblCol = 0, grvN = 0, grvRow = 0, sclN = 0;
  bool help = false;

 private:
  // ---- drawing helpers (40x24 cells of 12x14)
  Col col(int i) const { const u8* c = sys.theme.c[i]; return 0xFF000000u | c[0] << 16 | c[1] << 8 | c[2]; }
  // colK spreads the columns of a view so it reaches the right edge. Letters keep their size, only gaps grow
  float colK = 1, headEnd = 0, topBand = 0; float X(float c) const { return 1 + (c - 1) * colK; } static float songCol(int t) { return 4 + t * 3.8f; }
  void T(float c, float r, const std::string& t, Col k) { if (!draw) return; if (r == 3 && headUp()) { headText(X(c) * 12.f, t, k); return; } note(X(c), r, t); g.text(X(c) * 12.f, r * 14.f, t, k); if (r == 3) headEnd = std::max(headEnd, (X(c) + t.size()) * 12.f); }
  // Sentences in the readable font, logical position and width. Key names stand out in keys. Returns the height used, in logical units
  float para(float x, float y, float w, const std::string& t, Col c, float size = 1, Col keys = 0, bool show = true, int* lines = nullptr); float readFit(const std::string& t, float w, float max = 1) const { float q = g.readW(t) / g.sx; return q > w ? std::max(.6f, max * w / q) : max; }
  void readLine(float c, float r, const std::string& t, Col k, float maxW = 456) { g.readD(g.ox + X(c) * 12 * g.sx, g.oy + (r * 14 + 7) * g.sy - g.readLine() * .5f, t, k, readFit(t, maxW)); }
  void title(const std::string& t) { T(1, 3, t, col(T_TITLE)); }
  void brackets(float c, float r, float w); void bar(float c, float r, float wcells, float v, bool bip, bool focus);
  float holeX = 0, holeY = 0, holeR = 0, holePh = 0; double holeT = 0; void headText(float x, const std::string& t, Col k); void waveLine(const float* x, const float* y, int n, float lw, Col k); void drawHole(float level); void headSwap() { sys.headTop = !sys.headTop; sysDirty = true; if (pf.haptic && sys.haptic) pf.haptic(0); }
  // ---- labels on the screen that can be tapped for an explanation
  struct Lbl { float x, r, w; std::string t; }; std::vector<Lbl> lbls; bool tipOn = false; std::string tipHead, tipText, tipCode; float tipX = 0, tipR = 0, tipW = 0; bool tipTap(float lx, float ly); void tipDraw();
  void note(float c, float r, const std::string& t) { if (view == V_FILES || help || dlg || kbOn || fxPop || r < 4.5f || t.empty() || t[0] < 'A' || t[0] > 'Z' || (c >= 33.5f && view != V_EQ && view != V_SCOPE && view != V_SAMPLE && view != V_MIDIMAP) || view == V_TRACKS) return; const char* x; if (tipName(view, t, &x)) lbls.push_back({c * 12, r, t.size() * 12.f, t}); }
  // ---- immediate mode fields
  struct Fld { float c, r, w; }; std::vector<Fld> flds, last; int cur[V_COUNT] = {0}; bool draw = true; Act act; int fid = 0; bool consumed = false; std::string hint; double hintT = 0; u8* focusPtr = nullptr; float focusR = -9, focusC = 0; int wantCur = -1;
  bool F(float c, float r, float w);                                         // registers a field, true if focused
  bool hit(Act::T t) const { return !draw && act.t == t; }
  int num(float c, float r, float w, int v, int lo, int hi, int big, int def);  // returns the edited value
  void byteF(const char* lab, float lc, float c, float r, u8* p, int lo, int hi, int def, const char* const* names = nullptr, int bars = 0, bool bip = false, int big = 16);
  bool button(float c, float r, const std::string& t); void nameF(float c, float r, u8* p, int n, const std::string& label); void label(float c, float r, const std::string& t, bool on) { if (draw && lblAll) lblAll->push_back(t); T(c, r, t, col(on ? T_CUR : T_DEF)); }
  void navFields(int dx, int dy); void edited(u8* p); int fxFor(u8* p); bool mapFor(u8* p, int& typ, int& idx);
  // ---- views
  void run(); void vSong(); void vChain(); void vPhrase(); void vTable(); void vGroove(); void vScale(); void vInst(); void vMods(); void vPool(); void vMixer(); void vFx(); void vTracks(); void vProject(); void vEq(); void vScope(); void vMidiSet(); void vMidiMap(); void vSystem(); void vTheme(); void vStats(); void vRender(); void vSample(); void vFiles();
  void sidePanel(); void scopeLine(); void minimap(); void miniLetters(float x0, float y0, float row); void fxPopup(); void keyboard(); void dialog(); void helpView(); void drawTouch(); void meterV(float x, float y, float w, float h, float v, float& hold);
  void grid(); void gridMove(int dx, int dy); void gridDraw(); bool isGrid() const { return view == V_SONG || view == V_CHAIN || view == V_PHRASE || view == V_TABLE || view == V_GROOVE; }
  // grid data access
  int gCols() const; int gRows() const { return view == V_SONG ? 256 : 16; } int& gr(); int& gc(); int grooveCol = 0; int gKind(int c) const; u8* gCell(int r, int c, int& len); void gClear(int r, int c); int selCol(int c) const;
  void gEdit(int dx, int dy); void gInsert(bool dbl); void gCut(); void gCopy(); void gPaste(); void gClone(); void gInterp(); void gNudge(int dy); void gFill(int dx, int dy); void previewNote();
  // ---- keys
  u32 held = 0, hw = 0, tch = 0, latch = 0; bool editUsed = false, optUsed = false, shiftUsed = false; double now = 0, editT = -9, optT = -9, repT = 0; int optTaps = 0, repKey = -1; int upTaps = 0; double upT = -9, leftT = -9; bool optFirst = false; double playT = 0;
  void press(int k); void releaseK(int k); void dir(int k, bool rep); void doAct(Act a); void setKeys(); void navView(int dx, int dy); void travel(int to); int homeView() const; bool mapOn = false, mapHide = false; double shiftT = -9; int tblWant = -1; void mapDraw(); void mapTap(float x, float y); void playKey(); void toggleMute(int t), toggleSolo(int t);
  bool H_held(int k) const { return (held >> k) & 1; }
  bool sel = false; int selR0 = 0, selC0 = 0, selMode = 0; Clip clip; int cloneStage = 0; std::vector<u8> undoFill; int lastV[8] = {0, 0, 36, 0x64, 0, F_ARP, 0, 0x100}; int cloneSrc = -1, cloneDst = -1; u8 preEdit[3] = {0, 0, 0}; u8* preCell = nullptr; bool trackSel = false, rowSel = false; int fillMode = 0;
  bool muteHold = false, soloHold = false;
  // fx popup
  // the list of commands. fxStick: opened by a double tap, stays open until EDIT uses or OPT cancels
  bool fxStick = false; u8 fxWas[2] = {0xFF, 0}; std::vector<std::pair<float, float>> fxPos; float fxRow = 14; int fxPer() const { return narrow ? 9 : 10; } int fxBuild(); void fxPick(), fxCancel(); bool fxTap(float lx, float ly);
  bool fxPop = false; int fxIdx = 0; std::vector<u8> fxList; std::vector<int> fxGroup; bool poolPick = false; int capFx = -1, capVal = 0;
  // text entry
  bool kbOn = false; std::string kbText, kbLabel; int kbMax = 12, kbX = 0, kbY = 0; std::function<void(const std::string&)> kbDone; bool kbAbc = false; void editText(const std::string& label, const std::string& t, int max, std::function<void(const std::string&)> done);
  // dialogs and messages
  bool dlg = false; std::string dlgText; std::vector<std::string> dlgOpts; int dlgSel = 0; std::function<void(int)> dlgDone; void ask(const std::string& t, std::vector<std::string> opts, std::function<void(int)> done); std::string toast; double toastT = 0; void say(const std::string& t, double sec = 2.5) { toast = t; toastT = sec; }
  // files
  enum FMode { FM_SONG, FM_INST, FM_SAMPLE, FM_SCALE, FM_THEME } fmode = FM_SONG; std::string fdir; struct Ent { std::string n; bool dir; }; std::vector<Ent> ents; int fcur = 0, ftop = 0, fret = V_PROJECT; std::map<std::string, int> fpos; std::string lastDir[5];
  // RAND button of the sample browser: key 102
  std::string rndLast, rndDir, rndIn; std::vector<std::string> rndList; int rndAt = -1; bool rndLay = false; double rndT = -9; bool rndOn() const { return view == V_FILES && fmode == FM_SAMPLE; } bool playWav(const std::string& rel); void randPlay(), randUse(), filePlay();
  void browse(FMode m, int ret); void listDir(const std::string& d, const std::string& select = ""); void fileOpen(); void filePreview(); std::string ext() const; void nextSample(int d);
  void loadSong(const std::string& rel); bool saveSong(const std::string& rel); void saveSongAs(); void bundle(); void loadInst(const std::string& rel, int slot); void saveInst(int slot); void loadSampleInto(const std::string& rel, int slot); std::string abs(const std::string& rel) const { return root + rel; } std::string queuedSong; void newSong(); void clearUnused(bool inst);
  void doSave(const std::string& rel, std::function<bool()> fn);
  std::vector<u8> snap; std::vector<u8> instClip; std::vector<u8> modClip, eqClip, opClip, chordClip; std::vector<u8> tblClip;
  // EQ
  int eqN = EQ_MIX, eqRet = V_MIXER; void openEq(int n, int ret); std::vector<float> specDb; void fft();
  int scopeSel = 0; float zoomDb = 30;
  // sample editor
  Sample ed; std::string edRel; bool edLoaded = false, edDirty = false; std::vector<float> edUndo; int edUndoCh = 1; std::vector<int> edUndoCue; int edA = 0, edB = 0, edSl = 0, edProc = 0, edSrc = 0, edVol = 0xE0, edArm = 0, edPlay = -1, edInst = 0; std::vector<std::pair<float, float>> peaks; int edZoom = 0; double edZoomT = 0; std::string edName; float edPosFrac = -1; int edCount = 0; bool edRecording = false; double recStart = 0;
  void openEditor(int inst); void edPeaks(); void edProcess(int p); void edPush(); void edSave(bool over); void recStartStop(); void edPlayToggle(); int posF(float c, float r, int v, int hi); float edX(int fr) const;
  // render
  int rA = 0, rB = -1, rRep = 0, rMask = 0xFF, rFx = 31, rBits = 16; std::string rName; std::thread rth; std::atomic<int> rState{0}; std::atomic<float> rProg{0}; std::atomic<bool> rCancel{false}; std::string rMsg; std::function<void()> rDone; std::vector<float> rOut;
  void startRender(int a, int b, int mask, int mode, int rep, const std::string& dir);  // mode 0 mix 1 stems 2 to sample
  // settings, misc
  void loadSys(), saveSys(), defaultTheme(); bool sysDirty = false; double asT = 0; std::vector<double> taps; void tap(); double workT = 0;
  void midiEvents(); void recordNote(int note, int vel, bool on); bool mapLearn(int ch, int cc); float holdM[16] = {0};
  // layout + touch
  int W = 0, H = 0, iL = 0, iT = 0, iR = 0, iB = 0; float dens = 3; bool portrait = false, pad = false, narrow = false; static constexpr float STRIP = 24.9f, TOP = 37.f;  // TOP: logical units above the title line that are not shown
  bool wantNarrow() const; struct Btn { float x, y, w, h; int key; const char* lab; } btn[12]; int nBtn = 0; float scrX = 0, scrY = 0, scrW = 0, scrH = 0; struct Ptr { int id = -1; int b = -1; float x0, y0, x, y; bool moved, latchTry; double t; bool onScreen; int sl = -1, v0 = -1; bool slid = false; } ptr[10]; double edAt = -9;  /* v0: the screen where EDIT was touched, if sliding on to OPT may delete there */ void relayout(); static constexpr int STICK = 101; int stickDir = -1; float stX = 0, stY = 0, stR = 0, knX = 0, knY = 0; void stickMove(float x, float y); int btnAt(float x, float y); bool onOpt(float x, float y) const; void touchKeys(); void screenTap(float x, float y); double tapT = -9; float tapX = 0, tapY = 0;
  float scrollAcc = 0; bool hadTip = false; bool fullLay = false;
 public:
  // the waveforms own the whole screen, without buttons or text. The map and the tutorial still need the normal layout
  bool full() const { return view == V_TRACKS && tut < 0 && !mapShown() && !help; } void tracksArea(float& x0, float& y0, float& x1, float& y1) const;
 private:
  static constexpr float TUT_ROWS = 5.3f, TUT_WIDE = 7.2f;  // extra rows for the tutorial card, below the strip and below wide views
  float tabRow() const { return STRIP + 4.75f + (tut >= 0 ? TUT_ROWS : 0); } bool tutLay = false, tutPre = false, tutHold = false; double tutPlay = 0, tutOk = -1; int tutVal = 0, lastPh = 0; std::string tutStr; float tutFxX = -99, tutFxY = 0; Coach lastCoach;
  int tutRow(int t) const; int tutCh(int t), tutPh(int t); bool tutOwn(int t, bool phrase); bool tutDone(); void tutEnter(int i); void tutStop(); void tutResume(); void tutRepair(); bool tutSong() const; void tutTick(double dt); void tutDraw(); bool tutTap(float lx, float ly); void tutCard(float& x, float& y, float& w, float& h, float& bx) const; void gridBox(int r, int c, float& x, float& y, float& w, float& h); int tileOf(int v) const;
  Rng rng; void launchpad(); u8 lpShown[128]; int lpMode = 0, lpTop = 0, lpOct = 2;
};
void loadUserTables(const std::string& root);  // /Wavetables/09.wav .. 45.wav replace the built-in tables
void tutorialSong(Song& s, const std::string& root);  // instruments without notes, demo.cpp
std::string safeName(std::string n);
struct ThemePreset { const char* n; u8 c[13][3]; }; extern const ThemePreset THEMES[8];  // demo.cpp
std::string sentence(const std::string& t);  // turns a capital-letter message into a normal sentence, names and key labels stay as they are
void writeDemo(const std::string& root);  // factory folders, demo song, samples, scales, themes
