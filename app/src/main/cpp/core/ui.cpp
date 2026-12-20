// Input handling, grids (song, chain, phrase, table, groove), shared chrome, touch layout.
#include "ui.h"
#include <algorithm>
#include <cstdio>
#include <filesystem>
namespace fs = std::filesystem;

// grid columns, spread over the full width
static const float DLG_R_ = 10.5f, DLG_H_ = 2.5f;  // first button row and height of a question, for touch and drawing
static const float PHC[9] = {3, 7.4f, 10.8f, 14.2f, 17.2f, 20.9f, 23.9f, 27.6f, 30.6f}, TBC[8] = {3, 7.2f, 11.8f, 14.8f, 19.7f, 22.7f, 27.6f, 30.6f};
UI::UI(Engine& en) : e(en), s(en.s) { defaultTheme(); padReset(); }
void UI::defaultTheme() {
  static const u8 d[13][3] = {{1, 12, 27}, {20, 36, 54}, {62, 82, 100}, {88, 110, 130}, {206, 217, 232}, {150, 236, 172}, {47, 240, 186}, {40, 216, 220}, {40, 216, 170}, {70, 205, 215}, {98, 255, 204}, {203, 254, 0}, {250, 60, 10}};
  memcpy(sys.theme.c, d, 39);
}

void UI::init(const std::string& r) {
  root = r; e.root = r; rng.s = 0x55AA1234; loadSys(); writeDemo(root);
  lastDir[FM_SONG] = "/Songs"; lastDir[FM_INST] = "/Instruments"; lastDir[FM_SAMPLE] = "/Samples"; lastDir[FM_SCALE] = "/Scales"; lastDir[FM_THEME] = "/Themes";
  std::vector<u8> b;
  if (readFile(abs("/System/AUTOSAVE.m8s"), b) && songFromBytes(s, b).empty()) { std::lock_guard<std::mutex> l(e.lock); int bad = e.bindSamples(); e.resetAll(); if (bad) say(fmt("%d SAMPLES FAILED TO LOAD", bad)); }
  else loadSong("/Songs/DEMOS/FIRSTLIGHT.m8s");
  e.gateDb = sys.gate; e.metroVol = sys.metroVol; tutResume();
}

// ------------------------------------------------------------------ layout
void UI::resize(int w, int h, float d, int l, int t, int r, int b) { W = w; H = h; dens = d; iL = l; iT = t; iR = r; iB = b; relayout(); }
// Wide screens need all 40 columns. In portrait the other views give up the side column, which moves
// into a strip below, so their text can be larger.
bool UI::wantNarrow() const { return portrait && !(view == V_EQ || view == V_FILES || view == V_SAMPLE || view == V_MIDIMAP || view == V_SCOPE || view == V_TRACKS || view == V_THEME || dlg || kbOn || help || rState == 1); }
void UI::relayout() {
  if (W < 10) return; portrait = H > W; nBtn = 0; fullLay = full(); rndLay = rndOn(); bool ctl = !(pad && sys.hideTouch) && !fullLay, nw = wantNarrow(); tutLay = tut >= 0; if (nw != narrow) { narrow = nw; std::swap(g.at, g.spare); }
  auto add = [&](float x, float y, float w, float h, int k, const char* lab) { btn[nBtn++] = {x, y, w, h, k, lab}; };
  const float LX = narrow ? 5.f : 4.f, LW = narrow ? 392.f : 469.f, LH = (narrow ? (tabRow() + 2.75f) * 14 : tutLay ? 331 + TUT_WIDE * 14 : 330.f) - TOP;  // logical area that must be visible
  float mx0, my0, mw, mh, big;  // device area for the display
  if (!portrait) {
    // controls use the physical edges: a camera hole there falls between the buttons. A bigger notch is respected.
    float nl = iL > W * .06f ? (float)iL : 0, nr = iR > W * .06f ? (float)iR : 0, m = 3 * dens, side = ctl ? clampf(W * .168f, 92 * dens, 190 * dens) : m; mx0 = nl + side; mw = W - nl - nr - side * 2; my0 = iT + m; mh = H - iT - iB - m * 2;
    if (ctl) {
      float p = 2 * dens, w = side - p * 2, u = w / 3, y = iT + H * .035f, v = (H - iT - iB) * .205f, x = nl + p, rx = W - nr - side + p, sy2 = y + v * 3 + H * .03f, sh = (H - iB) - sy2 - H * .035f;
      add(x - p, y, w + p * 2, v * 3, STICK, ""); (void)u; stR = std::min(w, v * 3) * .48f; stX = x + w * .5f; stY = y + v * 1.5f; add(x, sy2, w, sh, K_SHIFT, "SHIFT");
      add(rx, y, w / 2, v * 1.5f, K_OPT, "OPT"); add(rx + w / 2, y, w / 2, v * 1.5f, K_EDIT, "EDIT"); add(rx, y + v * 1.5f, w, v * 1.5f, K_PLAY, "PLAY"); add(rx, sy2, w * .74f, sh, rndLay ? 102 : (int)K_SHIFT, rndLay ? "RAND" : "SHIFT"); add(rx + w * .76f, sy2 + sh * .35f, w * .24f + p, sh * .65f + H * .035f, 100, "?");
    }
    big = dens * .92f;
  } else {
    float m = 2 * dens, ch = 0; mx0 = (float)iL; mw = (float)(W - iL - iR); my0 = std::max((float)iT, 30 * dens) + m; topBand = my0;
    if (ctl) {
      float p = 8 * dens, u = std::min(mw * .163f, H * .083f), x = iL + p, rw = mw * .5f - p, rx = iL + mw - p - rw, sh = u * .95f, gap = std::max((float)iB + 8 * dens, 40 * dens); ch = u * 3 + sh + 8 * dens + gap; float y = H - ch;  // gap: free strip for the swipe that leaves the app
      add(x - p, y, u * 3 + p, u * 3, STICK, ""); stR = u * 1.44f; stX = x + u * 1.5f; stY = y + u * 1.5f; float sy2 = y + 3 * u + 8 * dens;
      add(rx, y, rw / 2, u * 1.5f, K_OPT, "OPT"); add(rx + rw / 2, y, rw / 2, u * 1.5f, K_EDIT, "EDIT"); add(rx, y + u * 1.5f, rw, u * 1.5f, K_PLAY, "PLAY"); const float sw = rx + rw * .74f - x; add(x, sy2, rndLay ? sw * .56f : sw, sh, K_SHIFT, "SHIFT"); add(rx + rw * .76f, sy2, rw * .24f, sh, 100, "?"); if (rndLay) add(x + sw * .58f, sy2, sw * .42f, sh, 102, "RAND"); ch += 6 * dens;
    }
    mh = H - my0 - std::max(ch, (float)iB + m); big = dens * .92f;
  }
  // fill the area, but never stretch one direction so far that it looks wrong
  float fx = mw / LW, fy = mh / LH; g.sx = std::min(fx, fy * 1.18f); g.sy = std::min(fy, fx * (narrow ? 1.5f : portrait ? 2.05f : 1.6f)); scrW = LW * g.sx; scrH = LH * g.sy; scrX = mx0 + (mw - scrW) * .5f; scrY = my0 + (portrait ? 0 : (mh - scrH) * .5f); g.ox = scrX - LX * g.sx; g.oy = scrY - TOP * g.sy;
  static const float WT[3] = {.72f, 1.f, 1.5f}; g.at.build(std::min(g.sx, g.sy * 1.15f), std::min(g.sy, g.sx * 1.18f), big, sys.font ? 0.f : WT[std::min(2, std::max(0, sys.weight))], std::floor(15.5f * dens + .5f));
}
bool UI::onOpt(float x, float y) const { for (int i = 0; i < nBtn; i++) if (btn[i].key == K_OPT) return x >= btn[i].x && x < btn[i].x + btn[i].w * .88f && y >= btn[i].y - btn[i].h * .15f && y < btn[i].y + btn[i].h * 1.15f; return false; }  // a little inside, so a thumb resting on the edge of EDIT does nothing
int UI::btnAt(float x, float y) { for (int i = nBtn - 1; i >= 0; i--) if (x >= btn[i].x && x < btn[i].x + btn[i].w && y >= btn[i].y && y < btn[i].y + btn[i].h) return i; return -1; }
void UI::touchKeys() {
  u32 k = 0; bool st = false; for (auto& p : ptr) if (p.id >= 0 && p.b >= 0) { int q = btn[p.b].key; if (q < 8) k |= 1u << q; else if (q == STICK) st = true; if (p.slid) k |= 1u << K_OPT; }
  if (!st) { stickDir = -1; knX = knY = 0; } else if (stickDir >= 0) k |= 1u << stickDir; tch = k; setKeys();
}
// Virtual stick: the centre is fixed, the push locks to one of four directions. Leaving the rest zone and
// changing axis both need a clear movement, so a thumb that wobbles or pushes diagonally stays put.
void UI::stickMove(float x, float y) {
  float dx = (x - stX) / stR, dy = (y - stY) / stR, ax = std::fabs(dx), ay = std::fabs(dy), m = std::max(ax, ay); int d = stickDir;
  if (m < (d < 0 ? .30f : .20f)) d = -1;
  else { bool hor = d < 0 ? ax >= ay : d == K_LEFT || d == K_RIGHT ? ax * 1.35f >= ay : ax > ay * 1.35f; d = hor ? (dx < 0 ? K_LEFT : K_RIGHT) : (dy < 0 ? K_UP : K_DOWN); }
  knX = clampf(dx, -.62f, .62f); knY = clampf(dy, -.62f, .62f); if (d >= 0) { if (d == K_LEFT || d == K_RIGHT) knY *= .15f; else knX *= .15f; }
  if (d != stickDir) { stickDir = d; if (d >= 0 && pf.haptic && sys.haptic) pf.haptic(0); touchKeys(); }
}
void UI::touch(int id, int phase, float x, float y) {
  if (pad && sys.hideTouch && phase == 0) { pad = false; relayout(); return; }  // touching the screen brings the buttons back
  Ptr* p = nullptr; for (auto& q : ptr) if (q.id == id) p = &q;
  if (phase == 0) {
    if (!p) for (auto& q : ptr) if (q.id < 0) { p = &q; break; } if (!p) return;
    bool had = tipOn; hadTip = had; tipOn = false; *p = Ptr(); p->id = id; p->x0 = p->x = x; p->y0 = p->y = y; p->t = now; p->moved = p->latchTry = false; p->b = btnAt(x, y); p->onScreen = !had && p->b < 0 && x >= scrX && x < scrX + scrW && y >= scrY - 4 && y < scrY + scrH + 4;
    if (p->onScreen && view == V_THEME && !dlg && !kbOn && !help && !mapShown() && tut < 0) for (int i = 22; i < 25; i++) { float x0, y0, w, h, lx = (x - g.ox) / g.sx, ly = (y - g.oy) / g.sy; thRect(i, x0, y0, w, h); if (lx >= x0 - 12 && lx < x0 + w + 12 && ly >= y0 - 2 && ly < y0 + h + 3) { p->sl = i - 22; cur[view] = i; thSlide(p->sl, (lx - x0) / w); return; } }
    if (p->b >= 0) {
      int k = btn[p->b].key; if (k == STICK) { stickMove(x, y); return; } if (pf.haptic && sys.haptic) pf.haptic(0);
      if (k == 102) { p->b = -1; if (help || dlg || kbOn || !rndOn()) return; if (H_held(K_SHIFT)) { shiftUsed = true; randUse(); } else randPlay(); return; }
      if (k == 100) { help = !help; p->b = -1; return; }
      if (k == K_EDIT && !dlg && !kbOn && !fxPop && !help && !mapOn && !tutInfo() && !H_held(K_SHIFT) && !H_held(K_OPT)) p->v0 = view;
      if (k < 8 && (latch >> k) & 1) { latch &= ~(1u << k); p->latchTry = true; }
      touchKeys();
    }
    return;
  }
  if (p && p->sl >= 0) { if (phase == 1) { float x0, y0, w, h; thRect(22 + p->sl, x0, y0, w, h); thSlide(p->sl, ((x - g.ox) / g.sx - x0) / w); } else { p->id = -1; p->sl = -1; sysDirty = true; } return; }  // dragging a color slider
  if (!p) return; float dx = x - p->x0, dy = y - p->y0, thr = 14 * dens; if (dx * dx + dy * dy > thr * thr) p->moved = true;
  if (phase == 1) {
    if (p->b >= 0) {
      int k = btn[p->b].key; if (k == STICK) stickMove(x, y);
      else if (k == K_EDIT && p->v0 == view && !p->slid && !p->latchTry && !dlg && !kbOn && !fxPop && !H_held(K_SHIFT) && onOpt(x, y)) { p->slid = p->latchTry = true; if (pf.haptic && sys.haptic) pf.haptic(1); touchKeys(); }  // from EDIT on to OPT: the same as EDIT+OPT, once per touch
      else if (p->slid) {}
      else if (!p->latchTry && dy < -btn[p->b].h * .55f && std::fabs(dx) < btn[p->b].w) { p->latchTry = true; latch ^= 1u << k; if (pf.haptic && sys.haptic) pf.haptic(1); say((latch >> k) & 1 ? std::string("HOLD ") + btn[p->b].lab : std::string("HOLD OFF"), 1); setKeys(); }
    } else if (p->onScreen) {
      float fx = clampf((x - scrX) / scrW, 0, 1), fy = clampf(1 - (y - scrY) / scrH, 0, 1);
      if ((held >> K_EDIT) & 1 && p->moved) { editUsed = true; Act a; a.t = Act::SLIDE; a.f = clampf((fx - .08f) / .84f, 0, 1); doAct(a); }
      else if ((held >> K_OPT) & 1 && p->moved) { optUsed = true; if (!p->latchTry) { p->latchTry = true; mapLearn(17, std::fabs(dx) > std::fabs(dy) ? 128 : 129); } }
      else if (p->moved) {
        for (int i = 0; i < N_MAP; i++) { u8* m = s.map(i); if (m[0] && (m[1] == 128 || m[1] == 129)) { float f = m[1] == 128 ? fx : fy; e.applyMap(m[3], m[4], m[5] + (int)((m[6] - m[5]) * f)); } }
        if (view == V_FILES || view == V_SONG || view == V_POOL) { scrollAcc += (y - p->y) / (14 * g.sy); while (std::fabs(scrollAcc) >= 1) { int d = scrollAcc > 0 ? -1 : 1; scrollAcc += d; if (view == V_FILES) fcur = std::max(0, std::min((int)ents.size() - 1, fcur + d)); else if (view == V_SONG) songRow = std::max(0, std::min(255, songRow + d)); else instN = std::max(0, std::min(127, instN + d)); } }
      }
    }
    p->x = x; p->y = y; return;
  }
  float ax, ay, bx, by; tracksArea(ax, ay, bx, by);
  if (view == V_TRACKS && phase == 2 && !p->moved && p->b < 0 && !hadTip && !help && !dlg && !kbOn && !mapShown() && y >= ay && y < by) { int t = std::min(7, (int)((y - ay) * 8 / (by - ay))); trk = cur[view] = t; toggleMute(t); if (pf.haptic && sys.haptic) pf.haptic(0); }
  else if (p->onScreen && !p->moved && phase == 2) screenTap(x, y);
  else if (portrait && phase == 2 && !p->moved && p->b < 0 && !hadTip && y < topBand && now - p->t < .5 && !help && !dlg && !kbOn && !fxPop && rState != 1 && view != V_SAMPLE && view != V_FILES && view != V_TRACKS) { mapOn = false; if (headUp()) { if (x > W * .82f) headSwap(); } else goView(V_TRACKS); }  // the waveform at the top
  if (phase == 3 && p->b >= 0) { shiftUsed = optUsed = editUsed = true; if (btn[p->b].key < 8) latch &= ~(1u << btn[p->b].key); }  // the system took the touch over, so it was no press
  bool had = p->b >= 0; p->id = -1; p->b = -1; scrollAcc = 0; if (had) touchKeys();
}
void UI::screenTap(float x, float y) {
  float lx = (x - g.ox) / g.sx, ly = (y - g.oy) / g.sy; int c = (int)(lx / 12), r = (int)(ly / 14); bool dbl = now - tapT < .35 && std::fabs(lx - tapX) < 20 && std::fabs(ly - tapY) < 14; tapT = now; tapX = lx; tapY = ly;
  if (pf.haptic && sys.haptic) pf.haptic(0);
  if (help) { help = false; if (ly >= 20.7f * 14 && ly < 23.6f * 14) tutorialMenu(); return; }
  if (!dlg && !kbOn && rState != 1 && tutTap(lx, ly)) return;
  if (fxPop) { fxTap(lx, ly); return; }
  if (mapShown()) { mapTap(lx, ly); return; }
  if (dlg) { for (size_t i = 0; i < dlgOpts.size(); i++) if (ly >= (DLG_R_ + i * DLG_H_) * 14 && ly < (DLG_R_ + (i + 1) * DLG_H_) * 14) { dlgSel = (int)i; dlg = false; auto f = dlgDone; if (f) f(dlgSel); return; } return; }
  if (kbOn) { int kx = (int)std::floor((lx - 24) / 36.f), ky = (int)std::floor((ly - 112) / 28.f); if (kx >= 0 && kx < 10 && ky >= 0 && ky < 6) { kbX = kx; kbY = ky; press(K_EDIT); releaseK(K_EDIT); } return; }
  bool side = view != V_EQ && view != V_FILES && view != V_SAMPLE && view != V_MIDIMAP && view != V_SCOPE && view != V_TRACKS && view != V_THEME;
  if (view == V_THEME) { for (int i = 0; i < 30; i++) { float x0, y0, w, h; thRect(i, x0, y0, w, h); if (lx >= x0 - 2 && lx < x0 + w + 2 && ly >= y0 - 2 && ly < y0 + h + 2) { cur[view] = i; thAct(i); return; } } return; }
  if (!portrait && view != V_TRACKS && side && !narrow && ly < 4.7f * 14 && c < 33 && lx > headEnd + 10) { goView(V_TRACKS); return; }  // the waveform next to the title
  if (view == V_TRACKS) return;
  if (narrow && ly / 14 >= STRIP - .4f) {  // strip: notes mute, the bottom row is tabs
    float q = ly / 14 - STRIP; static const int tv[5] = {V_SONG, V_CHAIN, V_PHRASE, V_INST, V_TABLE}; if (ly / 14 >= tabRow() - .15f) { int i = std::max(0, std::min(4, (int)((lx - 8) / 76.8f))); if (view == tv[i]) mapOn = true; else travel(tv[i]); return; }
    if (tut >= 0 || lx >= 306) return; if (q < 2.4f) toggleMute(std::max(0, std::min(3, (c - 1) / 6)) + (q >= 1.1f ? 4 : 0)); return;
  }
  if (side && !narrow && c >= 34) { if (r >= 7 && r <= 14) toggleMute(r - 7); else if (r >= 17) mapOn = true; return; }
  if (view == V_FILES) { int i = ftop + r - 5; if (i >= 0 && i < (int)ents.size()) { if (fcur == i) fileOpen(); else fcur = i; } return; }
  if (narrow && ly < 4.75f * 14) { if (headUp()) goView(V_TRACKS); else if (lx >= 322) headSwap(); return; }  // title row: the meter moves it up, or the waveform that took its place
  bool tip = tipTap(lx, ly); if (tip && isGrid()) return;
  if (isGrid()) {
    int row = r - 6; if (row < 0 || row > 15) return;
    float fc = lx / 12; if (view == V_SONG) { int t = (int)std::floor((fc - songCol(0) + 1.1f) / 3.8f); if (t >= 0 && t < 8) { trk = t; songRow = std::min(255, songTop + row); } }
    else if (view == V_CHAIN) { chainRow = row; chainCol = c >= 6; } else if (view == V_GROOVE) { grvRow = row; grooveCol = c >= 7 && row == 0; }
    else { const float *pc = PHC, *tc = TBC; bool ph = view == V_PHRASE; int n = ph ? 9 : 8, best = 0; for (int i = 0; i < n; i++) if (fc >= (ph ? pc[i] : tc[i]) - .4f) best = i; (ph ? phRow : tblRow) = row; (ph ? phCol : tblCol) = best; }
    if (dbl) { press(K_EDIT); releaseK(K_EDIT); }
    return;
  }
  int best = -1; float bd = 1e9f; for (size_t i = 0; i < last.size(); i++) { auto& f = last[i]; float dx = lx / 12 < f.c ? f.c - lx / 12 : lx / 12 > f.c + f.w ? lx / 12 - f.c - f.w : 0, dy = std::fabs(ly / 14 - f.r - .5f); float d = dx + dy * 3; if (d < bd) { bd = d; best = (int)i; } }
  if (best >= 0 && bd < 12) { bool same = cur[view] == best; cur[view] = best; if (same && !tip) { press(K_EDIT); releaseK(K_EDIT); } }
}

// -------------------------------------------------------------------- keys
void UI::key(int k, bool d) { if (k < 0 || k > 7) return; if (d) hw |= 1u << k; else hw &= ~(1u << k); setKeys(); }
void UI::releaseAll() { hw = tch = latch = 0; for (auto& p : ptr) p.id = p.b = -1; setKeys(); }
void UI::setKeys() { u32 want = hw | tch | latch; for (int k = 0; k < 8; k++) { u32 b = 1u << k; if ((want & b) && !(held & b)) press(k); else if (!(want & b) && (held & b)) releaseK(k); } }
void UI::toggleMute(int t) { e.mute = e.mute ^ (1 << t); }
void UI::toggleSolo(int t) { e.solo = e.solo ^ (1 << t); }
static bool H_(u32 h, int k) { return (h >> k) & 1; }

void UI::doAct(Act a) {  // runs the active view with drawing disabled so fields can consume the action
  act = a; draw = false; consumed = false; flds.clear(); fid = 0; run(); last = flds; draw = true; act = Act();
}
void UI::press(int k) {
  tipOn = false;
  u32 h = held; held |= 1u << k; if (k < 4) { repKey = k; repT = now + sys.keyDelay / 1000.0; }
  if (help) { help = false; held &= ~(1u << k); hw &= ~(1u << k); if (k == K_PLAY) tutorialMenu(); return; }
  if (rState == 1) { if (k == K_OPT) rCancel = true; return; }
  if (dlg) {
    if (k < 4) { int n = (int)dlgOpts.size(); dlgSel = (dlgSel + (k == K_DOWN || k == K_RIGHT ? 1 : n - 1)) % n; } else if (k == K_EDIT) { dlg = false; auto f = dlgDone; if (f) f(dlgSel); } else if (k == K_OPT) { dlg = false; optUsed = true; auto f = dlgDone; if (f) f(-1); }
    editUsed = true; return;
  }
  if (kbOn) {
    if (k == K_LEFT) kbX = (kbX + 9) % 10; else if (k == K_RIGHT) kbX = (kbX + 1) % 10; else if (k == K_UP) kbY = (kbY + 5) % 6; else if (k == K_DOWN) kbY = (kbY + 1) % 6;
    else if (k == K_OPT) { if (!kbText.empty()) kbText.pop_back(); else kbOn = false; optUsed = true; } else if (k == K_PLAY) { kbOn = false; auto f = kbDone; if (f) f(kbText); }
    else if (k == K_EDIT) {
      static const char* Q[4] = {"1234567890", "QWERTYUIOP", "ASDFGHJKL-", "ZXCVBNM_.#"}; static const char* A[4] = {"1234567890", "ABCDEFGHIJ", "KLMNOPQRST", "UVWXYZ-_.#"};
      if (kbY < 4) { if ((int)kbText.size() < kbMax) kbText += (kbAbc ? A : Q)[kbY][kbX]; }
      else if (kbY == 4) { if (kbX < 5) { if ((int)kbText.size() < kbMax && !kbText.empty()) kbText += ' '; } else if (!kbText.empty()) kbText.pop_back(); }
      else { if (kbX < 3) kbAbc = !kbAbc; else if (kbX < 5) { static const char *a[] = {"NEO", "SUN", "DUB", "ICE", "FOG", "LUX", "ZEN", "ACID", "MOON", "TIDE"}, *b[] = {"WAVE", "DRIFT", "PULSE", "GLASS", "ROOM", "STEP", "FLOW", "DUST", "LINE", "HAZE"}; kbText = std::string(a[rng.range(10)]) + b[rng.range(10)]; if ((int)kbText.size() > kbMax) kbText.resize(kbMax); } else if (kbX < 7) kbText.clear(); else { kbOn = false; auto f = kbDone; if (f) f(kbText); } }
    }
    editUsed = true; return;
  }
  if (fxPop) { if (k < 4) { static const int dx[4] = {-1, 0, 0, 1}, dy[4] = {0, -1, 1, 0}; int n = (int)fxList.size(); int gi = fxGroup[fxIdx]; if (dy[k]) { int j = fxIdx, colm = 0, b = fxIdx; while (b > 0 && fxGroup[b - 1] == gi) b--; colm = (fxIdx - b) % fxPer(); j = fxIdx + dy[k] * fxPer(); if (j < 0 || j >= n || fxGroup[j] != gi) { int t = fxIdx; while (t >= 0 && t < n && fxGroup[t] == gi) t += dy[k]; if (t >= 0 && t < n) { int g2 = fxGroup[t], b2 = t; while (b2 > 0 && fxGroup[b2 - 1] == g2) b2--; int cnt = 0; while (b2 + cnt < n && fxGroup[b2 + cnt] == g2) cnt++; int rw = dy[k] > 0 ? 0 : (cnt - 1) / fxPer(); j = std::min(b2 + cnt - 1, b2 + rw * fxPer() + colm); } else j = fxIdx; } fxIdx = j; } else fxIdx = (fxIdx + dx[k] + n) % n; } else if (fxStick && k == K_EDIT) { editUsed = true; editT = -9; fxPick(); } else if (fxStick && k == K_OPT) { optUsed = true; fxCancel(); } return; }
  bool sh = H_(h, K_SHIFT), op = H_(h, K_OPT), ed = H_(h, K_EDIT);
  if (k == K_EDIT) edAt = now;
  if (k == K_EDIT && !sh && !op && !mapOn && tutInfo()) { editUsed = true; editT = -9; tutNext(); return; }
  if (mapOn && (k == K_EDIT || k == K_OPT)) { mapOn = false; if (!sh) { editUsed = optUsed = true; editT = -9; return; } }  // picks the view you moved to
  if (sh && k != K_SHIFT && k > 3) shiftUsed = mapHide = true;
  switch (k) {
    case K_LEFT: case K_UP: case K_DOWN: case K_RIGHT: dir(k, false); break;
    case K_EDIT: {
      if (op && !sh) { optUsed = editUsed = true; if (view == V_FILES) { if (fcur < (int)ents.size() && !ents[fcur].dir) { std::string p = fdir + "/" + ents[fcur].n; ask("DELETE " + ents[fcur].n + "?", {"NO", "YES"}, [this, p](int o) { if (o == 1) { remove(abs(p).c_str()); listDir(fdir); } }); } break; } if (isGrid()) gCut(); else { Act a; a.t = Act::DEFAULT; doAct(a); } break; }
      if (sh && rndOn()) { editUsed = shiftUsed = true; randUse(); break; }
      if (sh) { editUsed = true; shiftUsed = true; if (isGrid()) { if (cloneStage) gClone(); else if (sel) gInterp(); else gPaste(); } else { Act a; a.t = Act::PASTE; doAct(a); } break; }
      bool dbl = now - editT < .36; editT = dbl ? -9 : now; editUsed = false;
      if (view == V_FILES) { fileOpen(); editUsed = true; break; }
      if (isGrid()) { if (sel) { if (dbl && view == V_SONG && !e.playing()) { int a = std::min(selR0, songRow), b = std::max(selR0, songRow), t0 = std::min(selC0, trk), t1 = std::max(selC0, trk), m = 0; for (int t = t0; t <= t1; t++) m |= 1 << t; ask("RENDER SELECTION TO SAMPLE?", {"QUICK RENDER", "CANCEL"}, [=](int o) { if (o == 0) { sel = false; startRender(a, b, m, 2, 0, "/Samples/Renders"); } }); } } else gInsert(dbl); }
      else { Act a; a.t = dbl ? Act::EDIT_DBL : Act::EDIT_TAP; doAct(a); }
      break; }
    case K_OPT:
      optT = now; optUsed = false;
      if (ed) { optUsed = editUsed = true; if (isGrid()) gCut(); else if (view != V_FILES) { Act a; a.t = Act::DEFAULT; doAct(a); } break; }
      if (sh) {
        optUsed = true; shiftUsed = true;
        if (view == V_FILES) { std::sort(ents.begin() + 1, ents.end(), [](const Ent& a, const Ent& b) { return a.dir != b.dir ? a.dir > b.dir : a.n < b.n; }); say("SORTED", 1); break; }
        if (isGrid()) { if (!sel) { sel = true; selMode = 0; selR0 = gr(); selC0 = selCol(gc()); cloneStage = 1; } else { selMode = (selMode + 1) % 3; cloneStage = 0; int mc = view == V_SONG ? 7 : view == V_CHAIN ? 1 : view == V_PHRASE ? 5 : view == V_TABLE ? 4 : 0; if (selMode == 1) { selC0 = 0; gc() = view == V_PHRASE ? 8 : view == V_TABLE ? 7 : mc; } else if (selMode == 2) { selR0 = view == V_SONG ? songRow : 0; gr() = view == V_SONG ? songRow : 15; } else { selR0 = gr(); selC0 = selCol(gc()); } } }
        else { Act a; a.t = Act::COPY; doAct(a); }
      }
      break;
    case K_SHIFT: shiftUsed = mapHide = false; shiftT = now; if (op || ed) shiftUsed = mapHide = true; if (op && !ed) { optUsed = true; toggleMute(trk); muteHold = true; } break;
    case K_PLAY: playKey(); break;
  }
}
void UI::releaseK(int k) {
  held &= ~(1u << k); if (repKey == k) repKey = -1;
  if (k == K_EDIT) {
    if (fxPop && !fxStick) fxPick();
    if (poolPick) { poolPick = false; goView(V_PHRASE); s.phrase(phN, phRow)[2] = (u8)instN; lastV[4] = instN; }
    if (view == V_PHRASE && !e.playing()) e.previewOff(trk);
    if (view == V_SCALE || view == V_PROJECT) { if (!e.playing() || true) { e.globalScale = s.defScale & 15; e.globalKey = s.d[O_KEY] % 12; e.songTsp = (int8_t)s.d[O_TRANSPOSE]; } }
  }
  if (k == K_OPT) {
    if (muteHold) muteHold = false; if (soloHold) soloHold = false;  // released first: latched
    if (!optUsed && now - optT < .6) {
      if (isGrid()) { if (sel) gCopy(); else if (view == V_SONG) { optTaps = now - optT < .6 && now - upT < 1.2 ? optTaps + 1 : 1; upT = now; if (optTaps >= 3) { optTaps = 0; int c = s.row(songRow)[trk]; if (c < 255) s.chainMark[c] = !s.chainMark[c]; } } rowSel = trackSel = false; }
      else if (view == V_FILES) goView(fret); else if (view == V_EQ) goView(eqRet); else if (view == V_SCOPE) goView(V_MIXER); else if (view == V_TRACKS) goView(trkRet); else if (view == V_MIDISET || view == V_MIDIMAP || view == V_SYSTEM || view == V_STATS || view == V_RENDER) goView(V_PROJECT); else if (view == V_THEME) goView(thRet);
      else if (view == V_SAMPLE) { if (edRecording) recStartStop(); if (edDirty) ask("DISCARD UNSAVED SAMPLE?", {"NO", "YES"}, [this](int o) { if (o == 1) { edDirty = false; goView(V_INST); if (pf.micOpen) pf.micOpen(false); } }); else { goView(V_INST); if (pf.micOpen) pf.micOpen(sys.input != 0); } std::lock_guard<std::mutex> l(e.lock); e.previewStop(); }
    }
  }
  if (k == K_SHIFT) { if (mapOn && shiftUsed) mapOn = false; else if (!shiftUsed) mapOn = !mapOn && now - shiftT < .4 && view != V_SAMPLE && view != V_FILES; cloneStage = 0; if (muteHold) { toggleMute(trk); muteHold = false; } }
  if (k == K_PLAY) { if (soloHold) { toggleSolo(trk); soloHold = false; } if (view == V_INST || view == V_MODS || view == V_POOL) { if (!e.playing()) { std::lock_guard<std::mutex> l(e.lock); e.previewOff(trk); } } }
}
void UI::playKey() {
  bool sh = H_(held, K_SHIFT), op = H_(held, K_OPT), ed = H_(held, K_EDIT), lf = H_(held, K_LEFT); std::unique_lock<std::mutex> l(e.lock);
  if (op && sh) { e.mute = 0; e.solo = 0; optUsed = shiftUsed = true; muteHold = soloHold = false; return; }
  if (op) { optUsed = true; toggleSolo(trk); soloHold = true; return; }
  if (view == V_FILES) { l.unlock(); if (sh && rndOn()) randPlay(); else filePlay(); return; }
  if (view == V_SAMPLE) { l.unlock(); edPlayToggle(); return; }
  if (ed && (view == V_INST || view == V_MODS || view == V_TABLE || view == V_POOL)) { editUsed = true; e.preview(trk, instN, lastV[2], 0x64); return; }
  if (view == V_POOL && !e.playing() && !sh) { e.preview(trk, instN, lastV[2], 0x64); return; }
  if (view == V_SONG && (lf || rowSel || (sel && e.playing()))) { int a = sel ? std::min(selC0, trk) : 0, b = sel ? std::max(selC0, trk) : 7; for (int t = a; t <= b; t++) e.cue(t, sel ? std::min(selR0, songRow) : songRow); return; }
  if (e.live && view == V_SONG) { if (sh) e.cueStop(trk); else if (e.tr[trk].on && e.tr[trk].queue == songRow) e.cueStop(trk); else e.cue(trk, songRow); return; }
  if (sh && view == V_SONG) {  // only the square under the cursor, over and over. Again: stop
    int c = s.row(songRow)[trk]; Track& k = e.tr[trk]; if (k.on && k.mode == PM_CHAIN && k.chain == c && k.songRow == songRow) { e.stop(); return; }
    if (c >= N_CHAIN || s.chain(c, 0)[0] == 0xFF) { say("THIS SQUARE IS EMPTY", 2); return; } e.playChain(trk, c, 0); k.songRow = songRow; return; }
  if (e.playing() && !sh) { e.stop(); return; }
  if (sh && view != V_SONG) { e.playSong(songRow); return; }
  switch (view) {
    case V_CHAIN: e.playChain(trk, chainN, chainRow); break;
    case V_PHRASE: case V_INST: case V_TABLE: case V_GROOVE: case V_SCALE: case V_MODS: e.playPhrase(trk, phN, (int8_t)s.chain(std::min(chainN, 254), chainRow)[1]); break;
    default: e.playSong(songRow); break;
  }
}

void UI::dir(int k, bool rep) {
  static const int DX[4] = {-1, 0, 0, 1}, DY[4] = {0, -1, 1, 0}; int dx = DX[k], dy = DY[k]; bool sh = H_(held, K_SHIFT), op = H_(held, K_OPT), ed = H_(held, K_EDIT);
  if (poolPick) { instN = std::max(0, std::min(127, instN + dy + dx * 8)); editUsed = true; return; }
  if (sh && sel && isGrid() && !ed && !op) { shiftUsed = mapHide = true; gridMove(dx, dy); return; }  // keeps selecting
  if ((sh || mapOn) && !ed && !op) { shiftUsed = true; mapHide = false; if (!rep) navView(dx, dy); return; }
  if (ed) {
    editUsed = true;
    if (view == V_SONG && (trackSel || rowSel)) {
      if (trackSel && dx && trk + dx >= 0 && trk + dx < 8) { std::lock_guard<std::mutex> l(e.lock); for (int r = 0; r < 256; r++) std::swap(s.row(r)[trk], s.row(r)[trk + dx]); std::swap(s.mix()[MX_TRK + trk], s.mix()[MX_TRK + trk + dx]); std::swap(e.lm[MX_TRK + trk], e.lm[MX_TRK + trk + dx]); trk += dx; }
      else if (rowSel && dy && songRow + dy >= 0 && songRow + dy < 256) { u8 t[8]; memcpy(t, s.row(songRow), 8); memcpy(s.row(songRow), s.row(songRow + dy), 8); memcpy(s.row(songRow + dy), t, 8); std::swap(s.rowMark[songRow], s.rowMark[songRow + dy]); songRow += dy; }
      else if (rowSel && dx) s.rowMark[songRow] = (u8)((s.rowMark[songRow] + dx + 12) % 12);
      return;
    }
    if (isGrid()) { if (sel) { if (dy) gNudge(dy); } else gEdit(dx, dy); } else if (view != V_FILES) { Act a; a.t = Act::EDIT_DIR; a.dx = dx; a.dy = -dy; a.rep = rep; doAct(a); }
    return;
  }
  if (op) {
    optUsed = true;
    switch (view) {
      case V_SONG: if (rowSel && dx) s.rowMark[songRow] = (u8)((s.rowMark[songRow] + dx + 12) % 12); else if (dy) songRow = std::max(0, std::min(255, songRow + dy * 16)); else { u8 m = 0; for (int t = 0; t < 8; t++) if (dx < 0 ? t <= trk : t >= trk) m |= 1 << t; e.solo = e.solo == m ? 0 : m; } break;
      case V_CHAIN: if (dy) { int r = songRow + dy; if (r >= 0 && r < 256 && s.row(r)[trk] < 255) { songRow = r; chainN = s.row(r)[trk]; } } else { int t = trk + dx; if (t >= 0 && t < 8) { trk = t; if (s.row(songRow)[t] < 255) chainN = s.row(songRow)[t]; } } break;
      case V_PHRASE: if (sel) { gFill(dx, dy); break; }
        if (dy) { int r = chainRow + dy; if (r >= 0 && r < 16 && s.chain(chainN, r)[0] < 255) { chainRow = r; phN = s.chain(chainN, r)[0]; } else { int q = songRow + dy; if (q >= 0 && q < 256 && s.row(q)[trk] < 255) { int c = s.row(q)[trk], n = 0; if (dy < 0) while (n < 15 && s.chain(c, n + 1)[0] < 255) n++; if (s.chain(c, n)[0] < 255) { songRow = q; chainN = c; chainRow = n; phN = s.chain(c, n)[0]; } } } }
        else { int t = trk + dx; while (t >= 0 && t < 8) { int c = s.row(songRow)[t]; if (c < 255) { int r = chainRow; while (r > 0 && s.chain(c, r)[0] == 0xFF) r--; if (s.chain(c, r)[0] < 255) { trk = t; chainN = c; chainRow = r; phN = s.chain(c, r)[0]; break; } } t += dx; } } break;
      case V_INST: case V_MODS: instN = (instN + dx + dy * 16 + 128) & 127; break; case V_TABLE: tblN = (tblN + dx + dy * 16 + 256) & 255; break;
      case V_GROOVE: grvN = (grvN + dx + dy * 16 + 32) & 31; break; case V_SCALE: if (dx) sclN = (sclN + dx + 16) & 15; else sclN = dy < 0 ? 0 : 15; break;
      case V_POOL: instN = dy ? std::max(0, std::min(127, instN + dy * 8)) : dx < 0 ? 0 : 127; break; case V_FILES: fcur = std::max(0, std::min((int)ents.size() - 1, fcur + dy * 8)); break;
      case V_EQ: if (dx && eqN < 128) eqN = (eqN + dx + 128) & 127; break;
      default: { Act a; a.t = Act::OPT_DIR; a.dx = dx; a.dy = -dy; doAct(a); }
    }
    return;
  }
  if (view == V_FILES) { if (dy) fcur = std::max(0, std::min((int)ents.size() - 1, fcur + dy)); else fcur = dx < 0 ? 0 : (int)ents.size() - 1; return; }
  if (isGrid()) gridMove(dx, dy); else navFields(dx, dy);
}
void UI::navFields(int dx, int dy) {
  if (view == V_POOL && dy) { instN = std::max(0, std::min(127, instN + dy)); return; }
  Act a; a.t = Act::NONE; doAct(a); if (last.empty()) return; int& c = cur[view]; c = std::min(c, (int)last.size() - 1); Fld f = last[c]; int best = -1; float bd = 1e9f;
  for (int i = 0; i < (int)last.size(); i++) {
    if (i == c) continue; Fld& o = last[i]; float ddx = o.c - f.c, ddy = o.r - f.r;
    if (dx) { if (std::fabs(ddy) > .4f || ddx * dx <= 0) continue; float d = std::fabs(ddx); if (d < bd) { bd = d; best = i; } }
    else { if (ddy * dy <= .4f) continue; float ov = std::max(0.f, std::max(o.c - (f.c + f.w), f.c - (o.c + o.w))); float d = std::fabs(ddy) * 3 + ov * 1.2f + std::fabs(ddx) * .12f; if (d < bd) { bd = d; best = i; } }
  }
  if (best >= 0) c = best;
}
// ------------------------------------------------------------- moving between views
// The views sit on a map. SHIFT+direction moves one tile on it, nothing else, so what you see is what you get.
struct Tile { int v, c, r, span; const char *name, *shortName; };
static const int TILE_LIVE = -2;
static const Tile TILES[] = {{TILE_LIVE, 0, 0, 2, "LIVE MODE", "LIVE MODE"}, {V_SCALE, 2, 0, 1, "SCALE", "SCALE"}, {V_POOL, 3, 0, 2, "INST. POOL", "INST. POOL"}, {V_PROJECT, 0, 1, 2, "PROJECT", "PROJECT"}, {V_GROOVE, 2, 1, 1, "GROOVE", "GROOVE"}, {V_MODS, 3, 1, 2, "INST. MODS", "INST. MODS"},
  {V_SONG, 0, 2, 1, "SONG", "SONG"}, {V_CHAIN, 1, 2, 1, "CHAIN", "CHAIN"}, {V_PHRASE, 2, 2, 1, "PHRASE", "PHRASE"}, {V_INST, 3, 2, 1, "INST.", "INST."}, {V_TABLE, 4, 2, 1, "TABLE", "TABLE"}, {V_MIXER, 0, 3, 3, "MIXER", "MIXER"}, {V_TRACKS, 3, 3, 2, "WAVEFORMS", "WAVEFORMS"}, {V_FX, 0, 4, 5, "EFFECTS", "EFFECTS"}};
static int depthOf(int v) { return v == V_SONG || v == V_PROJECT ? 0 : v == V_CHAIN ? 1 : v == V_PHRASE || v == V_GROOVE || v == V_SCALE ? 2 : v == V_INST || v == V_MODS || v == V_POOL ? 3 : v == V_TABLE ? 4 : -1; }
int UI::homeView() const { return view <= V_FX ? view : view == V_EQ ? (eqRet <= V_FX ? eqRet : V_MIXER) : view == V_SCOPE ? (int)V_MIXER : (int)V_PROJECT; }
int UI::tileOf(int v) const { for (int i = 0; i < (int)(sizeof TILES / sizeof *TILES); i++) if (TILES[i].v == v) return i; return 0; }
bool UI::mapShown() const { if (dlg || kbOn || fxPop || poolPick || help || rState == 1 || view == V_SAMPLE || view == V_FILES) return false; return mapOn || (((held >> K_SHIFT) & 1) && !mapHide && shiftUsed); }  // holding SHIFT alone never covers the screen
void UI::tileRect(int i, float& x, float& y, float& w, float& h) const { const Tile& t = TILES[i]; float x0 = narrow ? 8.f : 14.f, W_ = narrow ? 384.f : 452.f, gp = 4, cw = (W_ - gp * 4) / 5, rh = narrow ? 53.f : 50.f; x = x0 + t.c * (cw + gp); y = (narrow ? 44.f : 42.f) + t.r * (rh + gp); w = cw * t.span + gp * (t.span - 1); h = rh; }
void UI::mapDraw() {
  g.rect(-60, TOP, 620, narrow ? STRIP * 14 - 8 - TOP : 420, col(T_BG)); int cv = homeView();
  for (int i = 0; i < (int)(sizeof TILES / sizeof *TILES); i++) {
    float x, y, w, h; tileRect(i, x, y, w, h); bool me = TILES[i].v == cv, lv = TILES[i].v == TILE_LIVE && e.live, main = TILES[i].r == 2; Col c = me ? col(T_CUR) : lv ? col(T_PLAY) : main ? col(T_VAL) : mixCol(col(T_DEF), col(T_VAL), .55f);
    g.rect(x, y, w, h, fade(me || lv ? c : col(T_DEF), me ? .30f : lv ? .22f : main ? .22f : .13f)); if (me) { g.line(x, y, x + w, y, 1.4f, c); g.line(x, y + h, x + w, y + h, 1.4f, c); g.line(x, y, x, y + h, 1.4f, c); g.line(x + w, y, x + w, y + h, 1.4f, c); }
    std::string n = TILES[i].v == TILE_LIVE ? (e.live ? "LIVE IS ON" : "LIVE IS OFF") : TILES[i].name; g.text(x + (w - n.size() * 12.f + 3) / 2, y + (h - 14) / 2, n, c);
  }
}
void UI::mapTap(float x, float y) {
  for (int i = 0; i < (int)(sizeof TILES / sizeof *TILES); i++) { float a, b, w, h; tileRect(i, a, b, w, h); if (x < a - 2 || x >= a + w + 2 || y < b - 2 || y >= b + h + 2) continue; shiftUsed = true; mapOn = false; if (H_(held, K_SHIFT)) mapHide = true; if (TILES[i].v == TILE_LIVE) { e.live = !e.live; say(e.live ? "LIVE MODE ON: PLAY CUES ONE TRACK" : "LIVE MODE OFF", 2); } else travel(TILES[i].v); return; }
  mapOn = false;
}
// Goes to a view and carries the thing under the cursor along: song slot > its chain > its phrase > its instrument > its table
void UI::travel(int to) {
  int from = homeView(), a = depthOf(from), b = depthOf(to); sel = false; trackSel = rowSel = false;
  if (view == V_INST || view == V_MODS) { Act m; m.t = Act::MAP; m.ctl = 1; capFx = -1; doAct(m); if (capFx >= 0) { lastV[5] = capFx; lastV[6] = capVal; capFx = -1; } }
  if (from == V_POOL) lastV[4] = instN;
  auto fxAt = [&](int c1, int c2) { if (from != V_PHRASE || phCol < 3) return -1; u8* q = s.phrase(phN, phRow) + 3 + (phCol - 3) / 2 * 2; return q[0] == c1 || q[0] == c2 ? (int)q[1] : -1; };
  if (a >= 0 && b >= 0) {
    if (a == 0 && b >= 1) { int c = s.row(songRow)[trk]; if (c < 255) { if (c != chainN) { chainN = c; chainRow = 0; } if (s.chain(c, chainRow)[0] == 0xFF) chainRow = 0; } else say(fmt("SONG SLOT IS EMPTY. SHOWING CHAIN %02X", chainN), 3); }
    if (a <= 1 && b >= 2) { int q = s.chain(std::min(chainN, 254), chainRow)[0]; if (q < 255) phN = q; else if (a == 1) say(fmt("CHAIN ROW IS EMPTY. SHOWING PHRASE %02X", phN), 3); }
    if (to == V_GROOVE) { int q = fxAt(F_GRV, F_GGR); if (q >= 0) grvN = q & 31; }
    if (a <= 2 && b >= 3) { tblWant = fxAt(F_TBL, F_TBX); int q = fxAt(F_INS, F_NXT); if (q < 0) { q = 0xFF; for (int r = phRow; r >= 0 && q == 0xFF; r--) q = s.phrase(phN, r)[2]; } if (q < 128) instN = q; }
    if (a == 4 && b == 3 && tblN < 128) instN = tblN;
    if (b == 4 && a < 4) { tblN = tblWant >= 0 ? tblWant : instN; tblWant = -1; }
  }
  goView(to);
}
void UI::navView(int dx, int dy) {
  if (view == V_FILES) { if (dx < 0 && !ents.empty() && ents[0].n == "..") { fcur = 0; fileOpen(); } return; }
  if (view == V_SAMPLE) { if (dx < 0) { optUsed = false; optT = now; releaseK(K_OPT); } return; }
  int v = homeView(); if (view > V_FX && dx < 0) { goView(v); return; }  // left closes a sub view
  if (v <= V_TABLE) mainCol = v; const int lastMain = mainCol; int to = -1;
  if (dx) switch (v) {
    case V_SONG: case V_CHAIN: case V_PHRASE: case V_INST: case V_TABLE: to = v + dx; if (to < V_SONG || to > V_TABLE) to = -1; break;
    case V_PROJECT: to = dx > 0 ? V_GROOVE : -1; break; case V_GROOVE: to = dx > 0 ? V_MODS : V_PROJECT; break; case V_MODS: to = dx > 0 ? -1 : V_GROOVE; break;
    case V_SCALE: to = dx > 0 ? V_POOL : -1; break; case V_POOL: to = dx > 0 ? -1 : V_SCALE; break; case V_MIXER: to = dx > 0 ? V_TRACKS : -1; break; case V_TRACKS: to = dx > 0 ? -1 : V_MIXER; break;
  } else switch (v) {
    case V_SONG: case V_CHAIN: to = dy < 0 ? V_PROJECT : V_MIXER; break; case V_PHRASE: to = dy < 0 ? V_GROOVE : V_MIXER; break; case V_INST: case V_TABLE: to = dy < 0 ? V_MODS : V_MIXER; break;
    case V_PROJECT: to = dy > 0 ? (lastMain == V_CHAIN ? V_CHAIN : V_SONG) : -1; break; case V_GROOVE: to = dy < 0 ? V_SCALE : V_PHRASE; break; case V_SCALE: to = dy > 0 ? V_GROOVE : -1; break;
    case V_MODS: to = dy < 0 ? V_POOL : lastMain == V_TABLE ? V_TABLE : V_INST; break; case V_POOL: to = dy > 0 ? V_MODS : -1; break; case V_MIXER: to = dy < 0 ? lastMain : V_FX; break; case V_TRACKS: to = dy < 0 ? lastMain : V_FX; break; case V_FX: to = dy < 0 ? V_MIXER : -1; break;
  }
  if (to >= 0) travel(to);
}
bool UI::back() {
  if (fxPop && fxStick) { fxCancel(); return true; } if (mapOn) { mapOn = false; return true; } if (help) { help = false; return true; } if (kbOn) { kbOn = false; return true; } if (dlg) { dlg = false; if (dlgDone) dlgDone(-1); return true; }
  if (sel) { sel = false; return true; } if (view == V_TRACKS) { goView(trkRet); return true; } if (view == V_SONG && tut >= 0) { tutorialMenu(); return true; } if (view == V_SONG) return false;
  if (view > V_FX) { optUsed = false; optT = now; releaseK(K_OPT); return true; } goView(view == V_PHRASE ? V_CHAIN : view == V_INST || view == V_GROOVE ? V_PHRASE : view == V_TABLE || view == V_MODS ? V_INST : V_SONG); return true;
}

// ------------------------------------------------------------------- grids
void UI::gridBox(int r, int c, float& x, float& y, float& w, float& h) {  // a cell on the screen, in logical units
  float cx = 3, cw = 2; int row = view == V_SONG ? r - songTop : r; if (view == V_SONG) cx = songCol(c); else if (view == V_CHAIN) cx = c ? 6 : 3; else if (view == V_PHRASE) { cx = PHC[c]; cw = c == 0 || (c >= 3 && (c & 1)) ? 3.f : 2.f; } else if (view == V_TABLE) { cx = TBC[c]; cw = c >= 2 && !(c & 1) ? 3.f : 2.f; }
  x = cx * 12 - 7; y = (6 + row) * 14.f - 5; w = cw * 12 + 11; h = 23;
}
int& UI::gr() { return view == V_SONG ? songRow : view == V_CHAIN ? chainRow : view == V_PHRASE ? phRow : view == V_TABLE ? tblRow : grvRow; }
int& UI::gc() { return view == V_SONG ? trk : view == V_CHAIN ? chainCol : view == V_PHRASE ? phCol : view == V_TABLE ? tblCol : grooveCol; }
int UI::gCols() const { return view == V_SONG ? 8 : view == V_CHAIN ? 2 : view == V_PHRASE ? 9 : view == V_TABLE ? 8 : 2; }
int UI::selCol(int c) const { return view == V_PHRASE ? (c < 3 ? c : 3 + (c - 3) / 2) : view == V_TABLE ? (c < 2 ? c : 2 + (c - 2) / 2) : view == V_GROOVE ? 0 : c; }
// kinds: 0 note 1 vel 2 inst 3 fx 4 transpose 5 chain ref 6 phrase ref 7 groove. addressed by selection column
int UI::gKind(int sc) const { switch (view) { case V_SONG: return 5; case V_CHAIN: return sc ? 4 : 6; case V_PHRASE: return sc < 3 ? sc : 3; case V_TABLE: return sc == 0 ? 4 : sc == 1 ? 1 : 3; default: return 7; } }
u8* UI::gCell(int r, int c, int& n) {  // cursor column
  n = 1; switch (view) { case V_SONG: return s.row(r) + c; case V_CHAIN: return s.chain(chainN, r) + c; case V_PHRASE: return s.phrase(phN, r) + c; case V_TABLE: return s.table(tblN, r) + c; default: return c == 0 ? s.groove(grvN) + r : s.d + O_GPPQ + grvN; }
}
static int scOff(int view, int sc) { return view == V_PHRASE ? (sc < 3 ? sc : 3 + (sc - 3) * 2) : view == V_TABLE ? (sc < 2 ? sc : 2 + (sc - 2) * 2) : sc; }
static void clearCell(int kind, u8* p) { if (kind == 3) { p[0] = 0xFF; p[1] = 0; } else if (kind == 4) p[0] = 0; else p[0] = 0xFF; }
void UI::gClear(int r, int sc) { int n; u8* p = gCell(r, scOff(view, sc), n); clearCell(gKind(sc), p); }
void UI::gridMove(int dx, int dy) {
  cloneStage = 0;
  if (view == V_SONG && !sel) {
    if (trackSel) { if (dx) trk = std::max(0, std::min(7, trk + dx)); else if (dy > 0) trackSel = false; return; }
    if (rowSel && dx) { rowSel = dx > 0 ? false : rowSel; return; }
    if (dy < 0 && songRow == 0) { if (now - leftT < .4) { trackSel = true; say("TRACK SELECT: EDIT+LEFT/RIGHT MOVES"); } leftT = now; } else if (dx < 0 && trk == 0) { if (now - leftT < .4) { rowSel = true; say("ROW SELECT"); } leftT = now; }
  }
  int& r = gr(); int& c = gc(); r = std::max(0, std::min(gRows() - 1, r + dy));
  if (view == V_GROOVE) { if (r == 0 || dx < 0) c = std::max(0, std::min(1, c + dx)); if (r) c = 0; return; }
  c = std::max(0, std::min(gCols() - 1, c + dx));
}
void UI::previewNote() {
  if (view != V_PHRASE || !sys.notePreview || e.playing()) return; u8* p = s.phrase(phN, phRow); int in = p[2]; for (int r = phRow; r >= 0 && in == 0xFF; r--) in = s.phrase(phN, r)[2]; if (p[0] >= 0x80 || in >= 128) return;
  std::lock_guard<std::mutex> l(e.lock); e.tr[trk].tsp = 0; e.preview(trk, in, p[0], p[1] == 0xFF ? 0x64 : p[1]);
}
static const u8 DEFV[8] = {0, 0, 36, 0x64, 0, 0, 0, 0};
void UI::gInsert(bool dbl) {
  int n, r = gr(), c = gc(), sc = selCol(c), k = gKind(sc); u8* p = gCell(r, c, n); (void)DEFV;
  auto refs = [&](u8* q) { return q[0] == F_TBL || q[0] == F_TBX || q[0] == F_GRV || q[0] == F_GGR || q[0] == F_EQI || q[0] == F_INS || q[0] == F_NXT; };
  preCell = k == 0 ? p : nullptr; if (preCell) memcpy(preEdit, p, 3);  // lets EDIT then OPT act on what was there before EDIT
  switch (k) {
    case 5: if (dbl) { int f = s.freeChain(); if (f >= 0) { *p = (u8)f; lastV[0] = f; } else say("NO FREE CHAINS"); } else if (*p == 0xFF) *p = (u8)lastV[0]; else lastV[0] = *p; break;
    case 6: if (dbl) { int f = s.freePhrase(); if (f >= 0) { *p = (u8)f; lastPh = f; } else say("NO FREE PHRASES"); } else if (*p == 0xFF) *p = (u8)lastPh; else lastPh = *p; break;
    case 0: if (*p == 0xFF) { p[0] = (u8)lastV[2]; if (p[1] == 0xFF) p[1] = (u8)lastV[3]; if (p[2] == 0xFF) p[2] = (u8)lastV[4]; } else if (*p < 0x80) { lastV[2] = p[0]; if (p[1] != 0xFF) lastV[3] = p[1]; if (p[2] != 0xFF) lastV[4] = p[2]; } else { p[0] = (u8)lastV[2]; if (p[1] == 0xFF) p[1] = (u8)lastV[3]; if (p[2] == 0xFF) p[2] = (u8)lastV[4]; } previewNote(); break;
    case 1: if (*p == 0xFF) *p = (u8)lastV[3]; else lastV[3] = *p; previewNote(); break;
    case 2: if (dbl) { int f = s.freeInst(); if (f >= 0) { *p = (u8)f; lastV[4] = f; say(fmt("NEW INSTRUMENT %02X", f)); } } else if (*p == 0xFF) *p = (u8)lastV[4]; else lastV[4] = *p; previewNote(); break;
    case 3: { u8* q = gCell(r, scOff(view, sc), n); if (!dbl) memcpy(fxWas, q, 2); else if (c == scOff(view, sc) || !refs(q)) { fxIdx = fxBuild(); fxPop = fxStick = true; editUsed = true; break; }
      if (q[0] == 0xFF) { q[0] = (u8)lastV[5]; q[1] = (u8)lastV[6]; } else { lastV[5] = q[0]; lastV[6] = q[1]; if (dbl && refs(q) && c != scOff(view, sc)) { int f = q[0] == F_GRV || q[0] == F_GGR ? s.freeGroove() : q[0] == F_EQI ? s.freeEq() : q[0] == F_INS || q[0] == F_NXT ? s.freeInst() : s.freeTable(); if (f >= 0) { q[1] = (u8)f; lastV[6] = f; } } } break; }
    case 7: if (c == 0 && *p == 0xFF) *p = (u8)lastV[7] == 0 ? 6 : (u8)std::min(lastV[7], 0xFE); break;
  }
}
int UI::fxBuild() {  // fills the list for the cursor, returns the place of the command that is set
  int n; u8* q = gCell(gr(), scOff(view, selCol(gc())), n);
  fxList.clear(); fxGroup.clear(); int in = view == V_TABLE ? (tblN < 128 ? tblN : instN) : 0xFF; if (view == V_PHRASE) for (int x = phRow; x >= 0 && in == 0xFF; x--) in = s.phrase(phN, x)[2]; if (in > 127) in = instN; const u8* ins = s.inst(in);
  for (int i = 0; i < 33; i++) { fxList.push_back(SEQ_ORDER[i]); fxGroup.push_back(0); }
  if (ins[0] <= 6) { static const u8 ord[20] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 38, 39, 14, 15, 16, 17}; for (int i = 0; i < 20; i++) { u8 cm = (u8)(0x80 + ord[i]); const char* nm = instDef(ins[0]).cmd[ord[i] >= 38 ? ord[i] - 20 : ord[i]]; if (nm[0]) { fxList.push_back(cm); fxGroup.push_back(1); } } for (int i = 0; i < 20; i++) { fxList.push_back((u8)(0x92 + i)); fxGroup.push_back(2); } }
  for (int i = 0; i < 45; i++) { fxList.push_back(MIX_ORDER[i]); fxGroup.push_back(3); }
  int at = 0; for (size_t i = 0; i < fxList.size(); i++) if (fxList[i] == q[0]) at = (int)i; return at;
}
void UI::gEdit(int dx, int dy) {
  int n, r = gr(), c = gc(), sc = selCol(c), k = gKind(sc); u8* p = gCell(r, c, n); dy = -dy; int v = *p;
  switch (k) {
    case 5: v = std::max(0, std::min(254, (v == 0xFF ? lastV[0] : v) + dx + dy * 16)); *p = (u8)v; lastV[0] = v; break;
    case 6: v = std::max(0, std::min(254, (v == 0xFF ? lastPh : v) + dx + dy * 16)); *p = (u8)v; lastPh = v; break;
    case 0: if (v >= 0x80) v = lastV[2]; v = std::max(0, std::min(127, v + dx + dy * 12)); *p = (u8)v; lastV[2] = v; previewNote(); break;
    case 1: v = std::max(0, std::min(127, (v == 0xFF ? lastV[3] : v) + dx + dy * 16)); *p = (u8)v; lastV[3] = v; previewNote(); break;
    case 2: if (v == 0 && dy < 0) { poolPick = true; instN = 0; goView(V_POOL); return; } v = std::max(0, std::min(127, (v == 0xFF ? lastV[4] : v) + dx + dy * 16)); *p = (u8)v; lastV[4] = v; previewNote(); break;
    case 4: *p = (u8)(v + dx + dy * 12); break;
    case 3: {
      u8* q = gCell(r, scOff(view, sc), n);
      if (c == scOff(view, sc)) {
        int at = fxBuild(), N = (int)fxList.size();
        if (dy) { fxPop = true; fxStick = false; fxIdx = at; return; } at = (at + dx + N) % N; q[0] = fxList[at]; lastV[5] = q[0];
      } else { if (q[0] == 0xFF) { q[0] = (u8)lastV[5]; } q[1] = (u8)(q[1] + dx + dy * 16); lastV[6] = q[1]; }
      break; }
    case 7:
      if (c == 1) { *p = (u8)((*p + dx + dy + 4) & 3); break; } if (v == 0xFF) v = 6;
      if (dx) *p = (u8)std::max(0, std::min(254, v + dx)); else { int o = (r ^ 1); u8* q = s.groove(grvN) + o; if (*q != 0xFF && v + dy >= 0 && *q - dy >= 0) { *p = (u8)(v + dy); *q = (u8)(*q - dy); } else *p = (u8)std::max(0, std::min(254, v + dy)); } lastV[7] = *p; break;
  }
}
void UI::gCut() {
  if (sel) { gCopy(); sel = true; int a = std::min(selR0, gr()), b = std::max(selR0, gr()), x = std::min(selC0, selCol(gc())), y = std::max(selC0, selCol(gc())); for (int r = a; r <= b; r++) for (int c = x; c <= y; c++) gClear(r, c); sel = false; return; }
  if (view == V_SONG && rowSel) { s.rowMark[songRow] = 0; return; }
  int n, c = gc(), sc = selCol(c), k = gKind(sc); u8* p = gCell(gr(), c, n);
  if (k == 0 && preCell == p && H_(held, K_EDIT)) memcpy(p, preEdit, 3); preCell = nullptr;
  if (k == 0) { if (*p == 0xFF) *p = 0x80; else if (*p >= 0x80) *p = 0xFF; else { lastV[2] = p[0]; if (p[1] != 0xFF) lastV[3] = p[1]; if (p[2] != 0xFF) lastV[4] = p[2]; p[0] = p[1] = p[2] = 0xFF; } return; }
  if (k == 5 && *p != 0xFF) lastV[0] = *p; if (k == 6 && *p != 0xFF) { lastPh = *p; p[1] = 0; } if (k == 1 && *p != 0xFF) lastV[3] = *p; if (k == 2 && *p != 0xFF) lastV[4] = *p;
  if (k == 3) { u8* q = gCell(gr(), scOff(view, sc), n); if (q[0] != 0xFF) { lastV[5] = q[0]; lastV[6] = q[1]; } } if (k == 7 && c == 1) { *p = 0; return; } gClear(gr(), sc);
}
void UI::gCopy() {
  int a = std::min(selR0, gr()), b = std::max(selR0, gr()), x = std::min(selC0, selCol(gc())), y = std::max(selC0, selCol(gc())); clip = Clip(); clip.kind = 1; clip.w = y - x + 1; clip.h = b - a + 1;
  for (int c = x; c <= y; c++) clip.kinds.push_back((u8)gKind(c));
  for (int r = a; r <= b; r++) for (int c = x; c <= y; c++) { int n; u8* p = gCell(r, scOff(view, c), n); clip.cells.push_back(p[0]); clip.cells.push_back(gKind(c) == 3 ? p[1] : 0); }
  sel = false; say(fmt("COPIED %dX%d", clip.w, clip.h), 1);
}
void UI::gPaste() {
  if (!clip.kind) { say("NOTHING TO PASTE", 1); return; } int x = selCol(gc()), cols = view == V_SONG ? 8 : view == V_CHAIN ? 2 : view == V_PHRASE ? 6 : view == V_TABLE ? 5 : 1;
  if (gKind(x) != clip.kinds[0]) { int f = -1; for (int c = 0; c < cols; c++) if (gKind(c) == clip.kinds[0]) { f = c; break; } if (f < 0) { say("CANNOT PASTE HERE", 1); return; } x = f; }
  for (int r = 0; r < clip.h && gr() + r < gRows(); r++) for (int c = 0; c < clip.w && x + c < cols; c++) { if (gKind(x + c) != clip.kinds[c]) continue; int n; u8* p = gCell(gr() + r, scOff(view, x + c), n); size_t i = (size_t)(r * clip.w + c) * 2; p[0] = clip.cells[i]; if (clip.kinds[c] == 3) p[1] = clip.cells[i + 1]; }
}
void UI::gClone() {
  int n, sc = selCol(gc()), k = gKind(sc); u8* p = gCell(gr(), scOff(view, sc), n); sel = false;
  auto cpPh = [&](int src) { int f = s.freePhrase(); if (f >= 0) memcpy(s.phrase(f), s.phrase(src), 144); return f; };
  if (k == 5 && p[0] < 255) {
    if (cloneStage == 1) { int f = s.freeChain(); if (f < 0) { say("NO FREE CHAINS"); return; } cloneSrc = p[0]; memcpy(s.chain(f), s.chain(p[0]), 32); p[0] = (u8)f; cloneDst = f; say(fmt("CLONED CHAIN TO %02X", f)); cloneStage = 2; }
    else if (cloneStage == 2) { std::map<int, int> m; for (int r = 0; r < 16; r++) { u8* q = s.chain(cloneDst, r); if (q[0] == 0xFF) continue; if (!m.count(q[0])) { int f = cpPh(q[0]); if (f < 0) { say("NO FREE PHRASES"); return; } m[q[0]] = f; s.phrase(f); if (s.phraseEmpty(f)) { m[q[0]] = q[0]; } } q[0] = (u8)m[q[0]]; } say("CLONED CHAIN AND PHRASES"); cloneStage = 3; }
    else if (cloneStage == 3) { std::map<int, int> m; auto inst = [&](u8& v) { if (v > 127 || s.inst(v)[0] == IT_NONE) return; if (!m.count(v)) { int f = s.freeInst(); if (f < 0) return; memcpy(s.inst(f), s.inst(v), INST_SIZE); memcpy(s.table(f), s.table(v), 128); s.hyperShape[f] = s.hyperShape[v]; m[v] = f; } v = (u8)m[v]; }; for (int r = 0; r < 16; r++) { int q = s.chain(cloneDst, r)[0]; if (q == 0xFF) continue; for (int i = 0; i < 16; i++) { u8* o = s.phrase(q, i); inst(o[2]); for (int f = 0; f < 3; f++) if (o[3 + f * 2] == F_INS || o[3 + f * 2] == F_NXT) inst(o[4 + f * 2]); } } { std::lock_guard<std::mutex> l(e.lock); e.bindSamples(); } say("CLONED INSTRUMENTS TOO"); cloneStage = 0; }
  } else if (k == 6 && p[0] < 255) { int f = cpPh(p[0]); if (f >= 0) { p[0] = (u8)f; lastPh = f; say(fmt("CLONED PHRASE TO %02X", f)); } cloneStage = 0; }
  else if (k == 2 && p[0] < 128) { int f = s.freeInst(); if (f >= 0) { memcpy(s.inst(f), s.inst(p[0]), INST_SIZE); memcpy(s.table(f), s.table(p[0]), 128); s.hyperShape[f] = s.hyperShape[p[0]]; p[0] = (u8)f; lastV[4] = f; { std::lock_guard<std::mutex> l(e.lock); e.bindSamples(); } say(fmt("CLONED INSTRUMENT TO %02X", f)); } cloneStage = 0; }
  else if (k == 3 && (p[0] == F_TBL || p[0] == F_TBX)) { int f = s.freeTable(); if (f >= 0) { memcpy(s.table(f), s.table(p[1]), 128); p[1] = (u8)f; say(fmt("CLONED TABLE TO %02X", f)); } cloneStage = 0; }
  else if (k == 3 && (p[0] == F_GRV || p[0] == F_GGR)) { int f = s.freeGroove(); if (f >= 0) { memcpy(s.groove(f), s.groove(p[1] & 31), 16); s.d[O_GPPQ + f] = s.d[O_GPPQ + (p[1] & 31)]; p[1] = (u8)f; say(fmt("CLONED GROOVE TO %02X", f)); } cloneStage = 0; }
}
void UI::gInterp() {
  int a = std::min(selR0, gr()), b = std::max(selR0, gr()), x = selCol(gc()); if (selC0 != x || a == b) { say("SELECT ONE COLUMN TO INTERPOLATE"); return; } int k = gKind(x), n; u8 *p = gCell(a, scOff(view, x), n), *q = gCell(b, scOff(view, x), n);
  int o = k == 3 ? 1 : 0; if (p[0] == 0xFF || q[0] == 0xFF || (k == 0 && (p[0] > 127 || q[0] > 127))) { say("FIRST AND LAST ROW NEED VALUES"); return; } int va = p[o], vb = q[o]; if (k == 4) { va = (int8_t)va; vb = (int8_t)vb; } u8 cm = p[0];
  for (int r = a; r <= b; r++) { u8* c = gCell(r, scOff(view, x), n); if (k == 3) c[0] = cm; c[o] = (u8)std::lround(va + (vb - va) * (float)(r - a) / (b - a)); } sel = false;
}
void UI::gNudge(int dy) {
  int a = std::min(selR0, gr()), b = std::max(selR0, gr()), x = std::min(selC0, selCol(gc())), y = std::max(selC0, selCol(gc())); if (a == b) return;
  for (int c = x; c <= y; c++) { int w = gKind(c) == 3 ? 2 : 1, n; std::vector<u8> t; for (int r = a; r <= b; r++) { u8* p = gCell(r, scOff(view, c), n); t.insert(t.end(), p, p + w); } int h = b - a + 1; for (int r = 0; r < h; r++) memcpy(gCell(a + (r + dy + h) % h, scOff(view, c), n), &t[(size_t)r * w], w); }
}
void UI::gFill(int dx, int dy) {
  int a = std::min(selR0, phRow), b = std::max(selR0, phRow), x = std::min(selC0, selCol(phCol)), y = std::max(selC0, selCol(phCol)); if (x > 1) return; bool vel = x == 1;
  { int r0 = selR0, pr = phRow, pc = phCol, sc = selC0; gCopy(); sel = true; selR0 = r0; phRow = pr; phCol = pc; selC0 = sc; (void)y; }  // pasting afterwards undoes the fill
  int in = lastV[4], bn = lastV[2]; for (int r = a; r <= b; r++) { u8* p = s.phrase(phN, r); if (p[2] < 128) in = p[2]; if (p[0] < 128) { bn = p[0]; break; } } static const int maj[7] = {0, 2, 4, 5, 7, 9, 11}; static const int crd[4] = {0, 4, 7, 12}; Rng& R = rng;
  if (vel) { for (int r = a; r <= b; r++) { u8* p = s.phrase(phN, r); if (dx > 0) p[1] = R.uni() < .5f ? 0xFF : (u8)(0x30 + R.range(0x50)); else if (dy && p[1] != 0xFF) p[1] = (u8)std::max(1, std::min(127, p[1] - dy * R.range(24))); else if (dy) p[1] = (u8)(0x40 + R.range(0x40)); } return; }
  if (dx < 0) { fillMode = (fillMode + 1) % 5; static const char* nm[5] = {"EVERY STEP", "EVERY 2", "EVERY 4", "SCALE UP", "CHORD"}; say(std::string("FILL: ") + nm[fillMode], 1); int i = 0; for (int r = a; r <= b; r++, i++) { u8* p = s.phrase(phN, r); bool on = fillMode == 1 ? i % 2 == 0 : fillMode == 2 ? i % 4 == 0 : true; int nn = fillMode == 3 ? bn + maj[i % 7] + i / 7 * 12 : fillMode == 4 ? bn + crd[i % 4] : bn; p[0] = on ? (u8)std::min(127, nn) : 0xFF; p[1] = on ? (u8)lastV[3] : 0xFF; p[2] = on ? (u8)in : 0xFF; } }
  else if (dx > 0) { for (int r = a; r <= b; r++) { u8* p = s.phrase(phN, r); bool on = R.uni() < .45f; p[0] = on ? (u8)bn : 0xFF; p[1] = on ? (u8)(0x40 + R.range(0x40)) : 0xFF; p[2] = on ? (u8)in : 0xFF; } }
  else for (int r = a; r <= b; r++) { u8* p = s.phrase(phN, r); if (p[0] < 128) p[0] = (u8)std::max(0, std::min(127, bn - dy * (maj[R.range(7)] + 12 * R.range(2)))); }
}

// ---------------------------------------------------------------- drawing
void UI::brackets(float c, float r, float w) {
  if (!draw) return; c = X(c); float x0 = c * 12.f - 3, y0 = r * 14.f - 2.5f, x1 = (c + w) * 12.f, y1 = r * 14.f + 15.5f, l = 3.4f; Col k = col(T_CUR);
  g.line(x0, y0 + l, x0, y0, 1.3f, k); g.line(x0, y0, x0 + l, y0, 1.3f, k); g.line(x1 - l, y0, x1, y0, 1.3f, k); g.line(x1, y0, x1, y0 + l, 1.3f, k); g.line(x0, y1 - l, x0, y1, 1.3f, k); g.line(x0, y1, x0 + l, y1, 1.3f, k); g.line(x1 - l, y1, x1, y1, 1.3f, k); g.line(x1, y1, x1, y1 - l, 1.3f, k);
}
void UI::bar(float c, float r, float w, float v, bool bip, bool f) {
  if (!draw) return; float x = X(c) * 12.f, y = r * 14.f + 3, W_ = (X(c + w) - X(c)) * 12.f; Col k = f ? col(T_CUR) : col(T_SCOPE); v = clampf(v, 0, 1);
  if (bip) { float m = x + W_ / 2, q = x + W_ * v; g.rect(std::min(m, q), y, std::max(1.2f, std::fabs(q - m)), 9, k); } else g.rect(x, y, std::max(1.2f, W_ * v), 9, k);
}
void UI::gridDraw() {
  int top = 0; if (view == V_SONG) { if (songRow < songTop) songTop = songRow; if (songRow > songTop + 15) songTop = songRow - 15; top = songTop; }
  const float *pc = PHC, *tc = TBC; Col dim = col(T_INFO), def = col(T_DEF), emp = col(T_EMPTY), val = col(T_VAL), cu = col(T_CUR), play = col(T_PLAY); int cr = gr(), cc = gc(), cs = selCol(cc); bool blink = std::fmod(now, .4) < .2;
  auto hd = [&](float c, const char* t, bool on) { T(c, 5, t, on ? cu : dim); };
  if (sel) { int a = std::min(selR0, cr), b = std::max(selR0, cr), x = std::min(selC0, cs), y = std::max(selC0, cs); a = std::max(a, top); b = std::min(b, top + 15); auto cx = [&](int sc, bool end) -> float { if (view == V_SONG) return songCol(sc) + (end ? 2 : 0); if (view == V_CHAIN) return sc ? (end ? 8.f : 6.f) : (end ? 5.f : 3.f); if (view == V_GROOVE) return end ? 5.f : 3.f; int o = scOff(view, sc); float c0 = view == V_PHRASE ? pc[o] : tc[o]; return c0 + (end ? (view == V_PHRASE ? (sc == 0 ? 3 : sc < 3 ? 2 : 5) : sc < 2 ? 2 : 5) : 0); };
    if (b >= a) { float X = cx(x, false) * 12.f - 4, X1 = cx(y, true) * 12.f + 1, Y = (6 + a - top) * 14.f - 2, Y1 = (7 + b - top) * 14.f + 1; Col k = col(T_SEL); g.rect(X, Y, X1 - X, Y1 - Y, fade(k, .13f)); g.line(X, Y, X1, Y, 1, k); g.line(X, Y1, X1, Y1, 1, k); g.line(X, Y, X, Y1, 1, k); g.line(X1, Y, X1, Y1, 1, k); } }
  if (view == V_SONG) {
    title(e.live ? "LIVE" : "SONG"); if (rowSel) T(10, 3, "ROW", cu); if (trackSel) T(10, 3, "TRACK", cu);
    for (int t = 0; t < 8; t++) { hd(songCol(t), fmt("%d", t + 1).c_str(), t == trk); if (!e.audible(t)) T(songCol(t) + 1, 5, ((e.mute >> t) & 1) ? "M" : "", def); else if ((e.solo >> t) & 1) T(songCol(t) + 1, 5, "S", def); }
    for (int i = 0; i < 16; i++) {
      int r = top + i; if (r > 255) break; int rm = s.rowMark[r] % 12; Col rc = r == cr ? cu : rm ? col(rm) : dim; T(1, 6 + i, hex2(r), rc); if (rm) g.rect(6, (6 + i) * 14.f + 3, 3, 9, col(rm));
      if (rowSel && r == cr) g.rect(10, (6 + i) * 14.f - 1, 384, 15, fade(cu, .15f));
      for (int t = 0; t < 8; t++) {
        int c = s.row(r)[t]; bool f = r == cr && t == trk && !rowSel; Track& k = e.tr[t]; if (k.on && (k.mode == PM_SONG || (k.mode == PM_CHAIN && k.chain == c)) && k.songRow == r) T(songCol(t) - 1.15f, 6 + i, ">", play); else if (k.on && k.queue == r && blink) T(songCol(t) - 1.15f, 6 + i, ">", play);
        Col x = c == 0xFF ? emp : s.chainMark[c] ? col(T_TITLE) : s.chainHasNotes(c) ? val : dim; T(songCol(t), 6 + i, c == 0xFF ? "--" : hex2(c), f ? cu : x); if (f) brackets(songCol(t), 6.f + i, 2); if (trackSel && t == trk) g.rect(songCol(t) * 12.f - 3, (6 + i) * 14.f, 27, 14, fade(cu, .12f));
      }
    }
    if (H_(held, K_OPT) && !e.playing() && !sel) { int tk = 0, r = songRow; while (r > 0 && s.row(r - 1)[trk] != 0xFF) r--; for (; r < 256 && s.row(r)[trk] != 0xFF && r <= songRow; r++) { int c = s.row(r)[trk]; for (int q = 0; q < 16 && s.chain(c, q)[0] != 0xFF; q++) tk += 96; } hint = fmt("TRACK%d TIME:%02d:%05.2f TICKS:%d", trk + 1, (int)(tk * 2.5 / s.tempo()) / 60, std::fmod(tk * 2.5 / s.tempo(), 60.0), tk); hintT = .2; }
  } else if (view == V_CHAIN) {
    int uses = 0; for (int i = 0; i < 2048; i++) uses += s.d[O_SONG + i] == chainN; title(fmt("CHAIN %02X%s", chainN, uses > 1 ? "*" : uses ? "" : " NOT IN SONG")); hd(3, "PH", cc == 0); hd(6, "TSP", cc == 1);
    for (int r = 0; r < 16; r++) { u8* p = s.chain(chainN, r); Track& k = e.tr[trk]; T(1, 6 + r, fmt("%X", r), r == cr ? cu : dim); if (k.on && k.mode != PM_PHRASE && k.chain == chainN && k.chainRow == r) T(2, 6 + r, ">", play); bool f0 = r == cr && cc == 0, f1 = r == cr && cc == 1; T(3, 6 + r, p[0] == 0xFF ? "--" : hex2(p[0]), f0 ? cu : p[0] == 0xFF ? emp : val); T(6, 6 + r, hex2(p[1]), f1 ? cu : p[1] ? val : dim); if (f0) brackets(3, 6.f + r, 2); if (f1) brackets(6, 6.f + r, 2); }
    int c = s.chain(chainN, cr)[0]; if (c < 255) for (int r = 0; r < 16; r++) { u8* p = s.phrase(c, r); T(12, 6 + r, noteName(p[0]), p[0] == 0xFF ? emp : def); T(16.4f, 6 + r, p[2] == 0xFF ? "--" : hex2(p[2]), p[2] == 0xFF ? emp : def); for (int f = 0; f < 3; f++) if (p[3 + f * 2] != 0xFF) T(20.2f + f * 4.7f, 6 + r, fxName(p[3 + f * 2], p[2] < 128 ? s.inst(p[2]) : s.inst(instN)), mixCol(dim, emp, .3f)); else T(20.2f + f * 4.7f, 6 + r, "---", emp); }
    if (c < 255) T(12, 5, fmt("PHRASE %02X", c), dim);
  } else if (view == V_PHRASE || view == V_TABLE) {
    bool ph = view == V_PHRASE; int nFx = ph ? 3 : 2; const float* cX = ph ? pc : tc; int uses = 0; if (ph) for (int c = 0; c < N_CHAIN; c++) for (int r = 0; r < 16; r++) uses += s.chain(c, r)[0] == phN; title(ph ? fmt("PHRASE %02X%s", phN, uses > 1 ? "*" : uses ? "" : " UNUSED") : fmt("TABLE %02X", tblN));
    if (!ph && tblN < 128 && s.inst(tblN)[0] != IT_NONE) T(11, 3, getStr(s.inst(tblN) + 1, 12), dim);
    hd(cX[0], "N", cc == 0); hd(cX[1], "V", cc == 1); if (ph) hd(cX[2], "I", cc == 2); for (int f = 0; f < 3; f++) hd(cX[nFx + f * 2], fmt("FX%d", f + 1).c_str(), cs == nFx + f); int in = ph ? 0xFF : (tblN < 128 ? tblN : instN);
    for (int r = 0; r < 16; r++) {
      u8* p = ph ? s.phrase(phN, r) : s.table(tblN, r); T(1, 6 + r, fmt("%X", r), r == cr ? cu : r % 4 == 0 ? def : dim); Track& k = e.tr[trk];
      if (ph) { if (k.on && k.phrase == phN && k.phRow == r) T(2, 6 + r, ">", play); else for (int t = 0; t < 8; t++) if (t != trk && e.tr[t].on && e.tr[t].phrase == phN && e.tr[t].phRow == r) { T(2, 6 + r, ">", dim); break; } if (p[2] < 128) in = p[2]; }
      else for (int q = 0; q < 2; q++) { TableRun& tb = q ? k.aux : k.tab; if (tb.tbl == tblN && e.vc[trk].active) { if (tb.pos[0] == r) T(2, 6 + r, ">", play); for (int f = 0; f < 3; f++) if (tb.pos[f] == r) T(cX[2 + f * 2] - 1, 6 + r, ">", play); } }
      for (int c = 0; c < (ph ? 9 : 8); c++) {
        std::string t; int w = 2; Col k2 = val; int v = p[c]; if (ph ? c == 0 : false) { t = noteName(v); w = 3; if (v == 0xFF) k2 = emp; } else if (!ph && c == 0) { t = v ? hex2(v) : "--"; if (!v) k2 = emp; } else if (c < nFx) { t = v == 0xFF ? "--" : hex2(v); if (v == 0xFF) k2 = emp; }
        else if (((c - nFx) & 1) == 0) { t = fxName((u8)v, in < 128 ? s.inst(in) : s.inst(instN)); w = 3; if (v == 0xFF) k2 = emp; } else { t = hex2(v); if (p[c - 1] == 0xFF) k2 = mixCol(dim, emp, .35f); }
        bool f = r == cr && c == cc; T(cX[c], 6 + r, t, f ? cu : k2); if (f && !sel) brackets(cX[c], 6.f + r, (float)w);
      }
      if (ph && r == 0) for (int f = 0; f < 3; f++) if (k.lane[f].rep && k.on) T(cX[nFx + f * 2] + 3, 5, "^^", play);
    }
    if (!sel && cs >= nFx) { u8* q = (ph ? s.phrase(phN, cr) : s.table(tblN, cr)) + nFx + (cs - nFx) * 2; int i2 = ph ? 0xFF : in; if (ph) for (int r = cr; r >= 0 && i2 > 127; r--) i2 = s.phrase(phN, r)[2]; if (q[0] != 0xFF) { hint = fxHelp(q[0], q[1], s.inst(i2 < 128 ? i2 : instN), !ph, s); hintT = .1; } }
    else if (ph && !sel) { int i2 = s.phrase(phN, cr)[2]; if (i2 < 128 && cc == 2) { hint = s.inst(i2)[0] == IT_NONE ? std::string("EMPTY INSTRUMENT") : fmt("%s %s", instDef(s.inst(i2)[0]).name, getStr(s.inst(i2) + 1, 12).c_str()); hintT = .1; } }
  } else {
    title(fmt("GROOVE %02X", grvN)); hd(3, "TIC", cc == 0); hd(7, "PPQ", cc == 1); hd(11, "SWING", false); int sum = 0, n = 0; u8* p = s.groove(grvN); for (int r = 0; r < 16 && p[r] != 0xFF; r++) { sum += p[r]; n++; } int tot = 0; if (n) for (int i = 0; i < 16; i++) tot += p[i % n];
    for (int r = 0; r < 16; r++) { T(1, 6 + r, fmt("%X", r), r == cr ? cu : dim); bool f = r == cr && cc == 0; for (int t = 0; t < 8; t++) if (t == trk && e.tr[t].on && e.tr[t].groove == grvN && e.tr[t].gpos == r) T(2, 6 + r, ">", play); T(3, 6 + r, p[r] == 0xFF ? "--" : hex2(p[r]), f ? cu : p[r] == 0xFF ? emp : val); if (f) brackets(3, 6.f + r, 2); }
    { hd(18, "TIMING", false); float a = 18 * 12.f, w = 14.6f * 12, at = 0; for (int r = 0; r < 16 && n && tot; r++) { float q = p[r % n] * w / tot; bool run_ = e.tr[trk].on && e.tr[trk].groove == grvN && e.tr[trk].gpos == r % n; g.rect(a, (6 + r) * 14.f + 7, w, 1, fade(dim, .25f)); if (q > 0) g.rect(a + at, (6 + r) * 14.f + 2, std::max(1.f, q - 1), 11, run_ ? play : r == cr ? cu : r < n ? col(T_SCOPE) : fade(col(T_SCOPE), .4f)); at += q; } }  // where each step falls in the phrase
    T(7, 6, fmt("%d", s.groovePPQ(grvN)), cr == 0 && cc == 1 ? cu : val); if (cr == 0 && cc == 1) brackets(7, 6, 3); if (n >= 2 && p[0] + p[1]) T(11, 6, fmt("%.1f%%", 100.f * p[0] / (p[0] + p[1])), def); hint = fmt("TICKS PER PHRASE:%d (%s)", tot, tot == 4 * s.groovePPQ(grvN) ? "ONE BAR" : "NOT ONE BAR"); hintT = .1;
  }
}
// The title row beside the camera. Words that would sit under it continue on its other side
void UI::headText(float x, const std::string& t, Col k) {
  const float y = 42 + headDy(), a = (holeX - holeR * 1.3f - g.ox) / g.sx, b = (holeX + holeR * 1.3f - g.ox) / g.sx; size_t i = 0;
  while (i < t.size()) { size_t e_ = t.find(' ', i); if (e_ == std::string::npos) e_ = t.size(); const float w = (e_ - i) * 12.f - 2; if (holeR > 0 && x < b && x + w > a) x = b; g.text(x, y, t.substr(i, e_ - i), k); x += (e_ - i + 1) * 12.f; i = e_ + 1; }
}
// Gravitational lens: light that passes the hole at distance d is seen at (d +- sqrt(d*d + 4*E*E)) / 2. The first image
// is always outside the ring E, so nothing is ever hidden. The second, fainter one is on the opposite side
void UI::waveLine(const float* x, const float* y, int n, float lw, Col k) {
  const float E = holeR * 1.4f; auto dist = [&](float a, float b) { return std::hypot(a - holeX, b - holeY); };
  auto lens = [&](float a, float b, int sg, float& ox_, float& oy_) { float dx = a - holeX, dy = b - holeY, d = std::hypot(dx, dy); if (d < .01f) { dx = 0; dy = -1; d = 1; } const float q = std::hypot(a - holeX, b - holeY), th = (q + sg * std::sqrt(q * q + 4 * E * E)) * .5f; ox_ = holeX + dx / d * th; oy_ = holeY + dy / d * th; return std::fabs(th); };
  for (int i = 1; i < n; i++) {
    const float d = holeR > 0 && portrait && view != V_TRACKS ? std::min(dist(x[i - 1], y[i - 1]), dist(x[i], y[i])) : 1e9f; if (d > E * 9) { g.lineD(x[i - 1], y[i - 1], x[i], y[i], lw, k); continue; }
    const int m = d < E * 3.5f ? 14 : 3;
    for (int sg = 1; sg >= -1; sg -= 2) {
      if (sg < 0 && d > E * 3.5f) break; float px = 0, py = 0, pr = 0;
      for (int j = 0; j <= m; j++) { const float f = j / (float)m; float qx, qy; const float r = lens(x[i - 1] + (x[i] - x[i - 1]) * f, y[i - 1] + (y[i] - y[i - 1]) * f, sg, qx, qy);
        if (j && std::hypot(qx - px, qy - py) < E * .8f && std::min(r, pr) > holeR * 1.06f) { const float near_ = std::exp(-std::fabs(r - E) / (E * .45f)); Col c = mixCol(k, 0xFF000000u | 0xFFFFFF, .5f * near_); g.lineD(px, py, qx, qy, lw * (1 + .35f * near_), sg > 0 ? c : fade(c, .65f)); }
        px = qx; py = qy; pr = r; } } }
}
// Ring of light and sparks that fall in. Turns and glows with the loudness
void UI::drawHole(float lv) {
  if (holeR <= 0) return; holePh += (float)clampf((float)(now - holeT), 0.f, .1f) * (.5f + 4.5f * lv); holeT = now; const float E = holeR * 1.4f; const Col hot = mixCol(col(T_SCOPE), 0xFFFFFFFF, .45f);
  const int N = 72; auto ring = [&](float r0, float rm, float r1, auto col_) { for (int i = 0; i < N; i++) { const float a = i * 2 * PI_F / N, b = (i + 1) * 2 * PI_F / N; const Col p = col_(a), q = col_(b); g.bandD(holeX, holeY, r0, rm, a, b, fade(p, 0), p, fade(q, 0), q); g.bandD(holeX, holeY, rm, r1, a, b, p, fade(p, 0), q, fade(q, 0)); } };
  ring(holeR, E * 1.02f, E * (1.75f + .35f * lv), [&](float) { return fade(col(T_SCOPE), .10f + .26f * lv); });
  if (lv > .02f) for (int i = 0; i < 16; i++) { float t = i * .618f + holePh * .16f; t -= std::floor(t); const float r = E * (2.05f - 1.0f * t * t), an = i * 2.399f + holePh * .5f + t * t * 5, s_ = 1.6f + 1.6f * t; g.rectD(holeX + std::cos(an) * r - s_ / 2, holeY + std::sin(an) * r - s_ / 2, s_, s_, fade(hot, std::sin(t * PI_F) * std::min(1.f, lv * 1.6f))); }
  g.discD(holeX, holeY, holeR * 1.04f, 0xFF000000); const float rr = holeR * 1.13f, wd = 2.1f * dens;
  ring(rr - wd * .5f, rr, rr + wd * 1.3f, [&](float a) { const float dop = .5f + .5f * std::cos(a - holePh); return fade(mixCol(col(T_SCOPE), 0xFFFFFFFF, .2f + .65f * dop), std::min(1.f, (.35f + .75f * lv) * (.25f + .75f * dop))); });
}
void UI::scopeLine() {
  int t = (view >= V_CHAIN && view <= V_TABLE) || view == V_MODS || view == V_GROOVE ? trk : -1; e.scopeTrack = t; u32 w = e.scopeW.load(std::memory_order_acquire); float b[560]; float pk = 0; const int N = 480;
  int st = -1; for (int i = 0; i < 400; i++) { float a = e.scope[(w - 960 + i) & 1023], c = e.scope[(w - 959 + i) & 1023]; if (a <= 0 && c > 0) { st = i; break; } } if (st < 0) st = 0;
  for (int i = 0; i <= N; i++) { b[i] = e.scope[(w - 960 + st + i) & 1023]; pk = std::max(pk, std::fabs(b[i])); } Col k = pk < .002f ? fade(col(T_SCOPE), .35f) : col(T_SCOPE);
  if (portrait) {
    const bool low = headUp(); const float cy = low ? g.oy + 51.5f * g.sy : topMid(), a = low ? 13.5f * g.sy : topBand * .46f; float X_[N / 2 + 1], Y_[N / 2 + 1]; int n = 0; for (int i = 0; i <= N; i += 2, n++) { X_[n] = W * i / (float)N; float q = 1; if (!low && holeR > 0) { q = clampf((std::fabs(X_[n] - holeX) - holeR * 1.2f) / (holeR * 3.5f), 0, 1); q = .24f + .76f * q * q * (3 - 2 * q); } Y_[n] = cy - clampf(b[i] * 1.5f, -1, 1) * a * q; }  // calmer near the camera, so the bend stays on the screen
    waveLine(X_, Y_, n, 1.1f * g.ln(), k); if (!low) drawHole(clampf(std::sqrt(std::max(e.mMix[0], e.mMix[1])), 0, 1)); return; }
  float x0 = std::max(headEnd + 16, 120.f), x1 = 398, py = 0; if (x1 - x0 < 40) return; for (int i = 0; i <= N; i += 2) { float x = x0 + i, y = 51 - clampf(b[i] * 20.f, -13, 13); if (x > x1) break; if (i) g.line(x - 2, py, x, y, 1.1f, k); py = y; }
}
static const char* MM[5] = {"S", "C", "P", "I", "T"};
// Where you are, like on the M8: the main row S C P I T, with the screens above and below the current column
void UI::miniLetters(float x0, float y0, float row) {
  const Col dim = col(T_INFO), cu = col(T_CUR); const int hv = homeView(), x = miniCol(); auto L = [&](int c, int r, const char* t, bool on) { g.text(x0 + c * 12, y0 + r * row, t, on ? cu : dim); };
  for (int i = 0; i < 5; i++) L(i, 2, MM[i], hv == i); L(x, 1, x == 2 ? "G" : x >= 3 ? "M" : "P", hv == V_PROJECT || hv == V_GROOVE || hv == V_MODS);
  if (hv == V_GROOVE || hv == V_SCALE || hv == V_MODS || hv == V_POOL) L(x, 0, x == 2 ? "S" : "P", hv == V_SCALE || hv == V_POOL); L(x, 3, "V", hv == V_MIXER); if (hv == V_MIXER || hv == V_FX) L(x, 4, "X", hv == V_FX);
}
void UI::minimap() {
  Col dim = col(T_INFO), cu = col(T_CUR), val = col(T_VAL); int hv = homeView();
  if (narrow) {  // thumb sized tabs, and the letters that show where you are
    static const char* TN[5] = {"SONG", "CHAIN", "PHRASE", "INST.", "TABLE"}; int at = depthOf(hv); float y = tabRow() * 14, h = 36;
    for (int i = 0; i < 5; i++) { float x = 8 + i * 76.8f, w = 73.f; bool me = hv == i, near_ = !me && at == i; g.rect(x, y, w, h, fade(me ? cu : col(T_DEF), me ? .28f : near_ ? .26f : .13f)); if (me) g.rect(x, y, w, 2, cu); g.text(x + (w - strlen(TN[i]) * 12.f + 3) / 2, y + (h - 14) / 2 + 1, TN[i], me ? cu : val); }
    if (tut >= 0) return; miniLetters(317, (STRIP - .25f) * 14, 11.9f); return;
  }
  // landscape: the small map shows where you are, tapping anywhere on it opens the big one
  g.rect(402, 17.4f * 14, 70, 5.9f * 14, fade(col(T_DEF), .10f)); miniLetters(408, 18 * 14, 14);
}
void UI::sidePanel() {
  Col dim = col(T_INFO), cu = col(T_CUR), val = col(T_VAL), pl = col(T_PLAY); const float S0 = STRIP; if (!narrow || tut < 0) T(narrow ? 18 : 34, narrow ? S0 + 3.2f : 5, fmt("T>%03d", (int)(e.bpm + .5f)), dim);
  if (narrow && tut >= 0) { if (view == V_SONG || view == V_CHAIN || view == V_PHRASE || view == V_INST) for (int c = 0; c < 2; c++) g.rect(338, 42 + headDy() + c * 6.5f, clampf(std::sqrt(e.mMix[c]), 0, 1) * 49, 5.6f, col(T_LO)); minimap(); return; }
  if (narrow) g.line(12, S0 * 14 - 7, 390, S0 * 14 - 7, 1, fade(dim, .35f)); bool keys[12] = {false}; static int prev[8]; static double dotT[8];
  for (int t = 0; t < 8; t++) { int n = e.shownNote(t); bool au = e.audible(t); int tc = narrow ? 1 + (t & 3) * 6 : 34; float tr = narrow ? S0 + (t >> 2) * 1.15f : 7.f + t; T(tc, tr, fmt("%d", t + 1), !au ? col(T_EMPTY) : t == trk ? cu : dim); T(tc + 2, tr, n < 0 ? "---" : noteName(n), n < 0 ? col(T_EMPTY) : au ? val : dim); if (n >= 0) { keys[n % 12] = true; if (e.vc[t].age < 60 && n != -1) { if (prev[t] != e.vc[t].age / 1000 + n) dotT[t] = now; } } if (n >= 0 && e.vc[t].age < 90) g.rect((tc + 1) * 12.f + 3, tr * 14.f + 5, 3.5f, 3.5f, pl); prev[t] = n; }
  float x0 = narrow ? 12.f : 408.f, y0 = narrow ? (S0 + 2.9f) * 14 : 222.f, kw = narrow ? 26.f : 8.1f; Col ln = mixCol(dim, col(T_BG), .25f); g.line(x0, y0, x0 + 7 * kw, y0, 1, ln); g.line(x0, y0 + 20, x0 + 7 * kw, y0 + 20, 1, ln); static const int wk[7] = {0, 2, 4, 5, 7, 9, 11}, bk[5] = {1, 3, 6, 8, 10}; static const float bx[5] = {.66f, 1.66f, 3.66f, 4.66f, 5.66f};
  for (int i = 0; i <= 7; i++) g.line(x0 + i * kw, y0, x0 + i * kw, y0 + 20, 1, ln); for (int i = 0; i < 7; i++) if (keys[wk[i]]) g.rect(x0 + i * kw + 1.6f, y0 + 14, kw - 3.2f, 5, cu); for (int i = 0; i < 5; i++) g.rect(x0 + bx[i] * kw, y0, kw * .68f, 12, keys[bk[i]] ? cu : ln);
  const float mtx = narrow ? 338.f : 409.f;
  if (view == V_SONG || view == V_CHAIN || view == V_PHRASE || view == V_TABLE || view == V_INST || view == V_MODS || view == V_PROJECT) for (int c = 0; c < 2; c++) {  // output meter
    float v = clampf(std::sqrt(e.mMix[c]), 0, 1), y = 42 + headDy() + c * 6.5f; int n = (int)(v * 24); for (int i = 0; i < n; i++) { float f = i / 23.f; g.rect(mtx + i * 2.05f, y, 2.1f, 5.6f, f < .75f ? mixCol(col(T_LO), col(T_MID), f / .75f) : mixCol(col(T_MID), col(T_PEAK), (f - .75f) * 4)); } if (e.clipped && std::fmod(now, 1) < .9) g.rect(mtx + 25 * 2.05f, y, 2.2f, 5.6f, col(T_PEAK)); }
  minimap();
}
void UI::fxPopup() {
  static const char* GN[4] = {"Sequencer", "This instrument", "Instrument mods", "Mixer and effects"}; int in = view == V_TABLE ? (tblN < 128 ? tblN : instN) : 0xFF; if (view == V_PHRASE) for (int x = phRow; x >= 0 && in > 127; x--) in = s.phrase(phN, x)[2]; if (in > 127) in = instN; const u8* ins = s.inst(in);
  // full name, what it does, an example. The space is the same for every command, so the list below stays where it is
  FxInfo f = fxInfo(fxList[fxIdx], ins, view == V_TABLE); const bool nar = narrow; const float w = nar ? 380.f : 450.f, y0 = 2.8f * 14, lh = g.readLine() / g.sy, bottom = !nar ? 23.4f : tut >= 0 ? STRIP - .6f : tabRow() + 2.3f;
  const int per = fxPer(), n = (int)fxList.size(); int rows = 0, heads = 0; for (int q = 0; q < 4; q++) { int c = (int)std::count(fxGroup.begin(), fxGroup.end(), q); rows += (c + per - 1) / per; heads += c > 0; }
  const float want = (nar ? 5.5f : 4.5f) * lh / 14, r0 = 2.8f + std::min(want, bottom - 2.8f - (rows + heads * .9f) * .92f), room = (r0 - 2.8f) * 14 - 5; float z = 1, hn = 0;
  for (; z > .6f; z -= .04f) { hn = lh * 1.12f * z; if (hn + para(0, 0, w, f.text, 0, z, 0, false) + (f.ex.empty() ? 0 : 2 + para(0, 0, w, f.ex, 0, z, 0, false)) <= room) break; } fxFit = z;
  float y = y0, nx = 12 + g.readW(f.name, 1.18f * z) / g.sx + 10; g.readD(g.ox + 12 * g.sx, g.oy + (y - 2) * g.sy, f.name, col(T_TITLE), 1.18f * z); g.readD(g.ox + nx * g.sx, g.oy + y * g.sy, f.code, col(T_DEF), z); y += hn; y += para(12, y, w, f.text, col(T_VAL), z) + 2; if (!f.ex.empty()) para(12, y, w, f.ex, col(T_CUR), z);
  g.line(12, r0 * 14 - 2, 12 + w, r0 * 14 - 2, 1, fade(col(T_INFO), .35f));
  const float dr = std::min(1.25f, (bottom - r0) / (rows + heads * .9f)), step = (w + 8) / per; fxRow = dr * 14; fxPos.assign(n, {0.f, 0.f}); float r = r0 + .1f; const int gi = fxGroup[fxIdx];
  for (int q = 0; q < 4; q++) {
    if (!std::count(fxGroup.begin(), fxGroup.end(), q)) continue; const float hz = std::min(.86f, dr * .9f * 14 / lh * 1.1f); g.readD(g.ox + 12 * g.sx, g.oy + (r + dr * .45f) * 14 * g.sy - g.readLine(hz) * .5f, GN[q], q == gi ? col(T_TITLE) : col(T_DEF), hz); r += dr * .9f; int c = 0;
    for (int i = 0; i < n; i++) if (fxGroup[i] == q) { const bool on = i == fxIdx; const float x = 12 + c * step, ty = (r + dr * .5f) * 14 - 7; fxPos[i] = {x, ty}; if (on) g.rect(x - 4, ty - 1.5f, 42, 17, fade(col(T_CUR), .22f)); g.text(x, ty, fxName(fxList[i], ins), on ? col(T_CUR) : col(T_VAL)); if (on) brackets(x / 12, ty / 14, 3); if (fxList[i] == F_RET && q == 0) { tutFxX = x - 4; tutFxY = ty - 3; } if (++c == per) { c = 0; r += dr; } } if (c) r += dr; }
}
// puts the marked command into the cell
void UI::fxPick() {
  fxPop = fxStick = false; const u8 c = fxList[fxIdx]; if (view != V_PHRASE && view != V_TABLE) return; int n; u8* q = gCell(gr(), scOff(view, selCol(gc())), n); if (q[0] == 0xFF) q[1] = 0; q[0] = c; lastV[5] = c; lastV[6] = q[1];
}
void UI::fxCancel() { fxPop = fxStick = false; if (view != V_PHRASE && view != V_TABLE) return; int n; memcpy(gCell(gr(), scOff(view, selCol(gc())), n), fxWas, 2); }  // the first tap may have filled the cell
// a tap marks a command, a second tap on it uses it
bool UI::fxTap(float lx, float ly) {
  for (int i = 0; i < (int)fxPos.size(); i++) { if (lx < fxPos[i].first - 5 || lx > fxPos[i].first + 40 || std::fabs(ly - fxPos[i].second - 7) > fxRow * .5f) continue; if (i == fxIdx && fxStick) fxPick(); else fxIdx = i; return true; } return false;
}
const char* UI::btnLabel(int key, bool& dim) {
  dim = false; if (fxPop && fxStick && !dlg && !help) return key == K_EDIT ? "USE" : key == K_OPT ? "BACK" : nullptr; if (dlg || kbOn || help || fxPop || poolPick || rState == 1 || muteHold) return nullptr; if (key == K_PLAY) return view == V_SONG && !e.live && H_(held, K_SHIFT) ? "PLAY ONE" : nullptr; if (key != K_OPT && key != K_EDIT) return nullptr; bool sh = H_(held, K_SHIFT), grid = isGrid(), opt = key == K_OPT;
  if (grid && H_(held, K_EDIT) && !sh && !poolPick) return opt && now - edAt > .15 ? "DELETE" : nullptr;
  if (grid && sel && !sh) return opt ? "COPY" : nullptr; if (!sh) return nullptr;
  if (grid && opt) return !sel ? "SELECT" : selMode == 0 ? "ROW" : selMode == 1 ? "ALL" : "CELL";
  if (grid) { if (cloneStage) { int n, k = gKind(selCol(gc())); u8* p = gCell(gr(), scOff(view, selCol(gc())), n); bool ok = k == 5 || k == 6 ? p[0] < 255 : k == 2 ? p[0] < 128 : k == 3 && (p[0] == F_TBL || p[0] == F_TBX || p[0] == F_GRV || p[0] == F_GGR); return ok ? "CLONE" : nullptr; } if (sel) return "FILL"; dim = !clip.kind; return "PASTE"; }
  switch (view) {
    case V_INST: if (!opt) dim = instClip.empty() && opClip.empty() && chordClip.empty(); return opt ? "COPY" : "PASTE"; case V_MODS: if (!opt) dim = modClip.empty(); return opt ? "COPY" : "PASTE"; case V_EQ: if (!opt) dim = eqClip.empty(); return opt ? "COPY" : "PASTE";
    case V_MIXER: case V_PROJECT: if (!opt) dim = snap.empty(); return opt ? "STORE" : "RECALL"; case V_FILES: return opt ? "SORT" : nullptr; }
  return nullptr;
}
void UI::keyboard() {
  if (!draw || !(held || true)) return; if (!kbOn) return; static const char* Q[4] = {"1234567890", "QWERTYUIOP", "ASDFGHJKL-", "ZXCVBNM_.#"}; static const char* A[4] = {"1234567890", "ABCDEFGHIJ", "KLMNOPQRST", "UVWXYZ-_.#"};
  T(1, 3, kbLabel, col(T_TITLE)); std::string t = kbText; while ((int)t.size() < std::min(kbMax, 38)) t += '-'; T(1, 5, t.substr(0, 38), col(T_VAL)); if (std::fmod(now, .8) < .5) g.rect(12.f + std::min<size_t>(kbText.size(), 37) * 12.f, 5 * 14.f + 13, 10, 1.5f, col(T_CUR));
  for (int y = 0; y < 4; y++) for (int x = 0; x < 10; x++) { bool f = kbX == x && kbY == y; float px = 36 + x * 36.f, py = 120 + y * 28.f; g.text(px, py, std::string(1, (kbAbc ? A : Q)[y][x]), f ? col(T_CUR) : col(T_VAL)); if (f) { g.rect(px - 10, py - 6, 30, 25, fade(col(T_CUR), .16f)); } }
  struct K { int a, b; const char* t; int y; } ks[] = {{0, 5, "SPACE", 4}, {5, 10, "DELETE", 4}, {0, 3, "ABC", 5}, {3, 5, "RND", 5}, {5, 7, "CLR", 5}, {7, 10, "DONE", 5}};
  for (auto& k : ks) { bool f = kbY == k.y && kbX >= k.a && kbX < k.b; float px = 26 + k.a * 36.f, py = 120 + k.y * 28.f; g.rect(px, py - 6, (k.b - k.a) * 36.f - 5, 25, fade(col(f ? T_CUR : T_INFO), f ? .25f : .16f)); g.text(px + 8, py, k.y == 5 && k.a == 0 && kbAbc ? "QWERTY" : k.t, f ? col(T_CUR) : col(T_DEF)); }
  T(1, 21, "EDIT:TYPE  OPT:DELETE  PLAY:DONE", col(T_INFO));
}
// Question with large buttons
void UI::dialog() {
  para(14, 4.5f * 14, 440, sentence(dlgText), col(T_TITLE), 1.12f);
  for (size_t i = 0; i < dlgOpts.size(); i++) { bool f = (int)i == dlgSel; float y = (DLG_R_ + i * DLG_H_) * 14, h = DLG_H_ * 14 - 5; Col k = f ? col(T_CUR) : col(T_VAL); g.rect(12, y, 448, h, fade(f ? col(T_CUR) : col(T_DEF), f ? .22f : .14f)); if (f) g.rect(12, y, 3, h, col(T_CUR)); std::string t = sentence(dlgOpts[i]); g.readD(g.ox + 28 * g.sx, g.oy + (y + h / 2) * g.sy - g.readLine() * .5f, t, k); }
}
void UI::ask(const std::string& t, std::vector<std::string> o, std::function<void(int)> d) { dlg = true; dlgText = t; dlgOpts = o; dlgSel = 0; dlgDone = d; sel = false; }
void UI::editText(const std::string& l, const std::string& t, int m, std::function<void(const std::string&)> d) { kbOn = true; kbLabel = l; kbText = t; kbMax = m; kbDone = d; kbX = 0; kbY = 1; }

void UI::drawTouch() {
  Col cu = col(T_CUR), bgc = col(T_BG); float lw = std::max(1.5f, 1.3f * g.at.bigScale);
  for (int i = 0; i < nBtn; i++) {
    Btn& b = btn[i]; float cx = b.x + b.w / 2, cy = b.y + b.h / 2;
    if (b.key == 100) { if (!portrait) { float X = (float)W, Y = (float)H, z = std::min(b.w, b.h) * 1.35f; g.triD(X, Y - z, X, Y, X - z, Y, fade(cu, .14f)); g.textD(X - z * .33f - 6 * g.at.bigScale, Y - z * .30f - 7 * g.at.bigScale, "?", cu, true); } else g.textD(cx - 6 * g.at.bigScale, cy - 7 * g.at.bigScale, "?", cu, true); continue; }
    if (b.key == STICK) {
      static const int DX[4] = {-1, 0, 0, 1}, DY[4] = {0, -1, 1, 0}; float kx = knX, ky = knY; int dk = stickDir; if (dk < 0) for (int q = 0; q < 4; q++) if (H_(held, q)) { dk = q; kx = DX[q] * .5f; ky = DY[q] * .5f; }  // also follows a keyboard or pad
      g.discD(stX, stY, stR, fade(cu, .035f)); g.ringD(stX, stY, stR, lw * .8f, fade(cu, .5f));
      for (int q = 0; q < 4; q++) { float a = stR * .075f, r = stR * .86f, X = stX + DX[q] * r, Y = stY + DY[q] * r; Col c = q == dk ? mixCol(cu, 0xFFFFFFFF, .35f) : fade(cu, .7f); g.lineD(X, Y, X - DX[q] * a - DY[q] * a, Y - DY[q] * a - DX[q] * a, lw, c); g.lineD(X, Y, X - DX[q] * a + DY[q] * a, Y - DY[q] * a + DX[q] * a, lw, c); }
      float X = stX + kx * stR, Y = stY + ky * stR, R = stR * .34f; g.discD(X, Y, R, bgc); g.discD(X, Y, R, fade(cu, dk >= 0 ? .38f : .16f)); g.ringD(X, Y, R, lw, dk >= 0 ? mixCol(cu, 0xFFFFFFFF, .35f) : cu); continue;
    }
    if (b.key == 102) { const bool use = H_(held, K_SHIFT); const char* t = use ? "USE IT" : "RAND"; Col k = use ? col(T_PLAY) : cu; g.rectD(b.x + 3, b.y + 3, b.w - 6, b.h - 6, fade(k, now - rndT < .15 ? .30f : use ? .14f : .07f)); if (g.at.bpix && g.textW(t, true) > b.w - 4) g.bigAdv = (b.w - 4) / strlen(t); g.textD(cx - g.textW(t, true) / 2, cy - 7 * g.at.bigScale, t, k, true); g.bigAdv = 0; continue; }
    bool on = H_(held, b.key), lt = (latch >> b.key) & 1; if (on) g.rectD(b.x + 3, b.y + 3, b.w - 6, b.h - 6, fade(cu, lt ? .22f : .12f)); Col k = on ? mixCol(cu, 0xFFFFFFFF, .35f) : cu;
    { bool dim = false; const char* now_ = btnLabel(b.key, dim); if (now_) { k = dim ? fade(cu, .4f) : col(T_PLAY); if (!dim && !on) g.rectD(b.x + 3, b.y + 3, b.w - 6, b.h - 6, fade(col(T_PLAY), .10f)); } const char* lab = now_ ? now_ : b.lab; if (g.at.bpix && g.textW(lab, true) > b.w - 4) g.bigAdv = (b.w - 4) / strlen(lab); g.textD(cx - g.textW(lab, true) / 2, cy - 7 * g.at.bigScale, lab, k, true); g.bigAdv = 0; Col d = fade(cu, .45f); float z = std::max(2.f, lw * .8f); g.rectD(b.x, b.y, z, z, d); g.rectD(b.x + b.w - z, b.y, z, z, d); g.rectD(b.x, b.y + b.h - z, z, z, d); g.rectD(b.x + b.w - z, b.y + b.h - z, z, z, d); }
  }
  (void)bgc;
}
static bool keyWord(const std::string& w) { static const char* K[] = {"EDIT", "OPT", "SHIFT", "PLAY", "LEFT", "RIGHT", "UP", "DOWN", "UP/DOWN", "LEFT/RIGHT", "SELECT", "COPY", "PASTE", "ROW"}; for (auto k : K) if (w == k) return true; return false; }
std::string sentence(const std::string& t) {
  static const char* KEEP[] = {"EDIT", "OPT", "SHIFT", "PLAY", "FX", "MIDI", "CC", "BPM", "EQ", "LFO", "INST", "TIC", "SNG", "USB", "WAV", "OTT", "DJ", "FM", "N", "I", "V", "X", "Y", "OK", "ZIP", "PSL", "DEL", "KIL", "OFF", "HZ", "KHZ", "DB", "MS", "MOD", "MODFX", "ARP"};
  static const char* NAMED[] = {"LOADED", "SAVED", "OVERWRITE", "DELETE", "QUEUED", "IMPORTED", "BUNDLED", "RANDOM"}; std::string o; bool start = true; size_t i = 0; int n = 0; bool names = false;
  while (i < t.size()) {
    if (t[i] == ' ') { o += ' '; i++; continue; } size_t e = t.find(' ', i); if (e == std::string::npos) e = t.size(); std::string w = t.substr(i, e - i), core = w; i = e;
    while (!core.empty() && strchr(".,:?!)", core.back())) core.pop_back(); while (!core.empty() && core[0] == '(') core.erase(0, 1);
    bool digit = false, keep = names || core.find('/') != std::string::npos || core.find('.') != std::string::npos || core.find('+') != std::string::npos; for (char c : core) { digit |= isdigit((unsigned char)c) != 0; keep |= islower((unsigned char)c) != 0; } for (auto k : KEEP) keep |= core == k; if (core.find(':') != std::string::npos && !digit) keep = false;
    if (!n++) for (auto k : NAMED) names |= core == k; if (!keep && !digit) { bool first = start; for (auto& c : w) { if (isalpha((unsigned char)c)) { if (!first) c = (char)tolower((unsigned char)c); first = false; } } }
    o += w; if (w.back() == ':' || w.back() == ',') { if (i < t.size() && t[i] != ' ') o += ' '; } start = strchr(".?!", w.back()) != nullptr;
  }
  std::string q; for (size_t k = 0; k < o.size(); k++) { q += o[k]; if ((o[k] == ':' || o[k] == ',') && k + 1 < o.size() && o[k + 1] != ' ' && !isdigit((unsigned char)o[k + 1])) q += ' '; } return q;
}
float UI::para(float x, float y, float w, const std::string& t, Col c, float z, Col keys, bool show, int* lines) {
  float W_ = w * g.sx, X0 = g.ox + x * g.sx, px = X0, py = g.oy + y * g.sy, sp = g.readW(" ", z), ln = g.readLine(z); int n = 1; size_t i = 0;
  while (i < t.size()) {
    size_t e = t.find(' ', i); if (e == std::string::npos) e = t.size(); std::string word = t.substr(i, e - i); i = e + 1; if (word.empty()) continue; float ww = g.readW(word, z); if (px > X0 && px + ww > X0 + W_) { px = X0; py += ln; n++; }
    if (show) { std::string core = word, tail; while (!core.empty() && strchr(".,:", core.back())) { tail = core.back() + tail; core.pop_back(); } float u = px; size_t p = 0;  // SHIFT+PLAY: every key lights up, the plus does not
      while (p <= core.size() && !core.empty()) { size_t q = core.find('+', p); if (q == std::string::npos) q = core.size(); std::string k = core.substr(p, q - p); g.readD(u, py, k, keys && keyWord(k) ? keys : c, z); u += g.readW(k, z); if (q < core.size()) { g.readD(u, py, "+", c, z); u += g.readW("+", z); } p = q + 1; }
      g.readD(u, py, tail, c, z); }
    px += ww + sp;
  }
  if (lines) *lines = n; return n * ln / g.sy;
}
// left: keys, right: what they do
static const struct { int v; const char* t; } HELP[] = {
  {V_SONG, "PLAY~Play the song from this row, or stop|SHIFT+PLAY~Play only this square|LEFT+PLAY~Cue this row|EDIT~Add a chain, twice for a new one|EDIT+stick~Change it|EDIT, slide to OPT~Delete|SHIFT+OPT~Select, then OPT copies|SHIFT+EDIT~Paste|SHIFT+OPT, EDIT~Clone the chain|EDIT x2~Render the selection to a sample|OPT+LEFT/RIGHT~Solo this side|OPT+UP/DOWN~Jump 16 rows|OPT x3~Bookmark|UP x2 in row 00~Move whole tracks"},
  {V_CHAIN, "PLAY~Play this chain|EDIT~Add a phrase, twice for a new one|EDIT+stick~Change it|EDIT, slide to OPT~Delete|SHIFT+OPT~Select, then OPT copies|SHIFT+EDIT~Paste|SHIFT+OPT, EDIT~Clone the phrase|OPT+UP/DOWN~Other chains|OPT+LEFT/RIGHT~Other tracks"},
  {V_PHRASE, "PLAY~Play this phrase|EDIT~Add a note|EDIT+stick~Change it|EDIT x2 on FX~List of commands|EDIT, slide to OPT~Delete. On an empty note: OFF|EDIT x2 on I~New instrument|SHIFT+OPT~Select, then OPT copies|SHIFT+EDIT~Paste, or fill in between|EDIT+UP/DOWN~Nudge what is selected|OPT+LEFT~Fill selected notes with a pattern|OPT+RIGHT~Fill selected notes at random|OPT+UP/DOWN~Other phrases|OPT+LEFT/RIGHT~Other tracks"},
  {V_INST, "EDIT+LEFT/RIGHT~Change in small steps|EDIT+UP/DOWN~Change in big steps|EDIT+OPT~Default value|EDIT+PLAY~Hear it|OPT+stick~Other instruments|SHIFT+OPT~Copy the instrument|SHIFT+EDIT~Paste it|Hold EDIT, slide~Set the value by touch|Hold OPT, slide~Link the value to touch"},
  {V_TABLE, "EDIT~Same editing as in a phrase|N~Transpose|V~Volume|TIC~Speed of a column|HOP~Loop|THO~Jump|OPT+LEFT/RIGHT~Other tables|OPT+UP/DOWN~Jump 16 tables"},
  {V_MIXER, "EDIT+stick~Change a level|EDIT on EQ~Open the EQ|EDIT on LIM, DJF, OTT~Open the scope|SHIFT+OPT~Remember the whole song|SHIFT+EDIT~Go back to that|SHIFT+DOWN~Effect settings"},
  {V_SAMPLE, "EDIT on START~Record|EDIT+stick~Move a marker|OPT+stick~Move it by a beat|PLAY~Listen|PLAY, tap EDIT on SLICE~Chop|PROCESS~LEFT/RIGHT to pick, EDIT to run|OPT~Go back"},
  {V_FILES, "EDIT~Open|PLAY~Listen first|RAND~Samples: hear any one of this folder|SHIFT+RAND~Use the one you just heard|SHIFT+PLAY or EDIT~The same without RAND|LEFT~Top of the list|RIGHT~End of the list|OPT+UP/DOWN~Jump 8 files|SHIFT+LEFT~Up a folder|OPT+EDIT~Delete|SHIFT+OPT~Sort|OPT~Go back"},
  {V_TRACKS, "Tap a track~Mute it, again to hear it|Stick up/down~Pick a track|EDIT~Mute that track|PLAY~Play the song, or stop|OPT~Go back"},
  {V_THEME, "Tap a theme~Use it|Tap a color~Change it with the sliders|Drag a slider~Hue, strength, brightness|EDIT~Use what is marked|EDIT+stick~Change the marked color|EDIT+OPT~Back to the normal color|OPT~Done"},
  {-1, "Stick~Move the cursor|EDIT+stick~Change a value|EDIT+OPT~Default value|OPT~Leave a sub screen"}};
void UI::helpView() {
  const char* t = nullptr; for (auto& h : HELP) if (h.v == view) t = h.t; if (!t) t = HELP[10].t; auto at_ = [&](float lx, float r, const std::string& x, Col k, float w) { g.readD(g.ox + lx * g.sx, g.oy + r * 14 * g.sy, x, k, readFit(x, w)); };
  std::string a = std::string(t) + "|Tap SHIFT~Map of all screens|SHIFT+stick~Next screen|OPT+SHIFT~Mute this track|OPT+PLAY~Solo this track|Slide button up~Keeps it held"; int n = 1; for (char c : a) n += c == '|'; float r = 2.9f, dr = std::min(1.35f, 16.2f / n); size_t p = 0; at_(12, r, "Shortcuts", col(T_TITLE), 200); at_(190, r, "Tap a label on any screen to see what it means", col(T_DEF), 272); r = 4.3f;
  while (p <= a.size()) { size_t q = a.find('|', p); if (q == std::string::npos) q = a.size(); std::string x = a.substr(p, q - p); size_t m = x.find('~'); at_(12, r, x.substr(0, m), col(T_CUR), 172); at_(190, r, x.substr(m + 1), col(T_VAL), 272); r += dr; p = q + 1; }
  g.rect(8, 20.9f * 14, 452, 34, fade(col(T_CUR), .2f)); std::string b = tut < 0 ? "Start the tutorial (tap here or press PLAY)" : "Tutorial menu (tap here or press PLAY)"; g.readD(g.ox + 234 * g.sx - g.readW(b) * .5f, g.oy + (20.9f * 14 + 17) * g.sy - g.readLine() * .5f, b, col(T_CUR));
}

// ------------------------------------------------------------------- frame
bool UI::animating() const { if (e.playing() || e.previewing() || edRecording || rState == 1 || kbOn || held || tut >= 0 || toastT > 0 || view == V_SAMPLE) return true; for (auto& v : e.vc) if (v.active) return true; return e.mMix[0] > .0005f || e.mMix[1] > .0005f; }
void UI::run() {
  {  // last used column of each form view, so its columns can be spread to the edge
    float end = 0, goal = 32.7f; switch (view) { case V_MIXER: end = 30; break; case V_PROJECT: end = 31; break; case V_SYSTEM: end = 28.5f; break; case V_MIDISET: end = 30; break; case V_SCALE: end = 26; break; case V_POOL: case V_INST: case V_MODS: case V_RENDER: end = 32; break; case V_SCOPE: end = 30; goal = 37.5f; break; }
    colK = end > 0 ? std::min(view == V_SCOPE ? 1.26f : 1.16f, (goal - 1) / (end - 1)) : 1; }
  switch (view) {
    case V_SONG: case V_CHAIN: case V_PHRASE: case V_TABLE: case V_GROOVE: if (draw) gridDraw(); break;
    case V_INST: vInst(); break; case V_MODS: vMods(); break; case V_POOL: vPool(); break; case V_SCALE: vScale(); break; case V_MIXER: vMixer(); break; case V_FX: vFx(); break; case V_TRACKS: vTracks(); break; case V_PROJECT: vProject(); break; case V_EQ: vEq(); break; case V_SCOPE: vScope(); break;
    case V_MIDISET: vMidiSet(); break; case V_MIDIMAP: vMidiMap(); break; case V_SYSTEM: vSystem(); break; case V_THEME: vTheme(); break; case V_STATS: vStats(); break; case V_RENDER: vRender(); break; case V_SAMPLE: vSample(); break; case V_FILES: if (draw) vFiles(); break;
  }
  colK = 1;
}
void UI::frame(double dt) {
  now += dt; hintT -= dt; if (toastT > 0) toastT -= dt; if (edZoomT > 0) edZoomT -= dt; workT += dt; if (workT >= 1) { s.workSeconds += (u32)workT; sys.totalSec += (u32)workT; workT -= std::floor(workT); }
  if (repKey >= 0 && now >= repT && !dlg) { int k = repKey; repT = now + std::max(20, sys.keyRep) / 1000.0; if (kbOn || fxPop) { held &= ~(1u << k); press(k); repT = now + std::max(40, sys.keyRep) / 1000.0; } else dir(k, true); }
  midiEvents(); launchpad(); e.specSrc = view == V_EQ ? (eqN == EQ_MIX ? 8 : eqN >= EQ_MFX ? 9 + eqN - EQ_MFX : trk) : -1;
  if (rState == 2) { if (rth.joinable()) rth.join(); rState = 0; auto f = rDone; rDone = nullptr; say(rMsg, 4); if (f) f(); }
  if (!queuedSong.empty() && !e.playing()) { std::string q = queuedSong; queuedSong.clear(); loadSong(q); std::lock_guard<std::mutex> l(e.lock); e.playSong(0); }
  else if (!queuedSong.empty() && e.tr[0].on && e.tr[0].phRow == 15 && e.tr[0].left < 24) { std::string q = queuedSong; queuedSong.clear(); loadSong(q); std::lock_guard<std::mutex> l(e.lock); e.playSong(0); }
  asT += dt; if (asT > 30) { asT = 0; autosave(false); } if (sysDirty && !held) { sysDirty = false; saveSys(); if (pf.settingsChanged) pf.settingsChanged(); }
  if (edRecording && e.recFull) recStartStop();
  tutTick(dt); if (wantNarrow() != narrow || tutLay != (tut >= 0) || fullLay != full() || rndLay != rndOn()) relayout();
  if (homeView() <= V_TABLE) mainCol = homeView();
  g.clear(); flds.clear(); lbls.clear(); fid = 0; draw = true; act = Act();
  if (help) helpView(); else if (dlg) dialog(); else if (kbOn) keyboard();
  else if (rState == 1) { title("RENDERING"); T(1, 8, fmt("%d%%", (int)(rProg * 100)), col(T_VAL)); bar(1, 10, 32, rProg, false, true); T(1, 12, "OPT TO CANCEL", col(T_INFO)); }
  else {
    bool wide = view == V_EQ || view == V_FILES || view == V_SAMPLE || view == V_MIDIMAP || view == V_SCOPE || view == V_TRACKS || view == V_THEME; headEnd = 0;
    if (fxPop) fxPopup(); else { run(); last = flds; if (!last.empty() && cur[view] >= (int)last.size()) cur[view] = (int)last.size() - 1; if (!wide) sidePanel(); }
    if (view != V_TRACKS && (portrait || (!wide && !fxPop))) scopeLine();
    auto foot = [&](std::string t, Col k) { float w = narrow ? 380.f : view == V_FILES || view == V_EQ || view == V_SAMPLE || view == V_SCOPE || view == V_TRACKS || view == V_THEME || view == V_MIDIMAP ? 452.f : 385.f; int n = 1; float z = 1; para(12, 0, w, t, k, z, 0, false, &n); if (n > 1) { z = .86f; para(12, 0, w, t, k, z, 0, false, &n); } para(12, (narrow ? n > 1 ? 23.3f : 23.1f : 22.75f) * 14 - n * g.readLine(z) / g.sy * .5f, w, t, k, z); };
    if (mapShown()) mapDraw();
    if (full() || view == V_THEME || fxPop) {} else if (toastT > 0) foot(sentence(toast), col(T_TITLE)); else if (mapShown()) { if (!narrow) foot("Push the stick or tap a screen", col(T_DEF)); } else if (hintT > 0 && !hint.empty() && !fxPop) foot(sentence(hint), col(T_VAL));
  }
  if (!(pad && sys.hideTouch) && !full()) drawTouch();
  tutDraw(); tipDraw();
}

// -------------------------------------------------------------------- midi
void UI::midiEvents() {
  MidiMsg m; while (e.midiEvt.pop(m)) {
    int ty = m.b[0] & 0xF0, ch = (m.b[0] & 15) + 1; bool on = ty == 0x90 && m.b[2];
    if (ty == 0xB0) { if (H_(held, K_OPT)) { optUsed = true; mapLearn(ch, m.b[1]); } continue; }
    if (m.b[1] < 8 && s.midi()[MS_CCCH] == ch) { static const int km[8] = {K_PLAY, K_SHIFT, K_EDIT, K_OPT, K_LEFT, K_RIGHT, K_UP, K_DOWN}; key(km[m.b[1]], on); continue; }
    recordNote(std::max(0, std::min(127, (int)m.b[1] - 24)), m.b[2], on);
  }
}
void UI::recordNote(int n, int vel, bool on) {
  int in = view == V_INST || view == V_MODS || view == V_POOL ? instN : lastV[4]; bool rec = view == V_PHRASE && phCol == 0; const u8* ms = s.midi(); int v = ms[MS_RECVEL] ? std::max(1, vel) : lastV[3];
  if (on) { Track& k = e.tr[trk]; if (rec) { int p = k.on ? k.phrase : phN, r = k.on ? k.phRow : phRow; if (p < 255) { u8* q = s.phrase(p, r); int late = 0; if (k.on) { int g0 = s.groove(k.groove & 31)[std::min(k.gpos, 15)]; if (g0 == 0xFF) g0 = 6; late = std::max(0, g0 - 1 - k.left / SUBS); } if (k.on && late > 3 && !(ms[MS_RECDK] & 1) && r < 15) q = s.phrase(p, r + 1); q[0] = (u8)n; q[1] = (u8)v; q[2] = (u8)in; if (k.on && (ms[MS_RECDK] & 1) && late > 0) { q[3] = F_DEL; q[4] = (u8)late; } if (!k.on) phRow = (phRow + 1) & 15; } } lastV[2] = n; holdM[0] = (float)n; std::lock_guard<std::mutex> l(e.lock); e.preview(trk, in, n, v); }
  else if ((int)holdM[0] == n) { Track& k = e.tr[trk]; if (rec && k.on && (ms[MS_RECDK] & 2) && k.phrase < 255) { u8* q = s.phrase(k.phrase, k.phRow); if (q[0] == 0xFF) q[0] = 0x80; } std::lock_guard<std::mutex> l(e.lock); e.previewOff(trk); }
}
bool UI::mapLearn(int ch, int cc) {
  Act a; a.t = Act::MAP; a.ctl = 0; focusPtr = nullptr; doAct(a); int ty, ix; if (!focusPtr || !mapFor(focusPtr, ty, ix)) { say("THIS CANNOT BE MAPPED"); return false; } int slot = -1; for (int i = 0; i < N_MAP; i++) { u8* m = s.map(i); if (m[0] && m[3] == ty && m[4] == ix) { slot = i; break; } } if (slot < 0) for (int i = 0; i < N_MAP; i++) if (!s.map(i)[0]) { slot = i; break; } if (slot < 0) { say("ALL MAPPING SLOTS ARE USED"); return false; }
  u8* m = s.map(slot); m[0] = (u8)ch; m[1] = (u8)cc; m[2] = 0; m[3] = (u8)ty; m[4] = (u8)ix; m[5] = 0; m[6] = 0xFF; say(cc >= 128 ? fmt("MAPPED TO TOUCH %c", cc == 128 ? 'X' : 'Y') : fmt("MAPPED TO CC %d", cc)); return true;
}
