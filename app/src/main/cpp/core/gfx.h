// Vertex-list renderer. The same quads are drawn by GLES on the phone and by a
// software rasteriser in the desktop harness.
#pragma once
#include <cstdint>
#include <string>
#include <vector>
typedef uint32_t Col;  // 0xAARRGGBB
struct Vtx { float x, y, u, v; uint8_t c[4]; };

inline Col mixCol(Col a, Col b, float t) {
  Col r = 0; for (int i = 0; i < 32; i += 8) { float x = (float)((a >> i) & 255), y = (float)((b >> i) & 255); r |= (Col)(x + (y - x) * t + .5f) << i; } return r;
}
inline Col fade(Col c, float a) { return (c & 0xFFFFFF) | ((Col)(((c >> 24) & 255) * a) << 24); }

// Font atlas: one channel, generated from pixel strokes at the exact device scale
struct Atlas {
  int w = 0, h = 0, cw = 0, ch = 0, rev = 0; float gx = 0, gy = 0, bigScale = 0, weight = 1; int bw = 0, bh = 0, by = 0, pix = 0, bpix = 0;  // pix, bpix: size of one font pixel when the pixel font is used, 0 for the smooth one
   // gx, gy: glyph pixels per font unit
  struct Read { float adv; short x, y, w, h, ox, oy; } rd[95]; float readPx = 0, readUp = 0;  // proportional font for sentences: line size and ascent in pixels
  std::vector<uint8_t> px;
  void build(float gx, float gy, float big, float weight, float read);  // big: scale of button labels. weight 0 is the pixel font
};

struct Gfx {
  float bigAdv = 0;  // letter distance of button labels, 0 for the normal one
  std::vector<Vtx> v; Atlas at, spare; float sx = 1, sy = 1, ox = 0, oy = 0;  // logical to device transform, rows may be taller than wide
  float ln() const { return sx < sy ? sx : sy; }
  void clear() { v.clear(); }
  void quad(float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, Col c);
  // device space
  void rectD(float x, float y, float w, float h, Col c);
  void lineD(float x0, float y0, float x1, float y1, float w, Col c);
  void triD(float x0, float y0, float x1, float y1, float x2, float y2, Col c);
  void ringD(float cx, float cy, float r, float w, Col c);
  void discD(float cx, float cy, float r, Col c);
  void bandD(float cx, float cy, float r0, float r1, float a0, float a1, Col c0, Col c1, Col d0, Col d1);  // piece of a ring from angle a0 to a1, blends c (at a0) into d (at a1), inner to outer colour
  void textD(float x, float y, const std::string& s, Col c, bool big);  // top-left
  float textW(const std::string& s, bool big) const;
  // sentences. size 1 is the size the font was made for. y is the top of the line, readLine() the distance between lines
  void readD(float x, float y, const std::string& s, Col c, float size = 1); float readW(const std::string& s, float size = 1) const; float readLine(float size = 1) const { return at.readPx * 1.32f * size; }
  // logical space
  void rect(float x, float y, float w, float h, Col c) { rectD(ox + x * sx, oy + y * sy, w * sx, h * sy, c); }
  void line(float x0, float y0, float x1, float y1, float w, Col c) { lineD(ox + x0 * sx, oy + y0 * sy, ox + x1 * sx, oy + y1 * sy, w * ln(), c); }
  void text(float x, float y, const std::string& s, Col c) { textD(ox + x * sx, oy + y * sy, s, c, false); }
};
void rasterise(const Gfx& g, int W, int H, Col bg, std::vector<uint8_t>& rgb);  // desktop only
