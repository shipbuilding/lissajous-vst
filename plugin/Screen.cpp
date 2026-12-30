// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 oasi instruments
#include "Editor.h"
#include <complex>
using namespace juce;
namespace ui {
static constexpr int N = lj::SCOPE;
Screen::Screen(Processor &p, int w, int h) : Thread("LISSAJOUS screen"), pr(p), W(w), H(h) {}
bool Screen::take(Image &i) { const ScopedLock g(lock); if (!fresh) return false; i = done, done = Image(), fresh = false; return true; }
void Screen::run() { while (!threadShouldExit()) { const auto t = Time::getMillisecondCounterHiRes(); { const ScopedLock g(lock); if (fresh) goto rest; } frame(); rest: cost = Time::getMillisecondCounterHiRes() - t; wait(jmax(4, 33 - (int)cost)); } }
void Screen::frame() {
  Image im(Image::ARGB, roundToInt((float)W * ZOOM), roundToInt((float)H * ZOOM), true, SoftwareImageType());
  { Graphics g(im); g.addTransform(AffineTransform::scale(ZOOM)); glass(g, {0, 0, (float)W, (float)H}); if (pr.screen == 0) scope(g); else home(g); }
  const ScopedLock g(lock); done = im, fresh = true;
}
void Screen::grid(Graphics &g, Rectangle<float> r, int nx, int ny) { // ten parts, the axes in fifths
  g.setColour(GRID); for (int i = 0; i <= nx; i++) g.fillRect(r.getX() + r.getWidth() * (float)i / (float)nx - 0.4f, r.getY(), 0.8f, r.getHeight()); for (int i = 0; i <= ny; i++) g.fillRect(r.getX(), r.getY() + r.getHeight() * (float)i / (float)ny - 0.4f, r.getWidth(), 0.8f);
  const auto c = r.getCentre(); g.setColour(GRID2), g.fillRect(r.getX(), c.y - 0.5f, r.getWidth(), 1.f), g.fillRect(c.x - 0.5f, r.getY(), 1.f, r.getHeight());
  for (int i = 0; i <= nx * 5; i++) g.fillRect(r.getX() + r.getWidth() * (float)i / (float)(nx * 5) - 0.4f, c.y - 2.5f, 0.8f, 5.f); for (int i = 0; i <= ny * 5; i++) g.fillRect(c.x - 2.5f, r.getY() + r.getHeight() * (float)i / (float)(ny * 5) - 0.4f, 5.f, 0.8f);
}

// ---- SCOPE
void Screen::beam(Rectangle<int> px) { // each moment gives the same light, over the way the beam goes in it: slow is bright
  const auto &v = pr.engine.view; const int w = px.getWidth(), h = px.getHeight();
  if (w != lw || h != lh) lw = w, lh = h, light.assign((size_t)(w * h), 0.f), glow.assign((size_t)((w / 4 + 1) * (h / 4 + 1)), 0.f), glow2 = glow, tube = Image(Image::ARGB, w, h, true, SoftwareImageType());
  for (float &x : light) x = x * 0.62f - 1e-5f, x = x < 0 ? 0 : x;
  if (v.sounding) {
    const double fs = (pr.getSampleRate() > 0 ? pr.getSampleRate() : 48000) * v.mul; const int end = v.at, num = jlimit(64, N - 64, (int)(fs * 0.036)); const float mid = (float)w / 2, k = (float)w * 0.44f, lamp = 0.3f + 0.7f * jlimit(0.f, 1.f, std::sqrt(v.lamp)), each = 1500.f * lamp / (float)num; float budget = 9e5f;
    auto get = [&](const std::vector<float> &b, int i) { return b[(size_t)((end - 2 - num + i + 2 * N) % N)]; };
    float ax = get(v.a, 0), bx = get(v.a, 1), cx = get(v.a, 2), ay = get(v.b, 0), by = get(v.b, 1), cy = get(v.b, 2);
    for (int i = 3; i < num && budget > 0; i++) {
      const float dx = get(v.a, i), dy = get(v.b, i), len = std::hypot(cx - bx, cy - by) * k; const int m = jlimit(1, 900, (int)(len * 1.3f) + 1); const float e = each / (float)m, q = 1.f / (float)m; budget -= (float)m;
      for (int j = 0; j < m; j++) { // between two samples it is round: Catmull-Rom
        const float t = (float)j * q; auto cr = [t](float y0, float y1, float y2, float y3) { return y1 + 0.5f * t * (y2 - y0 + t * (2 * y0 - 5 * y1 + 4 * y2 - y3 + t * (3 * (y1 - y2) + y3 - y0))); };
        const float x = mid + cr(ax, bx, cx, dx) * k, y = mid - cr(ay, by, cy, dy) * k; if (!(x >= 1 && y >= 1 && x < (float)w - 2 && y < (float)h - 2)) continue;
        const int xi = (int)x, yi = (int)y; const float fx = x - (float)xi, fy = y - (float)yi; float *p = &light[(size_t)(yi * w + xi)]; p[0] += e * (1 - fx) * (1 - fy), p[1] += e * fx * (1 - fy), p[w] += e * (1 - fx) * fy, p[w + 1] += e * fx * fy;
      }
      ax = bx, bx = cx, cx = dx, ay = by, by = cy, cy = dy;
    }
  }
  const int gw = w / 4, gh = h / 4; // the glow: a quarter of the size, smoothed twice
  for (int y = 0; y < gh; y++) for (int x = 0; x < gw; x++) { float s = 0; for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) s += std::min(4.f, light[(size_t)((y * 4 + j) * w + x * 4 + i)]); glow[(size_t)(y * gw + x)] = s / 16; }
  for (int pass = 0; pass < 2; pass++) {
    for (int y = 0; y < gh; y++) for (int x = 0; x < gw; x++) { float s = 0; for (int i = -2; i <= 2; i++) s += glow[(size_t)(y * gw + jlimit(0, gw - 1, x + i))]; glow2[(size_t)(y * gw + x)] = s / 5; }
    for (int y = 0; y < gh; y++) for (int x = 0; x < gw; x++) { float s = 0; for (int i = -2; i <= 2; i++) s += glow2[(size_t)(jlimit(0, gh - 1, y + i) * gw + x)]; glow[(size_t)(y * gw + x)] = s / 5; }
  }
  static const auto tone = [] { std::array<uint8_t, 1024> t; for (size_t i = 0; i < 1024; i++) t[i] = (uint8_t)(255 * (1 - std::exp(-(float)i / 1024 * 6))); return t; }();
  Image::BitmapData d(tube, Image::BitmapData::writeOnly); const bool ink = theme != 0; // light on glass, or ink on paper
  for (int y = 0; y < h; y++) { auto *o = reinterpret_cast<PixelARGB *>(d.getLinePointer(y)); for (int x = 0; x < w; x++) {
    const float gx = jlimit(0.f, (float)gw - 1.001f, ((float)x - 1.5f) / 4), gy = jlimit(0.f, (float)gh - 1.001f, ((float)y - 1.5f) / 4); const int xi = (int)gx, yi = (int)gy; const float fx = gx - (float)xi, fy = gy - (float)yi; const float *q = &glow[(size_t)(yi * gw + xi)], b = (q[0] * (1 - fx) + q[1] * fx) * (1 - fy) + (q[gw] * (1 - fx) + q[gw + 1] * fx) * fy;
    const int s = tone[(size_t)jlimit(0, 1023, (int)(light[(size_t)(y * w + x)] * 420))], a = tone[(size_t)jlimit(0, 1023, (int)(b * 300))] * 2 / 5, al = jmax(s, a); if (ink) o[x] = PixelARGB((uint8)al, (uint8)((s * 20 + (al - s) * 70) / 255), (uint8)((s * 28 + (al - s) * 110) / 255), (uint8)((s * 36 + (al - s) * 160) / 255)); else o[x] = PixelARGB((uint8)al, (uint8)jmin(al, jmax(s * 243 / 255, a * 150 / 255)), (uint8)jmin(al, jmax(s * 251 / 255, a * 214 / 255)), (uint8)al);
  } }
}
void Screen::scope(Graphics &g) {
  const auto &v = pr.engine.view; const auto all = Rectangle<float>(0, 0, (float)W, (float)H); auto low = all.reduced(8).removeFromBottom(LOW); auto r = all.reduced(8); r.removeFromTop(TOP - 6), r.removeFromBottom(LOW + 8); const float s = std::floor(jmin(r.getWidth(), r.getHeight())); const auto sq = r.withSizeKeepingCentre(s, s);
  grid(g, sq, 10, 10), grid(g, low, 10, 4);
  const auto big = sq.expanded(4); beam((big * ZOOM).toNearestInt()); g.drawImage(tube, big);
  const double a = v.hz[0] > 0 ? v.hz[0] : lj::noteHz(pr.get("afreq")), b = v.hz[1] > 0 ? v.hz[1] : lj::noteHz(pr.get("bfreq")); const int rt = lj::ratioAt((double)pr.get("afreq") - pr.get("bfreq"));
  const auto top = all.reduced(10, 5).removeFromTop(18); g.setFont(digits(12.5f)); g.setColour(CA), g.drawText("A " + String(a, 2) + " Hz", top, Justification::centredLeft, false); g.setColour(CB), g.drawText("B " + String(b, 2) + " Hz", top, Justification::centredRight, false);
  g.setColour(INK), g.setFont(digits(rt >= 0 ? 15.f : 12.5f)), g.drawText(rt >= 0 ? String(lj::RATIO[rt].p) + " : " + String(lj::RATIO[rt].q) : String(a / b, 4), top, Justification::centred, false);
  const double fs = (pr.getSampleRate() > 0 ? pr.getSampleRate() : 48000) * v.mul, slow = jmax(12.0, rt >= 0 ? b / lj::RATIO[rt].q : jmin(a, b)); const int end = v.at, len = jlimit(64, N / 2, (int)(fs / slow * 2));
  g.setFont(font(11.5f)), g.setColour(DIM), g.drawText("A across", Rectangle<float>(9, sq.getBottom() - 28, 70, 14), Justification::left, false), g.drawText("B up", Rectangle<float>(9, sq.getBottom() - 14, 70, 14), Justification::left, false);
  const Rectangle<float> ri(sq.getRight() + 4, sq.getBottom() - 28, (float)W - sq.getRight() - 12, 14); g.drawText("per part", ri, Justification::centredRight, false), g.setFont(digits(10.5f)), g.drawText(String(len / fs * 100, 2) + " ms", ri.translated(0, 14), Justification::centredRight, false);
  if (!v.sounding) return;
  auto get = [&](const std::vector<float> &q, int i) { return q[(size_t)(((end - N + i) % N + N) % N)]; };
  int at = N - len - 2; for (int i = 0, m = jmin(N - len - 4, (int)(fs / slow) + 2); i < m; i++, at--) if (get(v.b, at) <= 0 && get(v.b, at + 1) > 0) break; // it starts where B goes up through zero, so that it stands
  at = jmax(0, at); const float lit = 0.35f + 0.65f * jlimit(0.f, 1.f, std::sqrt(v.lamp));
  for (int w = 0; w < 2; w++) {
    Path q; const auto &z = w ? v.b : v.a; const int px = (int)low.getWidth() * 2;
    for (int x = 0; x <= px; x++) { const double f = (double)x * len / px; const int i = at + (int)f; const float u = (float)(f - (int)f), y = get(z, jmin(N - 1, i)) * (1 - u) + get(z, jmin(N - 1, i + 1)) * u; const Point<float> pt(low.getX() + (float)x * 0.5f, low.getCentreY() - jlimit(-1.1f, 1.1f, y) * low.getHeight() * 0.43f); if (x) q.lineTo(pt); else q.startNewSubPath(pt); }
    g.setColour((w ? CB : CA).withAlpha(lit)), g.strokePath(q, PathStrokeType(w ? 1.6f : 1.2f));
  }
}

// ---- HOME
void Screen::home(Graphics &g) {
  const auto &v = pr.engine.view; const lj::Patch P = pr.patchNow(); constexpr int M = 1024; const bool on = v.sounding; const float TW = MathConstants<float>::twoPi;
  double hz[2] = {on ? (double)v.hz[0] : lj::noteHz(P.freq[0]), on ? (double)v.hz[1] : lj::noteHz(P.freq[1])}; hz[0] = jmax(0.01, hz[0]), hz[1] = jmax(0.01, hz[1]);
  lj::Osc k = v.osc; lj::Kind kind = v.kind; if (!on) k = lj::Osc(), lj::oscPins(P, k, kind, hz[0], hz[1], nullptr, nullptr, 1.f);
  // how many turns of A and of B make the picture: the ratio if it is true, else as near as it gets with few
  int p = 0, q = 0; const int rt = lj::ratioAt((double)P.freq[0] - P.freq[1]); const double rel = hz[0] / hz[1]; bool exact = rt >= 0 && std::abs(12 * std::log2(rel / lj::RATIO[rt].p * lj::RATIO[rt].q)) < 0.05;
  if (exact) p = lj::RATIO[rt].p, q = lj::RATIO[rt].q;
  else if (rel > 28) p = 14; else if (rel < 1.0 / 28) q = 2;
  else { double best = 1e9; for (int i = 1; i <= 9; i++) { const int n = roundToInt(rel * i); if (n < 1 || n > 28) continue; const double e = std::abs(rel - (double)n / i) / rel; if (e < best * 0.88) best = e, p = n, q = i; } if (!q) p = 0, q = 9; if (p) drift += (rel * q - p) * hz[1] / q / 30, drift -= std::floor(drift); }
  float a[M], b[M]; { lj::Duo d; d.p[0] = d.was[0] = p ? (exact ? 0 : drift) : v.ph[0], d.p[1] = d.was[1] = q ? 0 : v.ph[1]; k.inc[0] = (double)p / M, k.inc[1] = (double)q / M; const float bk = lj::backCoeff(q ? hz[1] * M / q : hz[0] * M / jmax(1, p)); lj::duoRun(d, k, k, kind, bk, M, a, b), lj::duoRun(d, k, k, kind, bk, M, a, b); }
  const double now = Time::getMillisecondCounterHiRes() * 0.0002;
  // a source out of a circle or from the row under it, into a socket: thick is much, a ring at its end turns it over
  auto route = [&](Point<float> f, Point<float> t, float bend, float much, bool neg, Colour c, bool up) { Path z; z.startNewSubPath(f), z.quadraticTo(bend, up ? t.y + 6 : f.y, t.x, t.y); g.setColour(c.withAlpha(0.18f)), g.strokePath(z, PathStrokeType(3.f + much * 0.06f)); g.setColour(c), g.strokePath(z, PathStrokeType(1.1f + much * 0.018f)); const auto e = Rectangle<float>(5.f + much * 0.025f, 5.f + much * 0.025f).withCentre(t); if (neg) g.setColour(GLASS), g.fillEllipse(e.expanded(1)), g.setColour(c), g.drawEllipse(e, 1.6f); else g.fillEllipse(e); };
  auto circle = [&](Point<float> c, float R, const float *w, int cyc, double still, Colour col) {
    for (int i = 0; i < 24; i++) { const float t = TW * (float)i / 24; g.setColour(i % 6 ? GRID2 : DIM), g.drawLine({c.getPointOnCircumference(R * 1.42f, t), c.getPointOnCircumference(R * 1.42f + (i % 6 ? 3.f : 7.f), t)}, 1.f); }
    g.setColour(GRID2), g.drawEllipse(Rectangle<float>(R * 2, R * 2).withCentre(c), 1.f);
    auto at = [&](double ph, float s) { const float d = R * (1 + 0.4f * jlimit(-1.1f, 1.1f, s)), t = TW * (float)ph; return Point<float>(c.x + std::cos(t) * d, c.y - std::sin(t) * d); };
    if (cyc) { const int turns = jmin(5, cyc), n = M * turns / cyc; Path z; for (int i = 0; i <= n; i++) { const auto o = at((double)i * cyc / M, w[i % M]); if (i) z.lineTo(o); else z.startNewSubPath(o); } g.setColour(col.withAlpha(0.15f)), g.strokePath(z, PathStrokeType(5.f)), g.setColour(col.withAlpha(turns > 3 ? 0.75f : 1.f)), g.strokePath(z, PathStrokeType(1.6f)); }
    const int i = (int)((now - std::floor(now)) * M) % M; const auto o = at(cyc ? (double)i * cyc / M : still, w[i]); g.setColour(INK), g.drawLine({c, o}, 1.4f), g.fillEllipse(Rectangle<float>(7, 7).withCentre(o)), g.fillEllipse(Rectangle<float>(4, 4).withCentre(c));
  };
  const Point<float> ca(66, 88), cb((float)W - 66, 88); const float mid = (float)W / 2; circle(ca, 36, a, p, v.ph[0], CA), circle(cb, 36, b, q, v.ph[1], CB);
  g.setFont(font(19, true)), g.setColour(CA), g.drawText("A", 9, 5, 20, 20, Justification::left, false), g.setColour(CB), g.drawText("B", W - 29, 5, 20, 20, Justification::right, false);
  g.setColour(INK); if (exact) g.setFont(digits(23)), g.drawText(String(p) + " : " + String(q), Rectangle<float>(mid - 70, 6, 140, 26), Justification::centred, false); else g.setFont(digits(14)), g.drawText(String(rel, 4), Rectangle<float>(mid - 70, 8, 140, 22), Justification::centred, false);
  // the slow sources in use, in a row; a bar over a name: what moves it
  int used[lj::ROWS], n = 0; float sx[lj::ROWS] = {}; bool gate = false; for (int r = lj::R_FN1; r < lj::ROWS; r++) { bool in = false; for (int c = 0; c < lj::COLS; c++) in |= P.pin[r][c] != 0; if (in) used[n++] = r; gate |= P.pin[r][lj::C_GT] != 0; }
  const float rowY = 186, gap = jmin(54.f, 330.f / (float)jmax(1, n)); for (int i = 0; i < n; i++) sx[used[i]] = mid - 14 + ((float)i - (float)(n - 1) / 2) * gap;
  static const char *IN[3] = {"FM", "AM", "TIMBRE"}; const float IY[3] = {62, 92, 122}; g.setFont(font(13.5f, true));
  for (int c = 0; c < 6; c++) {
    const bool left = c < 3; int j = 0; float most = 0; Colour lc = DIM.withAlpha(0.7f); const float edge = left ? mid - 34 : mid + 34;
    for (int r = lj::ROWS - 1; r >= 0; r--) {
      const int d = P.pin[r][c]; if (!d) continue; const bool cross = r < 2 && left == (r == lj::R_B); const float amt = r < 2 ? P.amt[r] : 0, much = cross ? (float)std::abs(d) * amt / 100 : r < 2 ? (float)std::abs(d) / 2 : (float)std::abs(d); const Colour col = cross && amt <= 0 ? Colour(GRID2) : rowColour(r); const Point<float> t(edge + (left ? 1.f : -1.f) * (float)j++ * 9, IY[c % 3]);
      if (r < 2) { const auto o = (r == 0 ? ca : cb).translated(r == 0 ? 42.f : -42.f, -38.f); route(o, t, cross ? (o.x + t.x) / 2 : r == 0 ? mid - 12 : mid + 12, much, d < 0, col, false); } else route({sx[r], rowY - 9}, t, t.x, much, d < 0, col, true);
      if (much > most) most = much, lc = col;
    }
    g.setColour(lc), g.drawText(IN[c % 3], Rectangle<float>(left ? mid - 86 : mid + 40, IY[c % 3] - 8, 46, 16), left ? Justification::centredRight : Justification::centredLeft, false);
  }
  static const int PART[lj::COLS] = {-1, -1, -1, -1, -1, -1, -1, lj::R_FN1, lj::R_FN1, lj::R_FN2, lj::R_FN2, lj::R_FLUX, lj::R_STEP, lj::R_BELL, -1, -1, -1, -1, -1, lj::R_FN1, lj::R_FN2, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1};
  for (int i = 0; i < n; i++) {
    const int r = used[i]; const Rectangle<float> t(sx[r] - 26, rowY - 8, 52, 16); g.setColour(rowColour(r)), g.drawText(lj::ROW_S[r], t, Justification::centred, false); int much = 0, by = 0; for (int c = lj::C_R1; c <= lj::C_V2; c++) if (PART[c] == r) for (int s = lj::R_FN1; s < lj::ROWS; s++) if (std::abs(P.pin[s][c]) > much) much = std::abs(P.pin[s][c]), by = s;
    if (much) g.setColour(rowColour(by)), g.fillRect(t.withHeight(1.6f).reduced(10, 0)); const float lv = v.src[r]; g.setColour(rowColour(r).withAlpha(0.8f)), g.fillRect(Rectangle<float>(sx[r] - 12, rowY + 9, 24 * jlimit(0.f, 1.f, std::abs(lv)), 1.6f)); // and how much it gives now
  }
  if (gate) { int j = 0; Colour gc = DIM; for (int r = lj::ROWS - 1; r >= lj::R_FN1; r--) if (const int d = P.pin[r][lj::C_GT]) { gc = rowColour(r); const float y = rowY + 21 - (float)jmin(j++, 2) * 3; g.setColour(gc); const Line<float> l(sx[r], y, (float)W - 46, y); if (d > 0) g.drawLine(l, 1.f + (float)d * 0.012f); else { const float ds[2] = {4, 4}; g.drawDashedLine(l, ds, 2, 1.4f); } g.drawLine(sx[r], rowY + 12, sx[r], y, 1.2f); }
    g.setColour(gc), g.drawLine((float)W - 46, rowY + 12, (float)W - 46, rowY + 22, 1.4f), g.drawText("GATE", Rectangle<float>((float)W - 42, rowY + 7, 36, 16), Justification::left, false); }
  // the ruler
  const float base = (float)H - 26, top = rowY + 34, x0 = 12, x1 = (float)W - 12; auto fx = [&](double f) { return x0 + (x1 - x0) * (float)(std::log2(f / 25) / std::log2(20000.0 / 25)); };
  for (int dec : {10, 100, 1000, 10000}) for (int i = 1; i < 10; i++) { const int f = dec * i; if (f < 30 || f > 20000) continue; const float x = fx(f); const bool major = i == 1; if (major) g.setColour(GRID), g.fillRect(x, top, 1.f, base - top); g.setColour(major ? INK : DIM), g.fillRect(x, base + 1, 1.f, major ? 7.f : i == 5 ? 5.f : 3.f); if (major) g.setFont(digits(10.5f)), g.setColour(DIM), g.drawText(f == 100 ? "100" : f == 1000 ? "1k" : "10k", Rectangle<float>(x - 20, base + 8, 40, 13), Justification::centred, false); }
  g.setColour(DIM), g.fillRect(x0, base, x1 - x0, 1.f);
  std::complex<float> z[M]; for (int i = 0; i < M; i++) { int j = 0; for (int s = 0; s < 10; s++) j |= (i >> s & 1) << (9 - s); z[j] = b[i]; }
  for (int len = 2; len <= M; len *= 2) for (int s = 0; s < len / 2; s++) { const auto w = std::polar(1.f, -TW * (float)s / (float)len); for (int i = s; i < M; i += len) { const auto t = z[i + len / 2] * w; z[i + len / 2] = z[i] - t, z[i] += t; } }
  g.setColour(on ? INK : DIM); const double f0 = q ? hz[1] / q : hz[0] / p; for (int i = 1; i < M / 2; i++) { const double f = f0 * i; if (f < 26 || f > 19900) continue; const float db = 20 * std::log10(std::abs(z[i]) * 2 / M + 1e-9f), hgt = jlimit(0.f, 1.f, (db + 60) / 60) * (base - top - 8); if (hgt > 0) g.fillRect(fx(f) - 0.6f, base - hgt, 1.3f, hgt); }
  for (int i = 0; i < 2; i++) { g.setColour(i ? CB : CA); Path t; if (hz[i] < 26) { const float y = base - 18 - (float)i * 16; t.addTriangle(x0 - 6, y, x0 + 4, y - 6, x0 + 4, y + 6); } else { const float x = jmin(x1, fx(hz[i])); g.fillRect(x - 0.6f, top - 2, 1.2f, base - top + 6); t.addTriangle(x - 5, top - 8, x + 5, top - 8, x, top + 1); } g.fillPath(t); g.setFont(digits(10.5f)), g.drawText(String(hz[i], hz[i] < 1000 ? 1 : 0) + " Hz", Rectangle<float>(i ? (float)W - 116 : 16, 150, 100, 13), Justification::centred, false); }
}
} // namespace ui
