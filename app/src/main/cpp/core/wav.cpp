// WAV reading/writing with smpl loop points and cue slice markers.
#include "synth.h"

static u32 r32(const u8* p) { return p[0] | p[1] << 8 | p[2] << 16 | (u32)p[3] << 24; }
static u16 r16(const u8* p) { return (u16)(p[0] | p[1] << 8); }
bool wavReadMem(const std::vector<u8>& b, Sample& s, std::string& err) {
  if (b.size() < 44 || memcmp(&b[0], "RIFF", 4) || memcmp(&b[8], "WAVE", 4)) { err = "NOT A WAV FILE"; return false; }
  int fmtTag = 0, bits = 0; size_t dp = 0, dl = 0;
  s.cues.clear(); s.loopStart = s.loopEnd = -1; s.ch = 1;
  for (size_t p = 12; p + 8 <= b.size();) {
    size_t len = r32(&b[p + 4]), q = p + 8, av = std::min(len, b.size() - q);
    if (!memcmp(&b[p], "fmt ", 4) && av >= 16) { fmtTag = r16(&b[q]); s.ch = r16(&b[q + 2]); s.rate = (int)r32(&b[q + 4]); bits = r16(&b[q + 14]); if (fmtTag == 0xFFFE && av >= 26) fmtTag = r16(&b[q + 24]); }
    else if (!memcmp(&b[p], "data", 4)) { dp = q; dl = av; }
    else if (!memcmp(&b[p], "smpl", 4) && av >= 60 && r32(&b[q + 28]) > 0) { s.loopStart = (int)r32(&b[q + 44]); s.loopEnd = (int)r32(&b[q + 48]); }
    else if (!memcmp(&b[p], "cue ", 4) && av >= 4) { u32 n = r32(&b[q]); for (u32 i = 0; i < n && 4 + (i + 1) * 24 <= av && i < 128; i++) s.cues.push_back((int)r32(&b[q + 4 + i * 24 + 20])); }
    p = q + len + (len & 1);
    if (p < q) break;
  }
  if (!dp || !bits) { err = "WAV HAS NO AUDIO DATA"; return false; }
  if (s.ch < 1 || s.ch > 2) { err = "ONLY MONO OR STEREO WAV"; return false; }
  if (!(fmtTag == 1 && (bits == 8 || bits == 16 || bits == 24 || bits == 32)) && !(fmtTag == 3 && bits == 32)) { err = "UNSUPPORTED WAV FORMAT"; return false; }
  int bs = bits / 8; size_t n = dl / bs; n -= n % s.ch; s.d.resize(n); const u8* p = &b[dp];
  for (size_t i = 0; i < n; i++, p += bs) {
    if (fmtTag == 3) { float f; memcpy(&f, p, 4); s.d[i] = std::isfinite(f) ? f : 0; }
    else if (bits == 8) s.d[i] = (p[0] - 128) / 128.f;
    else if (bits == 16) s.d[i] = (int16_t)r16(p) / 32768.f;
    else if (bits == 24) s.d[i] = ((int32_t)((u32)p[0] << 8 | (u32)p[1] << 16 | (u32)p[2] << 24) >> 8) / 8388608.f;
    else s.d[i] = (float)((int32_t)r32(p) / 2147483648.0);
  }
  s.bits = bits; if (s.rate < 100) s.rate = 44100;
  int fr = s.frames(); std::sort(s.cues.begin(), s.cues.end()); while (!s.cues.empty() && s.cues.back() >= fr) s.cues.pop_back();
  for (auto& c : s.cues) c = std::max(c, 0);
  if (s.loopStart < 0 || s.loopStart >= fr || s.loopEnd <= s.loopStart) s.loopStart = s.loopEnd = -1; else s.loopEnd = std::min(s.loopEnd, fr - 1);
  return true;
}
bool wavRead(const std::string& path, Sample& s, std::string& err) {
  std::vector<u8> b; if (!readFile(path, b)) { err = "FILE NOT FOUND"; return false; }
  if (!wavReadMem(b, s, err)) return false;
  s.path = path; return true;
}
bool wavWrite(const std::string& path, const Sample& s) {
  std::vector<u8> o; auto p32 = [&](u32 v) { for (int i = 0; i < 4; i++) o.push_back((u8)(v >> (8 * i))); }; auto p16 = [&](int v) { o.push_back((u8)v); o.push_back((u8)(v >> 8)); }; auto tag = [&](const char* t) { o.insert(o.end(), t, t + 4); };
  int bits = s.bits == 8 || s.bits == 24 || s.bits == 32 ? s.bits : 16, bs = bits / 8;
  u32 dl = (u32)(s.d.size() * bs); o.reserve(dl + 4096);
  tag("RIFF"); p32(0); tag("WAVE"); tag("fmt "); p32(16); p16(bits == 32 ? 3 : 1); p16(s.ch); p32((u32)s.rate); p32((u32)(s.rate * s.ch * bs)); p16(s.ch * bs); p16(bits);
  tag("data"); p32(dl);
  for (float f : s.d) {
    if (bits == 32) { u32 v; memcpy(&v, &f, 4); p32(v); continue; }
    f = clampf(f, -1.f, 1.f);
    if (bits == 8) o.push_back((u8)clampf(std::round(f * 127.f) + 128.f, 0, 255));
    else if (bits == 16) p16((int)std::lround(f * 32767.f));
    else { int v = (int)std::lround(f * 8388607.f); o.push_back((u8)v); o.push_back((u8)(v >> 8)); o.push_back((u8)(v >> 16)); }
  }
  if (dl & 1) o.push_back(0);
  if (s.loopStart >= 0) { tag("smpl"); p32(60); p32(0); p32(0); p32(1000000000u / (u32)s.rate); p32(60); p32(0); p32(0); p32(0); p32(1); p32(0); p32(0); p32(0); p32((u32)s.loopStart); p32((u32)s.loopEnd); p32(0); p32(0); }
  if (!s.cues.empty()) { tag("cue "); p32(4 + 24 * (u32)s.cues.size()); p32((u32)s.cues.size()); int i = 0; for (int c : s.cues) { p32(++i); p32((u32)c); tag("data"); p32(0); p32(0); p32((u32)c); } }
  u32 sz = (u32)o.size() - 8; for (int i = 0; i < 4; i++) o[4 + i] = (u8)(sz >> (8 * i));
  return writeFile(path, o);
}
