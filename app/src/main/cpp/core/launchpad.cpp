// Novation Launchpad Pro MK3 control surface, programmer mode (pads are notes 11..88, row 1 at the bottom).
// SESSION: columns are tracks, rows are song rows. NOTE: scale keyboard for the current instrument. SEQ: steps of the shown phrase.
#include "ui.h"

static void led(Engine& e, u8* shown, int n, int c) { if (shown[n] == (u8)c) return; shown[n] = (u8)c; e.sendMidi(4, n % 10 == 0 || n % 10 == 9 || n > 88 || n < 11 ? 0xB0 : 0x90, (u8)n, (u8)c, 3); }

void UI::padReset() { memset(lpShown, 0xFF, sizeof lpShown); }
void UI::launchpad() {
  if (!s.ctrlSurface) return; static const int maj[7] = {0, 2, 4, 5, 7, 9, 11}; MidiMsg m; const u8* sc = s.scale(s.defScale); int mask = sc[0] | (sc[1] & 15) << 8; std::vector<int> deg; for (int i = 0; i < 12; i++) if ((mask >> i) & 1) deg.push_back(i); if (deg.empty()) deg.assign(maj, maj + 7); int nd = (int)deg.size(), key = s.d[O_KEY] % 12;
  auto padNote = [&](int r, int c) { int d = r * std::min(nd, nd == 12 ? 5 : 3) + c; return std::min(127, lpOct * 12 + key + deg[d % nd] + d / nd * 12); };
  while (lpQ.pop(m)) {
    int n = m.b[1], v = m.b[2], r = n / 10 - 1, c = n % 10 - 1; bool on = v > 0;
    if ((m.b[0] & 0xF0) == 0xB0 || n > 88 || c < 0 || c > 7) {
      if (!on) continue; if (n == 80 && view == V_SONG) { lpTop = std::max(0, lpTop - 1); } else if (n == 70) lpTop = std::min(248, lpTop + 1); else if (n == 91) { if (lpMode) lpOct = std::max(0, lpOct - 1); else trk = std::max(0, trk - 1); } else if (n == 92) { if (lpMode) lpOct = std::min(8, lpOct + 1); else trk = std::min(7, trk + 1); }
      else if (n == 93) lpMode = 0; else if (n == 94) lpMode = 1; else if (n == 97) lpMode = 2; else if (n == 20) { std::lock_guard<std::mutex> l(e.lock); if (e.playing()) e.stop(); else e.playSong(songRow); }
      else if (n % 10 == 9 && n < 90 && !lpMode) { std::lock_guard<std::mutex> l(e.lock); for (int t = 0; t < 8; t++) e.cue(t, lpTop + 8 - n / 10); } else if (n >= 101 && n <= 108) toggleMute(n - 101); else if (n >= 1 && n <= 8) { trk = n - 1; } continue;
    }
    if (r < 0 || r > 7) continue;
    if (lpMode == 0) { if (on) { int row = lpTop + 7 - r; std::lock_guard<std::mutex> l(e.lock); if (s.row(row)[c] == 0xFF) e.cueStop(c); else e.cue(c, row); } }
    else if (lpMode == 1) recordNote(padNote(r, c), v ? v : 1, on);
    else if (on) { int st = (7 - r) * 8 + c; if (st < 16) { u8* p = s.phrase(phN, st); if (p[0] == 0xFF) { p[0] = (u8)lastV[2]; p[1] = (u8)std::max(1, v); p[2] = (u8)lastV[4]; } else p[0] = p[1] = p[2] = 0xFF; phRow = st; } else recordNote(padNote(r, c), v, true); } else if (7 - r >= 2) recordNote(padNote(r, c), 1, false);
  }
  bool blink = std::fmod(now, .4) < .2;
  for (int r = 0; r < 8; r++) for (int c = 0; c < 8; c++) {
    int n = (r + 1) * 10 + c + 1, col = 0;
    if (lpMode == 0) { int row = lpTop + 7 - r, ch = row < 256 ? s.row(row)[c] : 0xFF; Track& k = e.tr[c]; if (ch != 0xFF) col = !e.audible(c) ? 1 : k.on && k.songRow == row ? 21 : k.on && k.queue == row ? (blink ? 21 : 0) : s.chainHasNotes(ch) ? 37 : 2; }
    else if (lpMode == 2 && 7 - r < 2) { int st = (7 - r) * 8 + c; Track& k = e.tr[trk]; col = k.on && k.phrase == phN && k.phRow == st ? 21 : s.phrase(phN, st)[0] < 0x80 ? 37 : st % 4 == 0 ? 1 : 0; }
    else { int nn = padNote(r, c); col = e.shownNote(trk) == nn ? 21 : (nn - key) % 12 == 0 ? 45 : 1; }
    led(e, lpShown, n, col);
  }
  led(e, lpShown, 93, lpMode == 0 ? 3 : 1); led(e, lpShown, 94, lpMode == 1 ? 3 : 1); led(e, lpShown, 97, lpMode == 2 ? 3 : 1); led(e, lpShown, 20, e.playing() ? 21 : 1); for (int t = 0; t < 8; t++) led(e, lpShown, 1 + t, t == trk ? 37 : 1);
}
