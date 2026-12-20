// JNI glue: AAudio streams, GLES3 drawing, native MIDI.
#include <GLES3/gl3.h>
#include <aaudio/AAudio.h>
#include <amidi/AMidi.h>
#include <android/log.h>
#include <jni.h>
#include <atomic>
#include <memory>
#include <thread>
#include "ui.h"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, "ax8", __VA_ARGS__)

static JavaVM* vm; static jobject gAct; static jmethodID mCall;
static std::unique_ptr<Song> song; static std::unique_ptr<Engine> eng; static std::unique_ptr<UI> ui;

// posts a request to the activity. op: 0 haptic 1 mic 2 import 3 share 4 settings changed 5 midi dialog 6 controller dialog
static void callJava(int op, int arg, const std::string& s = "") {
  JNIEnv* env = nullptr; bool att = false; if (vm->GetEnv((void**)&env, JNI_VERSION_1_6) != JNI_OK) { vm->AttachCurrentThread(&env, nullptr); att = true; }
  if (gAct) { jstring j = env->NewStringUTF(s.c_str()); env->CallVoidMethod(gAct, mCall, op, arg, j); if (env->ExceptionCheck()) env->ExceptionClear(); env->DeleteLocalRef(j); } if (att) vm->DetachCurrentThread();
}

// ------------------------------------------------------------------- audio
static AAudioStream *outS, *inS; static std::mutex audM; static std::atomic<bool> restart{false}; static std::atomic<AAudioStream*> inLive{nullptr}; static int inCh = 2, lastX = 0; static bool wantIn = false; static std::atomic<bool> wantOut{false};
static aaudio_data_callback_result_t onAudio(AAudioStream* st, void*, void* data, int32_t n) {
  float* out = (float*)data; static float in[8192]; AAudioStream* is = inLive.load(std::memory_order_acquire);
  for (int32_t done = 0; done < n;) {
    int32_t c = std::min(n - done, 1024); const float* ip = nullptr;
    if (is) {
      static float raw[8192]; memset(in, 0, sizeof(float) * 2 * c); int32_t got = AAudioStream_read(is, raw, c, 0);
      if (got > 0) { for (int i = 0; i < got; i++) { in[i * 2] = raw[i * inCh]; in[i * 2 + 1] = raw[i * inCh + (inCh > 1)]; } } ip = in;
      if (AAudioStream_getFramesWritten(is) - AAudioStream_getFramesRead(is) > 4 * c + 2 * AAudioStream_getFramesPerBurst(is)) AAudioStream_read(is, raw, c, 0);  // drop backlog so monitoring stays tight
    }
    eng->render(out + done * 2, ip, c); done += c;
  }
  int x = AAudioStream_getXRunCount(st); if (x > lastX) { lastX = x; int b = AAudioStream_getBufferSizeInFrames(st), cap = AAudioStream_getBufferCapacityInFrames(st), per = AAudioStream_getFramesPerBurst(st); if (b + per <= cap && b < per * 12) AAudioStream_setBufferSizeInFrames(st, b + per); }
  return AAUDIO_CALLBACK_RESULT_CONTINUE;
}
static void onErr(AAudioStream*, void*, aaudio_result_t e) { LOGI("stream error %s", AAudio_convertResultToText(e)); restart = true; }
static void closeIn() { inLive = nullptr; if (inS) { std::lock_guard<std::mutex> l(eng->lock); AAudioStream_requestStop(inS); AAudioStream_close(inS); inS = nullptr; } }
static void openIn() {
  if (inS) return; AAudioStreamBuilder* b; if (AAudio_createStreamBuilder(&b) != AAUDIO_OK) return; static const int preset[2] = {AAUDIO_INPUT_PRESET_UNPROCESSED, AAUDIO_INPUT_PRESET_VOICE_RECOGNITION};
  for (int p : preset) { AAudioStreamBuilder_setDirection(b, AAUDIO_DIRECTION_INPUT); AAudioStreamBuilder_setSampleRate(b, 48000); AAudioStreamBuilder_setFormat(b, AAUDIO_FORMAT_PCM_FLOAT); AAudioStreamBuilder_setPerformanceMode(b, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY); AAudioStreamBuilder_setInputPreset(b, p); AAudioStreamBuilder_setErrorCallback(b, onErr, nullptr); if (AAudioStreamBuilder_openStream(b, &inS) == AAUDIO_OK) break; inS = nullptr; }
  AAudioStreamBuilder_delete(b); if (!inS) { LOGI("no audio input"); return; } inCh = AAudioStream_getChannelCount(inS); if (inCh < 1 || inCh > 8 || AAudioStream_requestStart(inS) != AAUDIO_OK) { AAudioStream_close(inS); inS = nullptr; return; } LOGI("input open, %d channels", inCh); inLive = inS;
}
static void closeOut() { if (outS) { AAudioStream_requestStop(outS); AAudioStream_close(outS); outS = nullptr; } }
static bool openOut() {
  if (outS) return true; AAudioStreamBuilder* b; if (AAudio_createStreamBuilder(&b) != AAUDIO_OK) return false; bool ll = ui->sys.lowLatency; aaudio_result_t r = AAUDIO_ERROR_UNAVAILABLE;
  for (int mode = ll ? 0 : 2; mode < 3 && r != AAUDIO_OK; mode++) {  // exclusive low latency, shared low latency, plain
  ll = mode < 2;
  AAudioStreamBuilder_setDirection(b, AAUDIO_DIRECTION_OUTPUT); AAudioStreamBuilder_setSampleRate(b, 48000); AAudioStreamBuilder_setChannelCount(b, 2); AAudioStreamBuilder_setFormat(b, AAUDIO_FORMAT_PCM_FLOAT); AAudioStreamBuilder_setPerformanceMode(b, ll ? AAUDIO_PERFORMANCE_MODE_LOW_LATENCY : AAUDIO_PERFORMANCE_MODE_NONE); AAudioStreamBuilder_setSharingMode(b, mode == 0 ? AAUDIO_SHARING_MODE_EXCLUSIVE : AAUDIO_SHARING_MODE_SHARED); AAudioStreamBuilder_setUsage(b, AAUDIO_USAGE_MEDIA); AAudioStreamBuilder_setContentType(b, AAUDIO_CONTENT_TYPE_MUSIC); AAudioStreamBuilder_setDataCallback(b, onAudio, nullptr); AAudioStreamBuilder_setErrorCallback(b, onErr, nullptr);
  r = AAudioStreamBuilder_openStream(b, &outS); if (r != AAUDIO_OK) { LOGI("output mode %d failed: %s", mode, AAudio_convertResultToText(r)); outS = nullptr; }
  }
  AAudioStreamBuilder_delete(b); wantOut = true; if (r != AAUDIO_OK) return false;
  lastX = 0; AAudioStream_setBufferSizeInFrames(outS, AAudioStream_getFramesPerBurst(outS) * (ll ? 2 : 4)); r = AAudioStream_requestStart(outS); LOGI("output open burst %d rate %d mode %d", AAudioStream_getFramesPerBurst(outS), AAudioStream_getSampleRate(outS), AAudioStream_getPerformanceMode(outS)); return r == AAUDIO_OK;
}

// -------------------------------------------------------------------- midi
struct MDev { int id; AMidiDevice* dev; std::vector<AMidiInputPort*> to; std::vector<AMidiOutputPort*> from; bool pad; u8 st = 0, d[2] = {0, 0}; int nd = 0; bool sx = false; };
static std::vector<std::unique_ptr<MDev>> mdevs; static std::mutex midiM; static std::thread midiT; static std::atomic<bool> midiRun{false};
static void feed(MDev& m, const uint8_t* p, size_t n) {
  for (size_t i = 0; i < n; i++) {
    u8 b = p[i]; if (b >= 0xF8) { eng->midiQ.push(MidiMsg{{b, 0, 0}, 1, 0}); continue; } if (b == 0xF0) { m.sx = true; continue; } if (b == 0xF7) { m.sx = false; m.st = 0; continue; }
    if (b & 0x80) { m.sx = false; m.st = b; m.nd = 0; continue; } if (m.sx || !m.st) continue; m.d[m.nd++] = b; int need = (m.st & 0xF0) == 0xC0 || (m.st & 0xF0) == 0xD0 || m.st == 0xF1 || m.st == 0xF3 ? 1 : 2; if (m.nd < need) continue; m.nd = 0;
    MidiMsg q{{m.st, m.d[0], need == 2 ? m.d[1] : (u8)0}, (u8)(need + 1), 0}; if (m.pad && song->ctrlSurface) ui->lpQ.push(q); else eng->midiQ.push(q); if (m.st >= 0xF0) m.st = 0;
  }
}
static void midiLoop() {
  while (midiRun) {
    { std::lock_guard<std::mutex> l(midiM); MidiMsg m; while (eng->midiOut.pop(m)) if (m.port != 3) for (auto& d : mdevs) if (m.port == 4 ? d->pad : !(d->pad && song->ctrlSurface)) for (auto* t : d->to) AMidiInputPort_send(t, m.b, m.n);
      for (auto& d : mdevs) for (auto* f : d->from) { int32_t op; uint8_t b[256]; size_t n; int64_t ts; for (int k = 0; k < 16 && AMidiOutputPort_receive(f, &op, b, sizeof b, &n, &ts) > 0; k++) if (op == AMIDI_OPCODE_DATA) feed(*d, b, n); } }
    std::this_thread::sleep_for(std::chrono::microseconds(mdevs.empty() ? 20000 : 1000));
  }
}

// --------------------------------------------------------------------- gl
static GLuint prog, vbo, vao, tex; static int texRev = -1, gw, gh; static GLint uS;
static void glInit() {
  static const char* vs = "#version 300 es\nlayout(location=0) in vec2 p;layout(location=1) in vec2 t;layout(location=2) in vec4 c;uniform vec2 s;out vec2 u;out vec4 k;void main(){gl_Position=vec4(p.x*s.x-1.,1.-p.y*s.y,0.,1.);u=t;k=c;}";
  static const char* fsrc = "#version 300 es\nprecision mediump float;uniform sampler2D x;in highp vec2 u;in vec4 k;out vec4 o;void main(){o=vec4(k.rgb,k.a*texture(x,u).r);}";
  auto sh = [](GLenum t, const char* s) { GLuint h = glCreateShader(t); glShaderSource(h, 1, &s, nullptr); glCompileShader(h); GLint ok; glGetShaderiv(h, GL_COMPILE_STATUS, &ok); if (!ok) { char b[512]; glGetShaderInfoLog(h, 512, nullptr, b); LOGI("shader: %s", b); } return h; };
  prog = glCreateProgram(); glAttachShader(prog, sh(GL_VERTEX_SHADER, vs)); glAttachShader(prog, sh(GL_FRAGMENT_SHADER, fsrc)); glLinkProgram(prog); uS = glGetUniformLocation(prog, "s"); glGenVertexArrays(1, &vao); glGenBuffers(1, &vbo); glGenTextures(1, &tex); glBindVertexArray(vao); glBindBuffer(GL_ARRAY_BUFFER, vbo);
  glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glEnableVertexAttribArray(2); glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(Vtx), (void*)0); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(Vtx), (void*)8); glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vtx), (void*)16); texRev = -1;
}
static void glFrame() {
  Gfx& g = ui->g; glViewport(0, 0, gw, gh); Col b = ui->bg(); glClearColor(((b >> 16) & 255) / 255.f, ((b >> 8) & 255) / 255.f, (b & 255) / 255.f, 1); glClear(GL_COLOR_BUFFER_BIT); if (g.v.empty() || !g.at.w) return;
  glBindTexture(GL_TEXTURE_2D, tex); if (texRev != g.at.rev) { texRev = g.at.rev; glPixelStorei(GL_UNPACK_ALIGNMENT, 1); glTexImage2D(GL_TEXTURE_2D, 0, GL_R8, g.at.w, g.at.h, 0, GL_RED, GL_UNSIGNED_BYTE, g.at.px.data()); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE); }
  glUseProgram(prog); glUniform2f(uS, 2.f / gw, 2.f / gh); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glBindVertexArray(vao); glBindBuffer(GL_ARRAY_BUFFER, vbo); glBufferData(GL_ARRAY_BUFFER, g.v.size() * sizeof(Vtx), g.v.data(), GL_STREAM_DRAW); glDrawArrays(GL_TRIANGLES, 0, (GLsizei)g.v.size());
}

// -------------------------------------------------------------------- jni
static std::string str(JNIEnv* e, jstring j) { const char* c = e->GetStringUTFChars(j, nullptr); std::string s = c ? c : ""; if (c) e->ReleaseStringUTFChars(j, c); return s; }
#define JF(ret, name) extern "C" JNIEXPORT ret JNICALL Java_org_ax8_tracker_Native_##name
extern "C" JNIEXPORT jint JNICALL JNI_OnLoad(JavaVM* v, void*) { vm = v; return JNI_VERSION_1_6; }
JF(void, init)(JNIEnv* env, jclass, jobject act, jstring root) {
  if (gAct) env->DeleteGlobalRef(gAct); gAct = env->NewGlobalRef(act); jclass c = env->GetObjectClass(act); mCall = env->GetMethodID(c, "fromNative", "(IILjava/lang/String;)V"); if (ui) return; std::string r = str(env, root);
  song = std::make_unique<Song>(); eng = std::make_unique<Engine>(*song); ui = std::make_unique<UI>(*eng); ui->pf.haptic = [](int k) { callJava(0, k); }; ui->pf.micOpen = [](bool on) { callJava(1, on); }; ui->pf.openImport = [](const std::string& t) { callJava(2, 0, t); }; ui->pf.share = [](const std::string& p) { callJava(3, 0, p); }; ui->pf.settingsChanged = [] { callJava(4, 0); }; ui->pf.openMidi = [] { callJava(5, 0); }; ui->pf.openPads = [] { callJava(6, 0); };
  std::thread([r] { wtInit(true); loadUserTables(r); }).detach(); ui->init(r); ui->offerTutorial(); midiRun = true; midiT = std::thread(midiLoop);
}
JF(void, surface)(JNIEnv*, jclass) { glInit(); }
JF(void, resize)(JNIEnv*, jclass, jint w, jint h, jfloat d, jint l, jint t, jint r, jint b) { gw = w; gh = h; ui->resize(w, h, d, l, t, r, b); }
JF(void, hole)(JNIEnv*, jclass, jfloat x, jfloat y, jfloat r) { ui->setHole(x, y, r); }
JF(jint, frame)(JNIEnv*, jclass, jdouble dt) {  // bit 0 keep animating, bit 1 playing, bit 2 waveforms: full frame rate, no buttons
  ui->frame(dt); glFrame(); if (restart.exchange(false)) std::thread([] { std::lock_guard<std::mutex> l(audM); bool had = wantOut; closeIn(); closeOut(); if (had) openOut(); if (wantIn && had) openIn(); }).detach();
  static double retry = 0; if (wantOut && !outS && (retry += dt) > 1.5) { retry = 0; restart = true; } return (ui->animating() ? 1 : 0) | (eng->playing() ? 2 : 0) | (ui->full() ? 4 : 0);
}
JF(void, touch)(JNIEnv*, jclass, jint id, jint ph, jfloat x, jfloat y) { ui->touch(id, ph, x, y); }
JF(void, key)(JNIEnv*, jclass, jint k, jboolean down, jboolean pad) { if (pad) ui->padActive(true); if (k == 100) { if (down) ui->help = !ui->help; } else if (k >= 200) { if (down) ui->nav(k - 200); } else ui->key(k, down); }
JF(void, releaseAll)(JNIEnv*, jclass) { ui->releaseAll(); }
JF(void, padGone)(JNIEnv*, jclass) { ui->padActive(false); ui->releaseAll(); }
JF(jboolean, back)(JNIEnv*, jclass) { return ui->back(); }
JF(void, open)(JNIEnv* e, jclass, jstring p) { ui->openPath(str(e, p)); }
JF(void, say)(JNIEnv* e, jclass, jstring p) { ui->message(str(e, p)); }
JF(void, save)(JNIEnv*, jclass) { ui->autosave(true); }
JF(void, audio)(JNIEnv*, jclass, jboolean on) { std::lock_guard<std::mutex> l(audM); if (on) { openOut(); if (wantIn) openIn(); } else { wantOut = false; closeIn(); closeOut(); } }
JF(void, reopen)(JNIEnv*, jclass) { std::lock_guard<std::mutex> l(audM); if (!outS) return; closeIn(); closeOut(); openOut(); if (wantIn) openIn(); }
JF(void, mic)(JNIEnv*, jclass, jboolean on) { std::lock_guard<std::mutex> l(audM); wantIn = on; if (on && outS) openIn(); else if (!on) closeIn(); }
JF(void, transport)(JNIEnv*, jclass, jint op) { std::lock_guard<std::mutex> l(eng->lock); if (op == 0 || (op == 2 && eng->playing())) eng->stop(); else if (!eng->playing()) eng->playSong(ui->songRow); }
JF(jboolean, playing)(JNIEnv*, jclass) { return eng && eng->playing(); }
JF(jstring, title)(JNIEnv* e, jclass) { std::string n = getStr(song->d + O_NAME, 12); return e->NewStringUTF(n.empty() ? "UNTITLED" : n.c_str()); }
JF(jintArray, settings)(JNIEnv* e, jclass) { jint v[5] = {ui->sys.backlight, ui->sys.keepOn, ui->sys.background, ui->sys.lowLatency, ui->sys.input}; jintArray a = e->NewIntArray(5); e->SetIntArrayRegion(a, 0, 5, v); return a; }
JF(void, midiAdd)(JNIEnv* env, jclass, jint id, jobject dev, jboolean pad) {
  auto d = std::make_unique<MDev>(); d->id = id; d->pad = pad; if (AMidiDevice_fromJava(env, dev, &d->dev) != AMEDIA_OK) return; int ni = (int)AMidiDevice_getNumInputPorts(d->dev), no = (int)AMidiDevice_getNumOutputPorts(d->dev);
  for (int i = 0; i < ni && (!pad || i == 0); i++) { AMidiInputPort* p; if (AMidiInputPort_open(d->dev, i, &p) == AMEDIA_OK) d->to.push_back(p); } for (int i = 0; i < no; i++) { AMidiOutputPort* p; if (AMidiOutputPort_open(d->dev, i, &p) == AMEDIA_OK) d->from.push_back(p); }
  if (pad) { static const uint8_t prg[] = {0xF0, 0x00, 0x20, 0x29, 0x02, 0x0E, 0x0E, 0x01, 0xF7}; for (auto* p : d->to) AMidiInputPort_send(p, prg, sizeof prg); ui->padReset(); } LOGI("midi device %d: %d in %d out", id, ni, no); std::lock_guard<std::mutex> l(midiM); mdevs.push_back(std::move(d));
}
JF(void, midiRemove)(JNIEnv*, jclass, jint id) { std::lock_guard<std::mutex> l(midiM); for (size_t i = 0; i < mdevs.size(); i++) if (mdevs[i]->id == id) { auto& d = mdevs[i]; for (auto* p : d->to) AMidiInputPort_close(p); for (auto* p : d->from) AMidiOutputPort_close(p); AMidiDevice_release(d->dev); mdevs.erase(mdevs.begin() + i); return; } }
