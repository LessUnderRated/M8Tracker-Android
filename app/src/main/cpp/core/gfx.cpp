#include "gfx.h"
#include "font_data.h"
#include "read_font.h"
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#if defined(__clang__)
#pragma clang diagnostic ignored "-Wunused-function"
#endif
#include "stb/stb_truetype.h"
#include <algorithm>
#include <cmath>

static float segDist(float px, float py, float ax, float ay, float bx, float by) {
  float dx = bx - ax, dy = by - ay, l = dx * dx + dy * dy, t = l > 0 ? ((px - ax) * dx + (py - ay) * dy) / l : 0; t = std::min(1.f, std::max(0.f, t));
  dx = ax + dx * t - px; dy = ay + dy * t - py; return std::sqrt(dx * dx + dy * dy);
}
struct Seg { float a, b, c, d; };
static std::vector<Seg> strokes(const uint16_t* g) {
  auto on = [&](int x, int y) { return x >= 0 && y >= 0 && x < 9 && y < 9 && ((g[y] >> (8 - x)) & 1); };
  std::vector<Seg> s;
  for (int y = 0; y < 9; y++) for (int x = 0; x < 9; x++) {
    if (!on(x, y)) continue;
    bool any = false;
    if (on(x + 1, y)) { int e = x + 1; if (!on(x - 1, y)) { while (on(e + 1, y)) e++; s.push_back({(float)x, (float)y, (float)e, (float)y}); } any = true; }
    if (on(x, y + 1)) { int e = y + 1; if (!on(x, y - 1)) { while (on(x, e + 1)) e++; s.push_back({(float)x, (float)y, (float)x, (float)e}); } any = true; }
    if (on(x + 1, y + 1) && !on(x + 1, y) && !on(x, y + 1)) { s.push_back({(float)x, (float)y, x + 1.f, y + 1.f}); any = true; }
    if (on(x - 1, y + 1) && !on(x - 1, y) && !on(x, y + 1)) { s.push_back({(float)x, (float)y, x - 1.f, y + 1.f}); any = true; }
    if (!any) s.push_back({(float)x, (float)y, (float)x, (float)y});
  }
  return s;
}
// atlas layout: row 0 holds a solid block and the line profile, then 16 glyphs per row normal, then big
void Atlas::build(float x1, float y1, float big, float wt, float read) {
  if (x1 == gx && y1 == gy && big == bigScale && wt == weight && read == readPx && w) return;
  static int serial = 0; gx = x1; gy = y1; bigScale = big; weight = wt; readPx = read; rev = ++serial;
  cw = (int)std::ceil(11 * gx) + 2; ch = (int)std::ceil(11 * gy) + 2; bw = (int)std::ceil(11 * big) + 2; bh = (int)std::ceil(11 * big) + 2;
  pix = bpix = 0; if (wt <= 0) { pix = std::max(1, (int)std::floor(std::min(1.5f * gx, 1.4f * gy) + .6f)); bpix = std::max(1, (int)std::floor(1.75f * big + .5f)); cw = 5 * pix + 2; ch = 7 * pix + 2; bw = 5 * bpix + 2; bh = 7 * bpix + 2; }  // whole device pixels, so the edges stay sharp. Spaced like the M8: letters 5 wide in cells of 8 by 10
  w = std::max(std::max(cw, bw) * 16, 64); by = 8 + ch * 6; h = by + bh * 6;
  stbtt_fontinfo fi; stbtt_InitFont(&fi, READ_FONT, 0); float fs = stbtt_ScaleForMappingEmToPixels(&fi, read); int up, dn, lg; stbtt_GetFontVMetrics(&fi, &up, &dn, &lg); readUp = up * fs; int rx = 1, ry = h + 1, rowH = 0;
  for (int i = 0; i < 95; i++) { int a, l, x0, y0, x2, y2; stbtt_GetCodepointHMetrics(&fi, 32 + i, &a, &l); stbtt_GetCodepointBitmapBox(&fi, 32 + i, fs, fs, &x0, &y0, &x2, &y2); int W = x2 - x0, H = y2 - y0; if (rx + W + 2 > w) { rx = 1; ry += rowH + 2; rowH = 0; } rd[i] = {a * fs, (short)rx, (short)ry, (short)W, (short)H, (short)x0, (short)y0}; rx += W + 2; rowH = std::max(rowH, H); }
  h = ry + rowH + 2; px.assign((size_t)w * h, 0); for (int i = 0; i < 95; i++) if (rd[i].w > 0 && rd[i].h > 0) stbtt_MakeCodepointBitmap(&fi, &px[(size_t)rd[i].y * w + rd[i].x], rd[i].w, rd[i].h, w, fs, fs, 32 + i);
  for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) px[y * w + x] = 255;
  static const uint8_t prof[8] = {0, 255, 255, 255, 255, 255, 255, 0};
  for (int y = 0; y < 8; y++) for (int x = 8; x < 12; x++) px[y * w + x] = prof[y];
  if (pix) {
    for (int pass = 0; pass < 2; pass++) for (int i = 0; i < 94; i++) { int q = pass ? bpix : pix, gw = pass ? bw : cw, gh = pass ? bh : ch, ox = (i % 16) * gw + 1, oy = (pass ? by : 8) + (i / 16) * gh + 1; for (int y = 0; y < 7 * q; y++) for (int x = 0; x < 5 * q; x++) if ((FONT5[i][y / q] >> (4 - x / q)) & 1) px[(size_t)(oy + y) * w + ox + x] = 255; }
    return;
  }
  for (int pass = 0; pass < 2; pass++) {
    float kx = pass ? big : gx, ky = pass ? big : gy, k = std::min(kx, ky); int gw = pass ? bw : cw, gh = pass ? bh : ch, y0 = pass ? by : 8; float r = (pass ? .58f : .5f) * wt * k;
    for (int i = 0; i < 94; i++) {
      auto sg = strokes(FONT9[i]); int ox = (i % 16) * gw, oy = y0 + (i / 16) * gh;
      for (int y = 0; y < gh; y++) for (int x = 0; x < gw; x++) {
        float d = 1e9f; for (auto& q : sg) d = std::min(d, segDist(x - .5f - kx, y - .5f - ky, q.a * kx, q.b * ky, q.c * kx, q.d * ky));
        float a = r - d + .5f; px[(oy + y) * w + ox + x] = (uint8_t)(std::min(1.f, std::max(0.f, a)) * 255);
      }
    }
  }
}

void Gfx::quad(float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, Col c) {
  Vtx q[4] = {{x0, y0, u0, v0}, {x1, y0, u1, v0}, {x1, y1, u1, v1}, {x0, y1, u0, v1}};
  for (auto& p : q) { p.c[0] = (c >> 16) & 255; p.c[1] = (c >> 8) & 255; p.c[2] = c & 255; p.c[3] = c >> 24; }
  v.push_back(q[0]); v.push_back(q[1]); v.push_back(q[2]); v.push_back(q[0]); v.push_back(q[2]); v.push_back(q[3]);
}
void Gfx::rectD(float x, float y, float w, float h, Col c) { float u = 2.f / at.w, t = 2.f / at.h; quad(x, y, x + w, y + h, u, t, u, t, c); }
void Gfx::triD(float x0, float y0, float x1, float y1, float x2, float y2, Col c) {
  size_t n = v.size(); rectD(0, 0, 1, 1, c); v.resize(n + 3); v[n].x = x0; v[n].y = y0; v[n + 1].x = x1; v[n + 1].y = y1; v[n + 2].x = x2; v[n + 2].y = y2;
}
void Gfx::lineD(float x0, float y0, float x1, float y1, float w, Col c) {  // quad with a soft edge across its width
  float dx = x1 - x0, dy = y1 - y0, l = std::sqrt(dx * dx + dy * dy); if (l < 1e-4f) { dx = 1; dy = 0; l = 1; }
  float half = w * .5f + .5f, nx = -dy / l * half, ny = dx / l * half, ex = dx / l * w * .25f, ey = dy / l * w * .25f, u = 10.f / at.w;
  // map so that one texel of falloff at each side equals one device pixel
  float tx = std::min(3.f, 3.f), t0 = (4.f - tx - .5f) / at.h, t1 = (4.f + tx + .5f) / at.h;
  if (half > 4.5f) { t0 = 1.0f / at.h; t1 = 7.0f / at.h; }
  else { t0 = (4.f - half) / at.h; t1 = (4.f + half) / at.h; if (half < 3.5f) { t0 = .5f / at.h; t1 = 7.5f / at.h; } }
  size_t n = v.size(); quad(0, 0, 1, 1, u, t0, u, t1, c);
  float X[4] = {x0 - ex - nx, x1 + ex - nx, x1 + ex + nx, x0 - ex + nx}, Y[4] = {y0 - ey - ny, y1 + ey - ny, y1 + ey + ny, y0 - ey + ny}; static const int ix[6] = {0, 1, 2, 0, 2, 3};
  for (int i = 0; i < 6; i++) { v[n + i].x = X[ix[i]]; v[n + i].y = Y[ix[i]]; v[n + i].v = ix[i] < 2 ? t0 : t1; }
}
void Gfx::ringD(float cx, float cy, float r, float w, Col c) {
  const int N = 64; for (int i = 0; i < N; i++) { float a = i * 6.2831853f / N, b = (i + 1) * 6.2831853f / N; lineD(cx + std::cos(a) * r, cy + std::sin(a) * r, cx + std::cos(b) * r, cy + std::sin(b) * r, w, c); }
}
void Gfx::discD(float cx, float cy, float r, Col c) {
  const int N = 48; for (int i = 0; i < N; i++) { float a = i * 6.2831853f / N, b = (i + 1) * 6.2831853f / N; triD(cx, cy, cx + std::cos(a) * r, cy + std::sin(a) * r, cx + std::cos(b) * r, cy + std::sin(b) * r, c); }
}
void Gfx::bandD(float cx, float cy, float r0, float r1, float a0, float a1, Col c0, Col c1, Col d0, Col d1) {
  size_t n = v.size(); rectD(0, 0, 1, 1, c0); const float ca = std::cos(a0), sa = std::sin(a0), cb = std::cos(a1), sb = std::sin(a1); const float X[4] = {cx + ca * r0, cx + ca * r1, cx + cb * r1, cx + cb * r0}, Y[4] = {cy + sa * r0, cy + sa * r1, cy + sb * r1, cy + sb * r0}; const Col K[4] = {c0, c1, d1, d0}; static const int ix[6] = {0, 1, 2, 0, 2, 3};
  for (int i = 0; i < 6; i++) { Vtx& q = v[n + i]; const Col k = K[ix[i]]; q.x = X[ix[i]]; q.y = Y[ix[i]]; q.c[0] = (k >> 16) & 255; q.c[1] = (k >> 8) & 255; q.c[2] = k & 255; q.c[3] = k >> 24; }
}
float Gfx::textW(const std::string& s, bool big) const { return s.size() * (!big ? 12.f * sx : bigAdv > 0 ? bigAdv : at.bpix ? 8.f * at.bpix : 12.f * at.bigScale); }
void Gfx::textD(float x, float y, const std::string& s, Col c, bool big) {
  // glyphs sit centred in their 12x14 cell, whatever the cell is stretched to
  float kx = big ? at.bigScale : at.gx, ky = big ? at.bigScale : at.gy, adv = !big ? 12 * sx : bigAdv > 0 ? bigAdv : at.bpix ? 8.f * at.bpix : 12 * kx, dx = big ? 0 : (sx - kx) * 4.5f, dy = big ? 1.5f * ky : 7.f * sy - 5.5f * ky; int gw = big ? at.bw : at.cw, gh = big ? at.bh : at.ch, y0 = big ? at.by : 8;
  for (size_t i = 0; i < s.size(); i++) {
    int g = (unsigned char)s[i] - 33; if (g < 0 || g > 93) continue;
    float X = std::floor(x + i * adv + dx + .5f) - 1, Y = std::floor(y + dy + .5f) - 1; if (int q = big ? at.bpix : at.pix) { X = std::floor(x + i * adv + (big ? adv * .5f : 4.5f * adv / 12) - 2.5f * q + .5f) - 1; Y = std::floor(y + (big ? 7.f * ky : 6.7f * sy) - 3.5f * q + .5f) - 1; } int ax = (g % 16) * gw, ay = y0 + (g / 16) * gh;
    quad(X, Y, X + gw, Y + gh, (float)ax / at.w, (float)ay / at.h, (float)(ax + gw) / at.w, (float)(ay + gh) / at.h, c);
  }
}
float Gfx::readW(const std::string& s, float z) const { float w = 0; for (unsigned char c : s) if (c >= 32 && c < 127) w += at.rd[c - 32].adv * z; return w; }
void Gfx::readD(float x, float y, const std::string& s, Col c, float z) {
  float base = y + (at.readPx * 1.32f * z - at.readPx * z) * .5f + at.readUp * z * .98f; if (z == 1) base = std::floor(base + .5f);
  for (unsigned char ch : s) {
    if (ch < 32 || ch > 126) continue; const Atlas::Read& r = at.rd[ch - 32]; float X = x + r.ox * z, Y = base + r.oy * z; if (z == 1) X = std::floor(X + .5f);
    if (r.w > 0) quad(X, Y, X + r.w * z, Y + r.h * z, (float)r.x / at.w, (float)r.y / at.h, (float)(r.x + r.w) / at.w, (float)(r.y + r.h) / at.h, c); x += r.adv * z;
  }
}

void rasterise(const Gfx& g, int W, int H, Col bg, std::vector<uint8_t>& out) {
  std::vector<float> f((size_t)W * H * 3); for (size_t i = 0; i < (size_t)W * H; i++) { f[i * 3] = (float)((bg >> 16) & 255); f[i * 3 + 1] = (float)((bg >> 8) & 255); f[i * 3 + 2] = (float)(bg & 255); }
  auto samp = [&](float u, float v) { float x = u * g.at.w - .5f, y = v * g.at.h - .5f; int ix = (int)std::floor(x), iy = (int)std::floor(y); float fx = x - ix, fy = y - iy; auto p = [&](int a, int b) { a = std::min(std::max(a, 0), g.at.w - 1); b = std::min(std::max(b, 0), g.at.h - 1); return (float)g.at.px[(size_t)b * g.at.w + a]; }; return ((p(ix, iy) * (1 - fx) + p(ix + 1, iy) * fx) * (1 - fy) + (p(ix, iy + 1) * (1 - fx) + p(ix + 1, iy + 1) * fx) * fy) / 255.f; };
  for (size_t i = 0; i + 2 < g.v.size(); i += 3) {
    const Vtx *a = &g.v[i], *b = a + 1, *c = a + 2; float ar = (b->x - a->x) * (c->y - a->y) - (c->x - a->x) * (b->y - a->y); if (std::fabs(ar) < 1e-6f) continue;
    int x0 = std::max(0, (int)std::floor(std::min({a->x, b->x, c->x}))), x1 = std::min(W - 1, (int)std::ceil(std::max({a->x, b->x, c->x}))), y0 = std::max(0, (int)std::floor(std::min({a->y, b->y, c->y}))), y1 = std::min(H - 1, (int)std::ceil(std::max({a->y, b->y, c->y})));
    for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
      float px = x + .5f, py = y + .5f, w0 = ((b->x - px) * (c->y - py) - (c->x - px) * (b->y - py)) / ar, w1 = ((c->x - px) * (a->y - py) - (a->x - px) * (c->y - py)) / ar, w2 = 1 - w0 - w1;
      if (w0 < 0 || w1 < 0 || w2 < 0 || (w2 == 0 && ar > 0)) continue;
      float al = samp(a->u * w0 + b->u * w1 + c->u * w2, a->v * w0 + b->v * w1 + c->v * w2) * (a->c[3] * w0 + b->c[3] * w1 + c->c[3] * w2) / 255.f; float* d = &f[((size_t)y * W + x) * 3]; for (int k = 0; k < 3; k++) d[k] += (a->c[k] * w0 + b->c[k] * w1 + c->c[k] * w2 - d[k]) * al;
    }
  }
  out.resize(f.size()); for (size_t i = 0; i < f.size(); i++) out[i] = (uint8_t)std::min(255.f, std::max(0.f, f[i] + .5f));
}
