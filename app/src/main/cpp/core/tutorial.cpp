// Guided first song. Each step looks at the song itself, so the marked target is always the next thing to do,
// whatever the user did before. DO IT performs a step, which also keeps later steps working.
#include "ui.h"
#include <filesystem>
#include <memory>
namespace fs = std::filesystem;

enum TK { TK_INFO, TK_SLOT, TK_PHRASE, TK_NEWCHAIN, TK_NEWPHRASE, TK_NEWTRACK, TK_NOTES, TK_PLAY, TK_PLAYSONG, TK_VEL, TK_COPY, TK_FX, TK_PARAM, TK_ROWS, TK_TSP, TK_MIX, TK_ROWCOPY, TK_MUTEROW, TK_SWAP, TK_SAVE };
struct TStep { int k, t; const char *title, *why; std::vector<std::pair<int, int>> n; float c = 0, r = 0; int off = 0; };
static const int TSPS[4] = {0, -4, 3, -2};  // A F C G
static const int INTRO[3] = {0, 1, 3};      // tracks that stay silent in the first row
static const std::vector<TStep>& steps() {
  static const std::vector<TStep> S = {
    {TK_INFO, 0, "Welcome", "You will build a song step by step: drums, bass, chords and a tune."},
    {TK_INFO, 1, "How a song is built", "The 8 columns are tracks. A number is a chain, which is a list of phrases. A phrase holds 16 steps."},
    {TK_SLOT, 0, "Your first chain", "Track 1 will play the kick drum."},
    {TK_PHRASE, 0, "Inside the chain", "A chain plays its phrases from top to bottom."},
    {TK_NOTES, 0, "The kick", "The 16 steps play from top to bottom. A kick on 0, 4, 8 and C makes a steady beat.", {{0, 36}, {4, 36}, {8, 36}, {12, 36}}},
    {TK_PLAY, 0, "Hear it", "PLAY starts and stops this phrase. You can edit while it plays."},
    {TK_NEWCHAIN, 1, "A second track", "Track 2 will be the snare. It needs a chain of its own."},
    {TK_NEWPHRASE, 1, "A new phrase", "The same trick makes a new, empty phrase."},
    {TK_NOTES, 1, "The snare", "The snare goes on 4 and C. Column I picks the instrument.", {{4, 36}, {12, 36}}},
    {TK_PLAYSONG, 1, "Both together", "On the SONG screen, PLAY starts all tracks. On other screens, SHIFT+PLAY does."},
    {TK_NEWTRACK, 2, "Hi-hats", "Track 3 gets a new chain with a new phrase, like before."},
    {TK_NOTES, 2, "Hat pattern", "Put a hat on every second step. Only the first half for now.", {{0, 36}, {2, 36}, {4, 36}, {6, 36}}},
    {TK_VEL, 2, "Make it groove", "Column V is how hard a note hits. Mixing soft and loud hits feels more alive.", {{0, 0}, {4, 0}}},
    {TK_COPY, 2, "Copy and paste", "Repeat the first half in the second half."},
    {TK_FX, 2, "A little roll", "The FX columns hold commands. RET repeats a note very fast.", {{14, 3}}},
    {TK_NEWTRACK, 3, "Bass track", "Track 4 gets a new chain with a new phrase."},
    {TK_NOTES, 3, "The bass line", "UP/DOWN changes a note by an octave, LEFT/RIGHT by one key.", {{0, 21}, {3, 21}, {6, 21}, {10, 21}, {14, 28}}},
    {TK_PARAM, 3, "Shape the sound", "A low cutoff sounds dark, a high one bright. Tap PLAY to hear it while you change it.", {}, 9, 16, 1},
    {TK_ROWS, 3, "Four bars", "List the bass phrase four times, so we can vary it."},
    {TK_TSP, 3, "Move the bass", "Column TSP shifts a whole phrase up or down. This makes the chords A, F, C, G."},
    {TK_ROWS, 0, "Four bars of drums", "The kick should last as long as the bass."},
    {TK_NEWTRACK, 4, "Chords", "Track 5 is a synth that plays a whole chord from one note."},
    {TK_NOTES, 4, "One long chord", "A single note on step 0 rings for the whole bar.", {{0, 33}}},
    {TK_NEWTRACK, 5, "The tune", "Track 6 is a kalimba, recorded from a real one."},
    {TK_NOTES, 5, "Write the tune", "The notes E, G and A fit over all four chords. You can change them later.", {{0, 40}, {3, 43}, {6, 45}, {10, 43}, {12, 40}}},
    {TK_PLAYSONG, 8, "Your loop", "Six tracks, four bars. Listen to it all."},
    {TK_PARAM, 5, "Add space", "REV sends the kalimba into the reverb.", {}, 23, 17, 9},
    {TK_MIX, 2, "The mixer", "Each track has a volume. Turn the hats down a little."},
    {TK_ROWCOPY, 0, "From loop to song", "The song plays row by row. Copy row 00 to rows 01, 02 and 03."},
    {TK_MUTEROW, 0, "An intro", "Chain FE is silent. Start without kick, snare and bass."},
    {TK_PLAYSONG, 12, "Hear your song", "An intro, two full parts and an ending. It plays from the row with the cursor."},
    {TK_SWAP, 0, "Try other sounds", "Every sound can be swapped. Find a different kick."},
    {TK_SAVE, 0, "Save it", "Your song goes into the Songs folder."},
    {TK_INFO, 2, "You made a song!", "From here: change the tune, add tracks 7 and 8, or try more FX. The ? button lists all shortcuts."}};
  return S;
}
int UI::tutCount() { return (int)steps().size(); }

// first row that really holds the track. The intro may have replaced row 0 with the silent chain
int UI::tutRow(int t) const { for (int r = 0; r < 4; r++) { int c = s.d[O_SONG + r * 8 + t]; if (c != 0xFF && c != 0xFE) return r; } return 0; }
int UI::tutCh(int t) { return s.row(tutRow(t))[t]; }
int UI::tutPh(int t) { int c = tutCh(t); return c < 254 ? s.chain(c, 0)[0] : 0xFF; }
bool UI::tutOwn(int t, bool phrase) { int v = phrase ? tutPh(t) : tutCh(t); if (v >= 254) return false; for (int o = 0; o < 8; o++) if (o != t && v == (phrase ? tutPh(o) : tutCh(o))) return false; return true; }

bool UI::tutDone() {
  const TStep& q = steps()[tut]; int t = q.t, ph = tutPh(t), ch = tutCh(t);
  switch (q.k) {
    case TK_SLOT: return ch < 254;
    case TK_PHRASE: return ph < 254;
    case TK_NEWCHAIN: return tutOwn(t, false);
    case TK_NEWPHRASE: case TK_NEWTRACK: return tutOwn(t, false) && tutOwn(t, true);
    case TK_NOTES: if (ph > 253) return false; for (auto& n : q.n) { u8* p = s.phrase(ph, n.first); if (p[0] != n.second || p[2] != t) return false; } return true;
    case TK_PLAY: return tutPlay > 3;
    case TK_PLAYSONG: return tutPlay > (t < 8 ? 4 : t == 8 ? 8 : 14);
    case TK_VEL: if (ph > 253) return false; for (auto& n : q.n) if (s.phrase(ph, n.first)[1] >= 0x50) return false; return true;
    case TK_COPY: if (ph > 253) return false; for (int r = 8; r < 16; r += 2) { u8* p = s.phrase(ph, r); if (p[0] > 127 || p[2] != t) return false; } return true;
    case TK_FX: { if (ph > 253) return false; u8* p = s.phrase(ph, q.n[0].first) + 3; return p[0] == F_RET && p[1] == q.n[0].second; }
    case TK_PARAM: return std::abs(s.inst(t)[instDef(s.inst(t)[0]).tail + q.off] - tutVal) >= 16;
    case TK_ROWS: if (ph > 253) return false; for (int r = 1; r < 4; r++) if (s.chain(ch, r)[0] != ph) return false; return true;
    case TK_TSP: if (ch > 253) return false; for (int r = 0; r < 4; r++) if ((int8_t)s.chain(ch, r)[1] != TSPS[r]) return false; return true;
    case TK_MIX: return std::abs(s.mix()[MX_TRK + t] - tutVal) >= 16;
    case TK_ROWCOPY: for (int r = 1; r < 4; r++) for (int k = 0; k < 6; k++) { int c = s.row(r)[k]; if (c > 253 || c != tutCh(k)) return false; } return true;
    case TK_MUTEROW: for (int k : INTRO) if (s.row(0)[k] != 0xFE) return false; return true;
    case TK_SWAP: return getStr(s.inst(t) + I_PATH, 128) != tutStr && s.inst(t)[0] == IT_SAMPLER && e.smp[t];
    case TK_SAVE: { std::error_code ec; return fs::exists(fs::u8path(abs("/Songs/" + getStr(s.d + O_NAME, 12) + ".m8s")), ec); }
  }
  return false;
}

// Performs the current step
void UI::tutAuto() {
  const TStep& q = steps()[tut]; int t = q.t; sel = false;
  auto own = [&](bool phrase) {
    if (!tutOwn(t, false)) { int c = t ? s.freeChain() : 0; if (c >= 0) s.row(tutRow(t))[t] = (u8)c; }
    if (phrase && !tutOwn(t, true)) { int c = tutCh(t), p = s.freePhrase(); if (c < 254 && p >= 0) { s.chain(c, 0)[0] = (u8)p; lastPh = p; } } };
  if (q.k == TK_SLOT || q.k == TK_NEWCHAIN) own(false); else if (q.k != TK_INFO && t < 6) own(true);
  int ph = tutPh(t), ch = tutCh(t);
  switch (q.k) {
    case TK_NOTES: for (auto& n : q.n) { u8* p = s.phrase(ph, n.first); p[0] = (u8)n.second; if (p[1] == 0xFF) p[1] = 0x64; p[2] = (u8)t; } break;
    case TK_PLAY: { std::lock_guard<std::mutex> l(e.lock); e.playPhrase(t, ph, 0); break; }
    case TK_PLAYSONG: { songRow = 0; std::lock_guard<std::mutex> l(e.lock); e.playSong(0); break; }
    case TK_VEL: for (auto& n : q.n) s.phrase(ph, n.first)[1] = 0x44; break;
    case TK_COPY: memcpy(s.phrase(ph, 8), s.phrase(ph, 0), 72); break;
    case TK_FX: s.phrase(ph, q.n[0].first)[3] = F_RET; s.phrase(ph, q.n[0].first)[4] = (u8)q.n[0].second; break;
    case TK_PARAM: { int o = instDef(s.inst(t)[0]).tail + q.off; s.inst(t)[o] = (u8)std::min(255, tutVal + 0x28); e.poke(t, o); break; }
    case TK_ROWS: for (int r = 1; r < 4; r++) s.chain(ch, r)[0] = (u8)ph; break;
    case TK_TSP: for (int r = 0; r < 4; r++) s.chain(ch, r)[1] = (u8)TSPS[r]; break;
    case TK_MIX: s.mix()[MX_TRK + t] = (u8)(tutVal - 0x20); e.lm[MX_TRK + t] = (u8)(tutVal - 0x20); break;
    case TK_ROWCOPY: for (int r = 1; r < 4; r++) memcpy(s.row(r), s.row(0), 6); break;
    case TK_MUTEROW: for (int k : INTRO) s.row(0)[k] = 0xFE; break;
    case TK_SWAP: { int sl = instN; instN = 0; nextSample(1); instN = sl; break; }
    case TK_SAVE: saveSongAs(); break;
  }
}

void UI::tutEnter(int i) {
  const TStep& q = steps()[i]; tut = i; tutPlay = 0; tutOk = -1; tutHold = false; clip = Clip(); int t = q.t;
  if (q.k == TK_NOTES) lastV[3] = 0x64; if (q.k == TK_NOTES && t < 3) lastV[2] = 36; if (q.k == TK_ROWS && tutPh(t) < 254) lastPh = tutPh(t);
  if (q.k == TK_PARAM) tutVal = s.inst(t)[instDef(s.inst(t)[0]).tail + q.off]; if (q.k == TK_MIX) tutVal = s.mix()[MX_TRK + t]; if (q.k == TK_SWAP) tutStr = getStr(s.inst(t) + I_PATH, 128);
  tutPre = q.k != TK_INFO && tutDone(); sys.tut = i + 1; sysDirty = true;
}
void UI::tutNext() {
  const TStep& q = steps()[tut]; int t = q.t, ch = t < 8 ? tutCh(t) : 0xFF, ph = t < 8 ? tutPh(t) : 0xFF;
  // repeats that teach nothing new are filled in, and the app says so
  if (q.k == TK_ROWS && t == 0) { for (int k = 1; k < 3; k++) if (tutPh(k) < 254) for (int r = 1; r < 4; r++) s.chain(tutCh(k), r)[0] = (u8)tutPh(k); say("The snare and hats now last 4 bars too", 4); }
  if (q.k == TK_NOTES && t > 3 && ch < 254 && ph < 254) { for (int r = 0; r < 4; r++) { s.chain(ch, r)[0] = (u8)ph; if (t == 4) s.chain(ch, r)[1] = (u8)TSPS[r]; } say(t == 4 ? "The chords now follow the bass" : "The tune now repeats for 4 bars", 4); }
  if (q.k == TK_MUTEROW && s.row(3)[0] != 0xFF) { for (int k = 0; k < 3; k++) s.row(3)[k] = 0xFE; say("Row 03 is now an ending without drums", 4); }
  if (tut + 1 >= tutCount()) { tutStop(); say("Tutorial finished. Have fun!", 4); return; }
  tutEnter(tut + 1);
}
void UI::tutStop() { tut = -1; sys.tut = 0; sysDirty = true; }
void UI::offerTutorial() {
  if (sys.tutSeen || tut >= 0) return; sys.tutSeen = 1; sysDirty = true;
  ask("NEW HERE? THE TUTORIAL WALKS YOU THROUGH MAKING A SONG.", {"START THE TUTORIAL", "NOT NOW"}, [this](int o) { if (o == 0) startTutorial(); });
}
void UI::tutorialMenu() {
  if (tut < 0) { ask("START THE TUTORIAL? THE SONG YOU HAVE OPEN IS SAVED FIRST.", {"START THE TUTORIAL", "CANCEL"}, [this](int o) { if (o == 0) startTutorial(); }); return; }
  ask(fmt("TUTORIAL, STEP %d OF %d", tut + 1, tutCount()), {"CONTINUE", "BACK ONE STEP", "SKIP THIS STEP", "LEAVE THE TUTORIAL"}, [this](int o) {
    if (tut < 0) return; if (o == 1) { if (tut > 0) tutEnter(tut - 1); } else if (o == 2) { if (!tutDone() && steps()[tut].k != TK_PLAY && steps()[tut].k != TK_PLAYSONG && steps()[tut].k != TK_INFO) tutAuto(); tutNext(); } else if (o == 3) { tutStop(); say("You can restart it from the ? screen", 4); } });
}
void UI::startTutorial() {
  std::error_code ec; std::string kept; sys.tutSeen = 1;
  if (getStr(s.d + O_NAME, 12) != "FIRSTLIGHT" || s.workSeconds > 600) {  // keep whatever was open, in a file of its own
    std::string n = safeName(getStr(s.d + O_NAME, 12)); if (n.empty()) n = "UNNAMED"; int k = 1; do kept = "/Songs/Backup/" + n + fmt(" BEFORE TUTORIAL %d.m8s", k++); while (fs::exists(fs::u8path(abs(kept)), ec));
    fs::create_directories(fs::u8path(abs("/Songs/Backup")), ec); if (!writeFile(abs(kept), songToBytes(s))) { say("COULD NOT SAVE YOUR SONG, TUTORIAL NOT STARTED", 5); return; } }
  { std::lock_guard<std::mutex> l(e.lock); e.stop(); for (auto& v : e.vc) { v.active = false; v.smp.s = nullptr; v.inst = -1; } tutorialSong(s, root); e.live = false; e.mute = 0; e.solo = 0; e.bindSamples(); e.resetAll(); }
  std::string n = "MYFIRSTSONG"; for (int k = 2; fs::exists(fs::u8path(abs("/Songs/" + n + ".m8s")), ec) && k < 100; k++) n = fmt("MY SONG %d", k); putStr(s.d + O_NAME, 12, n); putStr(s.d + O_DIR, 128, "/Songs/");
  songRow = songTop = trk = chainN = chainRow = chainCol = phN = phRow = phCol = instN = tblN = 0; lastV[0] = 0; lastV[2] = 36; lastV[3] = 0x64; lastV[4] = 0; lastPh = 0; sel = mapOn = help = false; goView(V_SONG); tutEnter(0); toastT = 0; if (!kept.empty()) say("Your song is kept in Songs/Backup", 4);
}
void UI::tutResume() { if (sys.tut > 0 && sys.tut <= tutCount() && getStr(s.d + O_NAME, 12).rfind("MY", 0) == 0) tutEnter(sys.tut - 1); else sys.tut = 0; }

// ------------------------------------------------------------- what to do next
Coach UI::coach() {
  Coach c; const TStep& q = steps()[tut]; int t = q.t;
  auto box = [&](float x, float y, float w, float h) { c.x = x; c.y = y; c.w = w; c.h = h; };
  auto press_ = [&](const std::string& a, u32 hold, int tap, int n = 1) { c.act = a; c.hold = hold; c.tap = tap; c.n = n; };
  const u32 E = 1u << K_EDIT, O = 1u << K_OPT, SH = 1u << K_SHIFT; static const char* DN[4] = {"LEFT", "UP", "DOWN", "RIGHT"};
  auto cell = [&](int r, int col) {  // true when the cursor is there
    gridBox(r, col, c.x, c.y, c.w, c.h); if (gr() == r && gc() == col) return true;
    c.act = "Tap the marked box, or push the stick to it."; c.move = gr() < r ? K_DOWN : gr() > r ? K_UP : gc() < col ? K_RIGHT : K_LEFT; return false; };
  auto go = [&](int want) {
    if (view == want) return true; static const char* N[13] = {"SONG", "CHAIN", "PHRASE", "INST", "TABLE", "PROJECT", "GROOVE", "SCALE", "INST. MODS", "INST. POOL", "MIXER", "WAVEFORMS", "EFFECTS"};
    if (view > V_FX && homeView() != V_PROJECT) { press_("Tap OPT to go back.", 0, K_OPT); return false; } if (view > V_FX && !narrow) { press_("Tap OPT to go back.", 0, K_OPT); return false; }
    if (mapShown()) { int i = tileOf(want); float x, y, w, h; tileRect(i, x, y, w, h); box(x, y, w, h); c.act = fmt("Tap %s on the map.", N[want]); }
    else if (narrow && want <= V_TABLE) { box(8 + want * 76.8f, tabRow() * 14, 73, 36); c.act = fmt("Tap %s.", N[want]); }
    else press_(fmt("Tap SHIFT for the map, then go to %s.", N[want]), 0, K_SHIFT);
    return false; };
  auto track = [&](int want, int k) {  // go to the chain or phrase of a track
    int ch = tutCh(k), ph = tutPh(k), r = tutRow(k); bool mine = trk == k;
    if (want == V_CHAIN) { if (mine && chainN == ch) { if (view == V_CHAIN) return true; if (view == V_PHRASE) return go(V_CHAIN); } }
    else if (mine && phN == ph && (view == V_PHRASE || view == V_INST || view == V_TABLE)) return go(V_PHRASE);
    else if (mine && view == V_CHAIN && chainN == ch) { if (s.chain(ch, chainRow)[0] != ph && !cell(0, 0)) return false; return go(V_PHRASE); }
    if (!go(V_SONG) || !cell(r, k)) return false; go(want); return false; };
  auto value = [&](int from, int to, int big, const std::string& goal) {  // hold EDIT and push until it fits
    int d = to - from, k = std::abs(d) >= big ? (d > 0 ? K_UP : K_DOWN) : d > 0 ? K_RIGHT : K_LEFT; press_(fmt("Hold EDIT and push %s until it is %s.", DN[k], goal.c_str()), E, k); };
  auto fresh = [&](bool phrase) { press_(phrase ? "Tap EDIT twice, quickly. That makes a new phrase." : "Tap EDIT twice, quickly. That makes a new chain.", 0, K_EDIT, 2); };
  auto field = [&](float fc, float fr) { int b = -1; float bd = 1e9f; for (size_t i = 0; i < last.size(); i++) { float d = std::fabs(last[i].r - fr) * 50 + std::fabs(last[i].c - fc * 1.02f); if (d < bd) { bd = d; b = (int)i; } } if (b < 0) return false; box(last[b].c * 12 - 6, last[b].r * 14 - 4, last[b].w * 12 + 10, 21); if (cur[view] == b) return true; c.act = "Tap the marked box."; return false; };
  auto inst = [&](int i) { if (!go(V_INST)) return false; if (instN == i) return true; int k = instN < i ? K_RIGHT : K_LEFT; press_(fmt("Hold OPT and push %s until the title says INST. %02X.", DN[k], i), O, k); return false; };

  if (q.k == TK_INFO) { c.info = true; c.act = t == 0 ? "Do what the marked boxes show. Stuck? Tap Do it." : t == 1 ? "Tap Next." : "Tap Next to finish."; if (t == 1 && view == V_SONG) box(4 * 12.f - 8, 5 * 14.f - 4, 29.5f * 12, 20); return c; }
  if (tutPre) { c.info = true; c.act = "This is already done. Tap Next."; return c; }
  if (tutOk >= 0) { c.act = "Done!"; return c; }
  if (tutDone()) { c.act = held ? "That is it. Now let go." : "Done!"; return c; }
  if (sel && q.k != TK_COPY && q.k != TK_ROWCOPY && isGrid()) { press_("Tap OPT to close the selection.", 0, K_OPT); return c; }
  int ch = tutCh(std::min(t, 7)), ph = tutPh(std::min(t, 7));
  switch (q.k) {
    case TK_SLOT: if (go(V_SONG) && cell(0, 0)) press_("Tap EDIT to put a chain here.", 0, K_EDIT); break;
    case TK_PHRASE: if (track(V_CHAIN, t) && cell(0, 0)) press_("Tap EDIT to add a phrase.", 0, K_EDIT); break;
    case TK_NEWCHAIN: if (go(V_SONG) && cell(tutRow(t), t)) fresh(false); break;
    case TK_NEWPHRASE: case TK_NEWTRACK: if (!tutOwn(t, false)) { if (go(V_SONG) && cell(tutRow(t), t)) fresh(false); } else if (track(V_CHAIN, t) && cell(0, 0)) fresh(true); break;
    case TK_NOTES: if (!track(V_PHRASE, t)) break; for (auto& n : q.n) {
        u8* p = s.phrase(ph, n.first); if (p[0] == n.second && p[2] == t) continue;
        if (p[0] > 127) { if (cell(n.first, 0)) press_("Tap EDIT to add a note.", 0, K_EDIT); } else if (p[0] != n.second) { if (cell(n.first, 0)) value(p[0], n.second, 12, noteName(n.second)); }
        else if (p[2] > 127) { if (cell(n.first, 2)) press_("Tap EDIT to set an instrument.", 0, K_EDIT); } else if (cell(n.first, 2)) value(p[2], t, 16, fmt("%02X (%s)", t, getStr(s.inst(t) + 1, 12).c_str()));
        break; } break;
    case TK_PLAY: if (e.playing()) c.act = "Listen. The little arrow shows which step plays. Leave it on."; else if (track(V_PHRASE, t)) press_("Tap PLAY.", 0, K_PLAY); break;
    case TK_PLAYSONG: if (tutSong()) c.act = t == 12 ? "Listen to it grow. Tap Next when you have heard enough." : "Listen."; else if (view == V_SONG || songRow != 0 || t == 12) { if (go(V_SONG) && cell(0, trk)) { if (e.playing()) press_("Tap PLAY to stop first.", 0, K_PLAY); else press_("Tap PLAY.", 0, K_PLAY); } } else press_("Hold SHIFT and tap PLAY.", SH, K_PLAY); break;
    case TK_VEL: if (track(V_PHRASE, t)) for (auto& n : q.n) if (s.phrase(ph, n.first)[1] >= 0x50) { if (cell(n.first, 1)) press_("Hold EDIT and push DOWN until it is 44 or lower.", E, K_DOWN); break; } break;
    case TK_COPY:
      if (!track(V_PHRASE, t)) break; if (clip.kind && clip.h == 8 && clip.w >= 3 && clip.kinds[0] == 0) { if (cell(8, 0)) press_("Hold SHIFT, then tap PASTE.", SH, K_EDIT); break; }
      if (!sel) { if (cell(0, 0)) press_("Hold SHIFT, then tap SELECT.", SH, K_OPT); break; } if (selR0 || selC0) { press_("Tap OPT. The selection should start at row 0, column N.", 0, K_OPT); break; }
      if (phRow != 7 || phCol < 2) { cell(7, 2); c.act = "Let go of SHIFT, then tap the marked box."; } else press_("Tap COPY.", 0, K_OPT); break;
    case TK_FX: {
      if (!track(V_PHRASE, t)) break; int r = q.n[0].first; u8* p = s.phrase(ph, r) + 3;
      if (fxPop) { int at = 0; for (size_t i = 0; i < fxList.size() && !at; i++) if (fxList[i] == F_RET) at = (int)i; box(tutFxX, tutFxY, tutFxX < 0 ? 0 : 42, 20); if (fxStick) { int g0 = fxGroup[fxIdx], P = fxPer(); if (fxIdx == at) press_("Tap EDIT to use RET.", 0, K_EDIT); else press_("Move to RET, or tap it.", 0, g0 ? K_UP : fxIdx / P < at / P ? K_DOWN : fxIdx / P > at / P ? K_UP : fxIdx < at ? K_RIGHT : K_LEFT); box(tutFxX, tutFxY, 42, 20); break; }
      if (fxIdx == at) { c.act = "Let go of EDIT to pick RET."; break; } c.act = "Keep holding EDIT and move to RET."; c.hold = E; int g0 = fxGroup[fxIdx]; c.tap = g0 ? K_UP : fxIdx / fxPer() < at / fxPer() ? K_DOWN : fxIdx / fxPer() > at / fxPer() ? K_UP : fxIdx < at ? K_RIGHT : K_LEFT; break; }
      if (p[0] != F_RET) { if (cell(r, 3)) press_("Hold EDIT and push UP for the list of commands.", E, K_UP); } else if (cell(r, 4)) value(p[1], q.n[0].second, 16, "03"); break; }
    case TK_PARAM: if (inst(t) && field(q.c, q.r)) press_("Hold EDIT and push UP a few times.", E, K_UP); break;
    case TK_ROWS: if (track(V_CHAIN, t)) for (int r = 1; r < 4; r++) { int v = s.chain(ch, r)[0]; if (v == ph) continue; if (cell(r, 0)) { if (v == 0xFF) press_("Tap EDIT to add the phrase again.", 0, K_EDIT); else value(v, ph, 16, hex2(ph)); } break; } break;
    case TK_TSP: if (track(V_CHAIN, t)) for (int r = 0; r < 4; r++) { int v = (int8_t)s.chain(ch, r)[1]; if (v == TSPS[r]) continue; if (cell(r, 1)) value(v, TSPS[r], 12, hex2(TSPS[r] & 255)); break; } break;
    case TK_MIX: if (go(V_MIXER) && field(1.f + t * 3 * 1.1f, 12)) press_("Hold EDIT and push DOWN once or twice.", E, K_DOWN); break;
    case TK_ROWCOPY: {
      if (!go(V_SONG)) break; if (clip.kind && clip.w == 8 && clip.h == 1 && clip.kinds[0] == 5) { for (int r = 1; r < 4; r++) { bool ok = true; for (int k = 0; k < 6; k++) ok &= s.row(r)[k] == s.row(0)[k]; if (ok) continue; if (cell(r, 0)) press_("Hold SHIFT, then tap PASTE.", SH, K_EDIT); break; } break; }
      if (!sel) { if (songRow == 0 || cell(0, 0)) { cell(0, trk); press_("Hold SHIFT, then tap SELECT and ROW.", SH, K_OPT); } } else if (selMode != 1) press_("Keep holding SHIFT and tap ROW.", SH, K_OPT); else press_("Let go of SHIFT, then tap COPY.", 0, K_OPT); break; }
    case TK_MUTEROW: if (go(V_SONG)) for (int k : INTRO) if (s.row(0)[k] != 0xFE) { if (cell(0, k)) press_("Hold EDIT and keep pushing UP until it is FE.", E, K_UP); break; } break;
    case TK_SWAP:
      if (view == V_FILES) { bool dir_ = fcur < (int)ents.size() && ents[fcur].dir; press_(dir_ ? "This is a folder. Push the stick DOWN to a sound." : "Push UP/DOWN to browse, PLAY to listen, EDIT to use it.", 0, dir_ ? K_DOWN : K_EDIT); if (!dir_ && fdir + "/" + ents[fcur].n == tutStr) { c.act = "Push UP/DOWN to browse, PLAY to listen, EDIT to use it."; c.tap = -1; c.move = K_DOWN; } break; }
      if (inst(0) && field(9, 9)) press_("Tap EDIT to open the sounds.", 0, K_EDIT); break;
    case TK_SAVE: if (go(V_PROJECT) && field(20.5f, 14)) press_("Tap EDIT to save.", 0, K_EDIT); break;
  }
  return c;
}
bool UI::tutSong() const { if (!e.playing()) return false; for (auto& k : e.tr) if (k.on && k.mode == PM_SONG) return true; return false; }
// An instrument of the tutorial that cannot make a sound, such as a synth that was switched to an empty sampler by accident, comes back
void UI::tutRepair() {
  if (view == V_INST || view == V_FILES || view == V_POOL || held) return; static const int want[6] = {IT_SAMPLER, IT_SAMPLER, IT_SAMPLER, IT_WAV, IT_HYPER, IT_SAMPLER}; const TStep& q = steps()[tut]; std::unique_ptr<Song> t;
  for (int i = 0; i < 6; i++) {
    int ty = s.inst(i)[0]; if (!(ty > 6 || (ty == IT_SAMPLER && !e.smp[i]) || (q.k == TK_PARAM && q.t == i && ty != want[i]))) continue; if (!t) { t = std::make_unique<Song>(); tutorialSong(*t, root); }
    std::lock_guard<std::mutex> l(e.lock); for (auto& v : e.vc) if (v.inst == i) { v.active = false; v.smp.s = nullptr; v.inst = -1; } memcpy(s.inst(i), t->inst(i), INST_SIZE); s.hyperShape[i] = t->hyperShape[i]; e.bindSamples(); if (!e.smp[i] && s.inst(i)[0] == IT_SAMPLER) return;
    if (q.k == TK_PARAM && q.t == i) tutVal = s.inst(i)[instDef(s.inst(i)[0]).tail + q.off]; say(fmt("Instrument %02X had lost its sound. It is back now.", i), 5); }
}
void UI::tutTick(double dt) {
  e.joinIdle = tut >= 0; if (tut < 0) return; tutRepair(); const TStep& q = steps()[tut]; if (q.k == TK_INFO || tutPre) return;
  if (q.k == TK_PLAY ? e.playing() : q.k == TK_PLAYSONG && tutSong()) tutPlay += dt;
  if (tutOk >= 0) { tutOk += dt; if (tutOk > .8 && !held && !dlg && !kbOn) tutNext(); return; }
  if (!held && tutDone()) { tutOk = 0; if (pf.haptic && sys.haptic) pf.haptic(1); }
}

// -------------------------------------------------------------------- drawing
void UI::tutCard(float& x, float& y, float& w, float& h, float& bx) const { if (narrow) { x = 8; y = (STRIP - .35f) * 14; w = 381; h = (tabRow() - STRIP) * 14 - 1; bx = 306; } else { x = 12; y = 331; w = 456; h = TUT_WIDE * 14 - 5; bx = 398; } }
bool UI::tutTap(float lx, float ly) {
  float x, y, w, h, bx; tutCard(x, y, w, h, bx); if (tut < 0 || ly < y || ly > y + h) return false; if (lx < bx - 4) return true;
  if (ly > y + h * .6f) tutorialMenu(); else tutPrimary(); return true;
}
bool UI::tutInfo() const { return tut >= 0 && (steps()[tut].k == TK_INFO || tutPre); }
void UI::tutPrimary() { const TStep& q = steps()[tut]; if (tutInfo() || ((q.k == TK_PLAY || q.k == TK_PLAYSONG) && e.playing() && tutPlay > 0)) tutNext(); else if (tutOk < 0) tutAuto(); }
void UI::tutDraw() {
  if (tut < 0 || dlg || kbOn || help || rState == 1) return; const TStep& q = steps()[tut]; Coach c = coach(); lastCoach = c; float x, y, w, h, bx; tutCard(x, y, w, h, bx); Col hot = col(T_PLAY), bgc = col(T_BG);
  g.rect(x, y, w, h, bgc); g.rect(x, y, w, h, fade(col(T_DEF), .14f)); g.rect(x, y, w, 1.5f, fade(hot, .25f)); g.rect(x, y, w * (tut + 1) / tutCount(), 1.5f, hot);
  std::string act = c.act, cnt = fmt("%d of %d", tut + 1, tutCount());
  if (pad && sys.hideTouch) for (auto& r : {std::pair<const char*, const char*>{"SELECT and ROW", "OPT twice"}, {"tap SELECT", "tap OPT to select"}, {"tap ROW", "tap OPT again"}, {"ap COPY", "ap OPT to copy"}, {"tap PASTE", "tap EDIT to paste"}}) { size_t k = act.find(r.first); if (k != std::string::npos) act.replace(k, strlen(r.first), r.second); }  // a controller has no changing labels
  if (pad && sys.hideTouch) { static const char* W_[4][2] = {{"EDIT", "EDIT (A)"}, {"OPT", "OPT (B)"}, {"SHIFT", "SHIFT (LB)"}, {"PLAY", "PLAY (Start)"}}; for (auto& r : W_) { size_t k = act.find(r[0]); if (k != std::string::npos && (k + strlen(r[0]) >= act.size() || !isalpha((unsigned char)act[k + strlen(r[0])]))) act.replace(k, strlen(r[0]), r[1]); } if (c.info) { size_t k = act.find("Tap Next"); if (k != std::string::npos) act.replace(k, 8, "Press A"); } }
  // heading, why, what to do. One size for all of it, a little smaller when a step needs more room
  float tw = bx - x - 18, z = 1.05f, hw, gap = 3; for (; z > .7f; z -= .05f) { hw = g.readLine(z) / g.sy; if (hw + gap + para(0, 0, tw, q.why, 0, z, 0, false) + gap + para(0, 0, tw, act, 0, z, 0, false) <= h - 8) break; } tutSize = z; tutOver = z < .78f;
  float ty = y + 5; g.readD(g.ox + (x + 8) * g.sx, g.oy + ty * g.sy, q.title, col(T_TITLE), z); g.readD(g.ox + (bx - 10) * g.sx - g.readW(cnt, z), g.oy + ty * g.sy, cnt, col(T_DEF), z); ty += hw + gap; ty += para(x + 8, ty, tw, q.why, col(T_VAL), z) + gap; para(x + 8, ty, tw, act, tutOk >= 0 ? hot : col(T_CUR), z, mixCol(col(T_CUR), 0xFFFFFFFF, .75f));
  bool next = tutInfo() || ((q.k == TK_PLAY || q.k == TK_PLAYSONG) && tutPlay > 0 && e.playing()); float bw = x + w - bx, h1 = h * .6f - 3, pu = .5f + .5f * (float)std::sin(now * 5);
  auto lab = [&](const char* t, float cy, Col k) { float u = readFit(t, bw - 10); g.readD(g.ox + (bx + (bw - 3) / 2) * g.sx - g.readW(t, u) * .5f, g.oy + cy * g.sy - g.readLine(u) * .5f, t, k, u); };
  g.rect(bx, y + 3, bw - 3, h1, fade(next ? hot : col(T_DEF), next ? .25f + .2f * pu : .24f)); lab(next ? "Next" : "Do it", y + 3 + h1 / 2, next ? hot : col(T_VAL)); g.rect(bx, y + h * .6f + 2, bw - 3, h * .4f - 5, fade(col(T_DEF), .14f)); lab("Menu", y + h * .8f, col(T_DEF));
  auto frame_ = [&](float X, float Y, float W_, float H_, float lw) { Col k = fade(hot, .45f + .55f * pu); g.rectD(X, Y, W_, H_, fade(hot, .07f + .09f * pu)); g.rectD(X, Y, W_, lw, k); g.rectD(X, Y + H_ - lw, W_, lw, k); g.rectD(X, Y, lw, H_, k); g.rectD(X + W_ - lw, Y, lw, H_, k); };
  if (c.w > 0) frame_(g.ox + c.x * g.sx, g.oy + c.y * g.sy, c.w * g.sx, c.h * g.sy, 1.6f * dens);
  if (pad && sys.hideTouch) return; int dk = c.tap >= 0 && c.tap < 4 ? c.tap : c.move; bool shiftDone = false;
  for (int i = 0; i < nBtn; i++) { Btn& b = btn[i]; if (b.key == STICK || b.key > 7 || !(((c.hold >> b.key) & 1) || c.tap == b.key)) continue; if (b.key == K_SHIFT) { if (shiftDone) continue; shiftDone = true; } frame_(b.x + 2 * dens, b.y + 2 * dens, b.w - 4 * dens, b.h - 4 * dens, 2 * dens); if ((c.hold >> b.key) & 1) g.textD(b.x + b.w / 2 - g.textW("HOLD", true) * .5f, b.y + 5 * dens, "HOLD", hot, true); else if (c.n > 1) g.textD(b.x + b.w / 2 - g.textW("X2", true) * .5f, b.y + 5 * dens, "X2", hot, true); }
  if (dk >= 0) { static const int DX[4] = {-1, 0, 0, 1}, DY[4] = {0, -1, 1, 0}; float a = stR * .2f, r = stR * (.80f + .10f * pu), X = stX + DX[dk] * r, Y = stY + DY[dk] * r; g.triD(X, Y, X - DX[dk] * a - DY[dk] * a, Y - DY[dk] * a - DX[dk] * a, X - DX[dk] * a + DY[dk] * a, Y - DY[dk] * a + DX[dk] * a, hot); g.ringD(stX, stY, stR, 1.6f * dens, fade(hot, .35f + .4f * pu)); }
}
