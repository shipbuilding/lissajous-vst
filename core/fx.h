// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 oasi instruments
// One effect of thirteen, stereo, in floating point. The engine has three in a row. Four knobs 0..100, and MIX; SHIMMER has AMOUNT as well
#pragma once
#include "dsp.h"
#include <cstdio>
#include <vector>
namespace lj {
enum { X_CHORUS, X_FLANGER, X_PHASER, X_PAN, X_DRIVE, X_CRUSH, X_FILTER, X_EQ, X_COMP, X_DELAY, X_TAPE, X_REVERB, X_SHIMMER, X_COUNT };
constexpr const char *FX_S[X_COUNT] = {"CHORUS", "FLANGER", "PHASER", "PAN", "DRIVE", "CRUSH", "FILTER", "EQ", "COMP", "DELAY", "TAPE", "REVERB", "SHIMMER"};
constexpr const char *FX_K[X_COUNT][4] = {{"RATE", "DEPTH", "WIDTH", "TONE"}, {"RATE", "DEPTH", "FEEDBACK", "WIDTH"}, {"RATE", "DEPTH", "FEEDBACK", "WIDTH"}, {"TIME", "SHAPE", "WIDTH", ""},
  {"GAIN", "BIAS", "TONE", "LEVEL"}, {"BITS", "RATE", "SMOOTH", ""}, {"CUTOFF", "RESO", "SHAPE", ""}, {"LOW", "MID", "HIGH", "MID FREQ"}, {"AMOUNT", "ATTACK", "RELEASE", "MAKEUP"},
  {"TIME", "FEEDBACK", "TONE", "PING PONG"}, {"TIME", "FEEDBACK", "TONE", "WOW"}, {"DECAY", "TONE", "PREDELAY", "SIZE"}, {"DECAY", "TONE", "PITCH", "SIZE"}};
constexpr int FXK = 6; // the knobs an effect has: four, MIX, and one more that only SHIMMER uses (AMOUNT)
constexpr float FX_DEF[X_COUNT][FXK] = {{25, 45, 80, 80, 50}, {15, 60, 70, 60, 50}, {25, 70, 60, 60, 50}, {55, 0, 80, 0, 100}, {35, 50, 70, 50, 100}, {50, 30, 0, 0, 100}, {60, 30, 0, 0, 100}, {50, 50, 50, 50, 100}, {40, 30, 40, 50, 100},
  {62, 40, 65, 100, 30}, {62, 45, 50, 30, 30}, {50, 60, 15, 60, 30}, {60, 65, 66.6667f, 70, 35, 45}};
constexpr int TIMES = 12; // beats
constexpr double TIME_BEATS[TIMES] = {0.125, 1 / 6.0, 0.25, 1 / 3.0, 0.375, 0.5, 2 / 3.0, 0.75, 1, 4 / 3.0, 1.5, 2};
constexpr const char *TIME_S[TIMES] = {"1/32", "1/16T", "1/16", "1/8T", "1/16.", "1/8", "1/4T", "1/8.", "1/4", "1/2T", "1/4.", "1/2"};
constexpr double PAN_BEATS[9] = {8, 4, 2, 1.5, 1, 0.75, 0.5, 1 / 3.0, 0.25};
constexpr const char *PAN_S[9] = {"2 BAR", "1 BAR", "1/2", "1/4.", "1/4", "1/8.", "1/8", "1/8T", "1/16"};
struct FxSet { int on = 0, type = X_CHORUS; float k[FXK] = {25, 45, 80, 80, 50}; };

namespace fxm { // what a knob stands for
static inline int step(float k, int n) { return clampv((int)(k * (float)n / 100.001f), 0, n - 1); }
static inline double rate(double k) { return 0.03 * std::pow(200.0, k / 100); }         // 0.03 .. 6 Hz
static inline double cut(double k) { return 20.0 * std::pow(1000.0, k / 100); }          // 20 Hz .. 20 kHz
static inline double tone(double k) { return 300.0 * std::pow(66.7, k / 100); }          // 300 Hz .. 20 kHz
static inline double decay(double k) { return 0.25 * std::pow(100.0, k / 100); }         // 0.25 .. 25 s
static inline double bits(double k) { return 16.0 - k * 0.14; }
static inline double hold(double k) { return 44100.0 * std::pow(2.0, -k * 0.055); }
static inline double attack(double k) { return 0.0001 * std::pow(1000.0, k / 100); }
static inline double release(double k) { return 0.02 * std::pow(60.0, k / 100); }
static inline double midF(double k) { return 200.0 * std::pow(40.0, k / 100); }
static inline int semis(double k) { return (int)std::lround(k * 0.36 - 12); }            // -12 .. +24
static inline double eqDb(double k) { return (k - 50) * 0.36; }
}
static inline void fxText(int type, int k, float v, char *o, size_t n) {
  auto hz = [&](double h) { if (h < 10) std::snprintf(o, n, "%.2f Hz", h); else if (h < 1000) std::snprintf(o, n, "%.0f Hz", h); else std::snprintf(o, n, "%.2f kHz", h / 1000); };
  auto s = [&](double t) { if (t < 0.01) std::snprintf(o, n, "%.1f ms", t * 1000); else if (t < 1) std::snprintf(o, n, "%.0f ms", t * 1000); else std::snprintf(o, n, "%.2f s", t); };
  auto pc = [&](double p) { std::snprintf(o, n, "%.0f %%", p); };
  if (k >= 4) return pc(v);
  switch (type) {
    case X_CHORUS: case X_FLANGER: case X_PHASER: if (k == 0) return hz(fxm::rate(v)); if (type == X_CHORUS && k == 3) return hz(fxm::tone(v)); if (type != X_CHORUS && k == 2) return pc((v - 50) * 1.9); break;
    case X_PAN: if (k == 0) { std::snprintf(o, n, "%s", PAN_S[fxm::step(v, 9)]); return; } break;
    case X_DRIVE: if (k == 0) { std::snprintf(o, n, "+%.1f dB", v * 0.42); return; } if (k == 1) return pc((v - 50) * 2); if (k == 2) return hz(fxm::tone(v)); std::snprintf(o, n, "%+.1f dB", (v - 50) * 0.36); return;
    case X_CRUSH: if (k == 0) { std::snprintf(o, n, "%.1f bit", fxm::bits(v)); return; } if (k == 1) return hz(fxm::hold(v)); break;
    case X_FILTER: if (k == 0) return hz(fxm::cut(v)); if (k == 2) { std::snprintf(o, n, "%s", v < 2 ? "LP" : v < 48 ? "LP-BP" : v <= 52 ? "BP" : v < 98 ? "BP-HP" : "HP"); return; } break;
    case X_EQ: if (k == 3) return hz(fxm::midF(v)); std::snprintf(o, n, "%+.1f dB", fxm::eqDb(v)); return;
    case X_COMP: if (k == 0) { std::snprintf(o, n, "-%.1f dB", v * 0.4); return; } if (k == 1) return s(fxm::attack(v)); if (k == 2) return s(fxm::release(v)); break;
    case X_DELAY: case X_TAPE: if (k == 0) { std::snprintf(o, n, "%s", TIME_S[fxm::step(v, TIMES)]); return; } if (k == 2) return hz(fxm::tone(v)); break;
    default: if (k == 0) return s(fxm::decay(v)); if (k == 1) return hz(fxm::tone(v)); if (type == X_REVERB && k == 2) return s(v * 0.0025); if (k == 2) { std::snprintf(o, n, fxm::semis(v) ? "%+d" : "%d", fxm::semis(v)); return; } break;
  }
  pc(v);
}

class Fx {
 public:
  void prepare(double rate) {
    fs = rate, size = 1; while (size < (size_t)(3.05 * fs) + 64) size *= 2;
    pool.assign(size * 2, 0.f), type = -1, gate = 0, wet = 0, t48 = fs / 48000.0;
    const int N = 128; const double c = 0.5 * 23000.0 / 48000.0 * 0.5; double sum = 0; up.assign((size_t)N + 1, 0.f); // 4 times up: 20 kHz passes, 28 kHz is gone
    for (int i = 0; i <= N; i++) { const double x = i - N / 2, w = 0.35875 + 0.48829 * std::cos(2 * kPi * x / N) + 0.14128 * std::cos(4 * kPi * x / N) + 0.01168 * std::cos(6 * kPi * x / N), h = (x == 0 ? 2 * c : std::sin(2 * kPi * c * x) / (kPi * x)) * w; up[(size_t)i] = (float)h, sum += h; }
    for (float &h : up) h *= (float)(4 / sum);
    dn[0].make(4), dn[1].make(4), clear();
  }
  double latency(const FxSet &s) const { return s.on && s.type == X_DRIVE ? 16 + dn[0].latency() : 0; }
  float seen() const { return level; } // COMP: how much it takes off, 0..1

  void run(float *l, float *r, int n, const FxSet &s, const float *mod, double bpm, double beat, bool locked) {
    const int want = s.on ? s.type : -1;
    if (type < 0 && want < 0) return;
    if (want != type && gate <= 0) { type = want, clear(); if (type < 0) return; for (int i = 0; i < FXK; i++) k[i] = goal(s, i, mod); }
    const float g0 = gate; gate = want == type ? std::min(1.f, gate + (float)n / (float)(0.008 * fs)) : std::max(0.f, gate - (float)n / (float)(0.008 * fs));
    if (want == type) { const float a = 1.f - std::exp(-(float)n / (float)(0.012 * fs)); for (int i = 0; i < FXK; i++) k[i] += (goal(s, i, mod) - k[i]) * a; if (first) for (int i = 0; i < FXK; i++) k[i] = goal(s, i, mod); }
    const float m = k[4] / 100.f, w1 = std::min(1.f, 2 * m), d1 = std::min(1.f, 2 - 2 * m); const bool eq = type >= X_PAN && type <= X_COMP; const float W1 = eq ? m : w1, D1 = eq ? 1 - m : d1;
    if (first) wet = W1, dry = D1;
    float a[128], b[128]; std::copy_n(l, n, a), std::copy_n(r, n, b);
    beats = bpm / 60.0 / fs; if (locked) place = beat;
    if (type == X_DRIVE) { drive(l, r, n, g0, W1); wet = W1, dry = D1, first = false; return; }
    switch (type) {
      case X_CHORUS: chorus(a, b, n); break; case X_FLANGER: flanger(a, b, n); break; case X_PHASER: phaser(a, b, n); break; case X_PAN: pan(a, b, n); break;
      case X_CRUSH: crush(a, b, n); break; case X_FILTER: filter(a, b, n); break; case X_EQ: eq3(a, b, n); break; case X_COMP: comp(a, b, n); break;
      case X_DELAY: case X_TAPE: delay(a, b, n); break; default: reverb(a, b, n); break;
    }
    const float dw = (W1 - wet) / (float)n, dd = (D1 - dry) / (float)n, dg = (gate - g0) / (float)n; float g = g0;
    for (int i = 0; i < n; i++) { wet += dw, dry += dd, g += dg; const float x = 1 + (dry - 1) * g, y = wet * g; l[i] = l[i] * x + a[i] * y, r[i] = r[i] * x + b[i] * y; }
    place += beats * n, first = false;
  }

 private:
  static float goal(const FxSet &s, int i, const float *mod) { return clampv(s.k[i] + (i == 0 ? mod[0] : i == 1 ? mod[1] : i == 4 ? mod[2] : 0.f) * 100.f, 0.f, 100.f); }
  double fs = 48000, t48 = 1, place = 0, beats = 0; size_t size = 0; std::vector<float> pool, up; int type = -1; float gate = 0, wet = 0, dry = 1, k[FXK] = {}, level = 0; bool first = true; uint32_t w = 0;
  double ph = 0, ph2 = 0, len = 0, len2 = 0, cross = 1, hp = 0; float z[2][16] = {}, fb[2] = {}; Down dn[2]; float hist[2][64] = {}; int hi = 0; uint32_t noise = 1;
  struct Line { float *b = nullptr; uint32_t mask = 0; float at(uint32_t w, double d) const { // d samples back, d >= 2; four points
      const auto i = (uint32_t)d; const float f = (float)(d - i), y0 = b[(w - i + 1) & mask], y1 = b[(w - i) & mask], y2 = b[(w - i - 1) & mask], y3 = b[(w - i - 2) & mask], c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2 * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2); return ((c3 * f + c2) * f + c1) * f + y1; }
    float &operator[](uint32_t i) const { return b[i & mask]; } };
  Line ln[2], tank[8], dif[8], pre[2], oct; double turn[2] = {}, base[2] = {3, 3}; double tl[8] = {}; float lp[8] = {}, lo[8] = {};
  static float flat(float x) { return std::abs(x) < 1e-18f ? 0.f : x; }
  float onePole(double hz) const { return (float)(1 - std::exp(-2 * kPi * std::min(hz, fs * 0.45) / fs)); }

  void clear() {
    std::fill(pool.begin(), pool.end(), 0.f); for (auto &c : z) std::fill_n(c, 16, 0.f); for (auto &c : hist) std::fill_n(c, 64, 0.f);
    std::fill_n(lp, 8, 0.f), std::fill_n(lo, 8, 0.f), fb[0] = fb[1] = 0, w = 0, ph = ph2 = 0, len = len2 = 0, cross = 1, first = true, level = 0, hi = 0, dn[0].clear(), dn[1].clear();
    if (type != X_REVERB && type != X_SHIMMER) { for (int i = 0; i < 2; i++) ln[i] = {pool.data() + size * (size_t)i, (uint32_t)size - 1}; return; }
    size_t at = 0; auto take = [&](double sec) { size_t n = 1; while (n < (size_t)(sec * fs) + 16) n *= 2; Line q{pool.data() + at, (uint32_t)n - 1}; at += n; return q; };
    for (auto &t : tank) t = take(0.105);
    for (auto &t : dif) t = take(0.0145);
    pre[0] = take(0.26), pre[1] = take(0.26), oct = take(0.2), turn[0] = turn[1] = 0, base[0] = base[1] = 3;
  }

  void chorus(float *a, float *b, int n) { // three moving copies a side
    const double inc = fxm::rate(k[0]) / fs, dep = k[1] * 0.00004 * fs, base = 0.0085 * fs; const float wd = k[2] / 100, tn = onePole(fxm::tone(k[3]));
    for (int i = 0; i < n; i++, w++) {
      ln[0][w] = a[i], ln[1][w] = b[i], ph += inc; if (ph >= 1) ph -= 1; float o[2] = {0, 0};
      for (int s = 0; s < 2; s++) for (int v = 0; v < 3; v++) o[s] += ln[s].at(w, base * (1 + 0.31 * v) + dep * (1.05 + sin1f((float)(ph + v / 3.0 + s * 0.25 * wd))));
      const float mid = (o[0] + o[1]) * 0.5f; for (int s = 0; s < 2; s++) { const float x = (mid + (o[s] - mid) * wd) * 0.58f; z[s][0] = flat(z[s][0] + (x - z[s][0]) * tn); (s ? b : a)[i] = z[s][0]; }
    }
  }
  void flanger(float *a, float *b, int n) {
    const double inc = fxm::rate(k[0]) / fs, lo = 0.0003 * fs + 2, sw = k[1] * 0.00005 * fs; const float f = (k[2] - 50) * 0.019f, wd = k[3] * 0.0025f;
    for (int i = 0; i < n; i++, w++) { ph += inc; if (ph >= 1) ph -= 1; for (int s = 0; s < 2; s++) { float &x = (s ? b : a)[i]; const double u = 0.5 + 0.5 * sin1f((float)(ph + s * wd)); const float y = w ? ln[s].at(w - 1, lo + sw * u * u) : 0.f; ln[s][w] = flat(x + std::tanh(y * f)); x = y; } }
  }
  void phaser(float *a, float *b, int n) { // six turns of phase
    const double inc = fxm::rate(k[0]) * n / fs; ph += inc; ph -= std::floor(ph); const float f = (k[2] - 50) * 0.018f;
    for (int s = 0; s < 2; s++) {
      const double c = std::min(900.0 * std::exp2(sin1(ph + s * k[3] * 0.0025) * k[1] * 0.024), fs * 0.45), g = std::tan(kPi * c / fs); const float to = (float)(g / (1 + g)); float *x = s ? b : a, &G = z[s][8]; if (first) G = to; const float d = (to - G) / (float)n;
      for (int i = 0; i < n; i++) { G += d; float y = x[i] + fb[s] * f; for (int q = 0; q < 6; q++) { const float v = (y - z[s][q]) * G, l = v + z[s][q]; z[s][q] = flat(l + v), y = 2 * l - y; } fb[s] = std::tanh(y), x[i] = y; }
    }
  }
  void pan(float *a, float *b, int n) {
    const double inc = beats / PAN_BEATS[fxm::step(k[0], 9)]; double p = place / PAN_BEATS[fxm::step(k[0], 9)]; const float sh = 1 + k[1] * k[1] * 0.004f, wd = k[2] / 100; const float sl = onePole(180);
    for (int i = 0; i < n; i++, p += inc) { const float s = sin1f((float)(p - std::floor(p))), to = std::tanh(s * sh) / std::tanh(sh) * wd; if (first && !i) z[0][0] = to; z[0][0] += (to - z[0][0]) * sl; const float u = (z[0][0] + 1) * 0.125f, gl = sin1f(0.25f + u) * 1.41421356f, gr = sin1f(u) * 1.41421356f; a[i] *= gl, b[i] *= gr; }
  }
  void drive(float *l, float *r, int n, float g0, float W1) { // a curve that leans, at 4 times the rate; dry and wet go the same way, so they stay in step
    const float G = std::pow(10.f, k[0] * 0.021f), bi = (k[1] - 50) * 0.012f, tn = (float)(1 - std::exp(-2 * kPi * fxm::tone(k[2]) / (fs * 4))), lv = std::pow(10.f, (k[3] - 50) * 0.018f) / std::pow(G, 0.55f), off = std::tanh(bi); if (first) z[0][2] = G, z[0][3] = lv, z[0][4] = bi, z[0][5] = off;
    float x[512]; const float dG = (G - z[0][2]) / (float)(n * 4), dL = (lv - z[0][3]) / (float)(n * 4), dB = (bi - z[0][4]) / (float)(n * 4), dO = (off - z[0][5]) / (float)(n * 4), m0 = wet * g0, m1 = W1 * gate; const int h0 = hi;
    for (int s = 0; s < 2; s++) {
      float *io = s ? r : l; hi = h0; float g = z[0][2], v = z[0][3], bb = z[0][4], oo = z[0][5];
      for (int i = 0; i < n; i++) { hi = (hi + 1) & 63, hist[s][hi] = io[i]; for (int p = 0; p < 4; p++) { float y = 0; for (int t = 0; t * 4 + p <= 128; t++) y += up[(size_t)(t * 4 + p)] * hist[s][(hi - t) & 63]; x[i * 4 + p] = y; } }
      for (int i = 0; i < n * 4; i++) { g += dG, v += dL, bb += dB, oo += dO; const float m = m0 + (m1 - m0) * (float)i / (float)(n * 4), y = std::tanh(x[i] * g + bb) - oo; z[s][0] = flat(z[s][0] + (y - z[s][0]) * tn); x[i] += (z[s][0] * v - x[i]) * m; }
      dn[s].run(x, n), std::copy_n(x, n, io);
    }
    z[0][2] = G, z[0][3] = lv, z[0][4] = bi, z[0][5] = off;
  }
  void crush(float *a, float *b, int n) {
    const float q = (float)std::exp2(fxm::bits(k[0]) - 1); const double inc = std::min(1.0, fxm::hold(k[1]) / fs); const float sm = onePole(std::exp2(-k[2] * 0.05) * 22000);
    for (int i = 0; i < n; i++) { ph += inc; const bool t = ph >= 1 || inc >= 1; if (ph >= 1) ph -= 1; for (int s = 0; s < 2; s++) { float &x = (s ? b : a)[i]; if (t) z[s][0] = std::round(x * q) / q; for (int j = 1; j < 3; j++) z[s][j] = flat(z[s][j] + (z[s][j - 1] - z[s][j]) * (k[2] < 0.5f ? 1.f : sm)); x = z[s][2]; } }
  }
  static void svf(float &x, float *s, float g, float r, float &bp, float &hp) { hp = (x - (r + g) * s[0] - s[1]) / (1 + g * (r + g)); const float v = g * hp; bp = v + s[0]; s[0] = flat(bp + v); const float u = g * bp; x = u + s[1]; s[1] = flat(x + u); }
  void filter(float *a, float *b, int n) {
    const float g = (float)std::tan(kPi * std::min(fxm::cut(k[0]), fs * 0.46) / fs), r = 1.41421356f * std::pow(0.03f, k[1] / 100); if (first) z[0][8] = g; const float d = (g - z[0][8]) / (float)n, sh = k[2] / 50;
    for (int s = 0; s < 2; s++) { float *x = s ? b : a, G = z[0][8]; for (int i = 0; i < n; i++) { G += d; float lowp = x[i], bp, hi2; svf(lowp, z[s], G, r, bp, hi2); bp *= std::sqrt(r); x[i] = sh < 1 ? lowp + (bp - lowp) * sh : bp + (hi2 - bp) * (sh - 1); } }
    z[0][8] = g;
  }
  void eq3(float *a, float *b, int n) { // two shelves and a bell, Zavalishin's
    const double A[3] = {std::pow(10, fxm::eqDb(k[0]) / 40), std::pow(10, fxm::eqDb(k[1]) / 40), std::pow(10, fxm::eqDb(k[2]) / 40)};
    const float gl = (float)(std::tan(kPi * 120 / fs) / std::sqrt(A[0])), gm = (float)std::tan(kPi * std::min(fxm::midF(k[3]), fs * 0.45) / fs), gh = (float)(std::tan(kPi * std::min(6000.0, fs * 0.45) / fs) * std::sqrt(A[2])), R = 1.41421356f, rm = (float)(1.1 / A[1]);
    const float A0 = (float)A[0], A1 = (float)A[1], A2 = (float)A[2];
    for (int s = 0; s < 2; s++) { float *p = s ? b : a; for (int i = 0; i < n; i++) { float x = p[i], y = x, bp, h; svf(y, z[s], gl, R, bp, h); x += R * (A0 - 1) * bp + (A0 * A0 - 1) * y; y = x; svf(y, z[s] + 2, gm, rm, bp, h); x += rm * (A1 * A1 - 1) * bp; y = x; svf(y, z[s] + 4, gh, R, bp, h); p[i] = A2 * A2 * h + R * A2 * bp + y; } }
  }
  void comp(float *a, float *b, int n) {
    const float th = -k[0] * 0.4f, at = (float)(1 - std::exp(-1 / (fxm::attack(k[1]) * fs))), re = (float)(1 - std::exp(-1 / (fxm::release(k[2]) * fs))), mk = -th * 0.55f * k[3] / 100;
    for (int i = 0; i < n; i++) { const float p = std::max(std::abs(a[i]), std::abs(b[i])), db = 20 * std::log10(p + 1e-6f), o = db - th; float red = o <= -3 ? 0 : o >= 3 ? o * 0.75f : (o + 3) * (o + 3) / 12 * 0.75f; z[0][0] += (red - z[0][0]) * (red > z[0][0] ? at : re); const float g = std::pow(10.f, (mk - z[0][0]) / 20); a[i] *= g, b[i] *= g; }
    level = std::min(1.f, z[0][0] / 24);
  }
  void delay(float *a, float *b, int n) { // DELAY: a new TIME fades across. TAPE: it winds there, pitch and all
    const bool tape = type == X_TAPE; const double T = clampv(TIME_BEATS[fxm::step(k[0], TIMES)] / std::max(beats, 1e-9), 32.0, 3.0 * fs); const float f = k[1] * 0.0105f, tn = onePole(fxm::tone(k[2])), hpK = onePole(tape ? 70 : 25), pp = tape ? 0.f : k[3] / 100; const double wow = tape ? k[3] * 0.00002 * fs : 0, ease = 1 - std::exp(-1 / (0.18 * fs));
    if (len <= 0) len = T;
    if (!tape && cross >= 1 && std::abs(T - len) > 1) len2 = T, cross = 0;
    for (int i = 0; i < n; i++, w++) {
      float y[2];
      if (tape) { len += (T - len) * ease; ph += 0.7 / fs, ph2 += 6.3 / fs; ph -= std::floor(ph), ph2 -= std::floor(ph2); const double d = std::max(4.0, len + wow * (1.2 + sin1f((float)ph) + 0.12 * sin1f((float)ph2))); for (int s = 0; s < 2; s++) y[s] = w ? ln[s].at(w - 1, d) : 0.f; }
      else { for (int s = 0; s < 2; s++) y[s] = w ? ln[s].at(w - 1, len) : 0.f; if (cross < 1) { cross += 1 / (0.03 * fs); const float c = (float)std::min(1.0, cross); for (int s = 0; s < 2; s++) y[s] += (ln[s].at(w - 1, len2) - y[s]) * c; if (cross >= 1) len = len2; } }
      for (int s = 0; s < 2; s++) { z[s][0] = flat(z[s][0] + (y[s] - z[s][0]) * tn), z[s][1] = flat(z[s][1] + (z[s][0] - z[s][1]) * hpK); fb[s] = z[s][0] - z[s][1]; }
      const float m = (a[i] + b[i]) * 0.5f, inL = a[i] + (m * 1.4f - a[i]) * pp, inR = b[i] * (1 - pp), bl = fb[0] + (fb[1] - fb[0]) * pp, br = fb[1] + (fb[0] - fb[1]) * pp;
      auto sat = [tape](float x) { return tape ? std::tanh(x * 1.3f) / 1.3f : x > 1.5f || x < -1.5f ? std::tanh(x / 3) * 3.246f : x; };
      ln[0][w] = sat(inL + bl * f), ln[1][w] = sat(inR + br * f); a[i] = fb[0], b[i] = fb[1];
    }
  }
  double head(int q, double p, double win) const { const double e = turn[q] - 1; return base[q] + (e > 0 ? (1 - p) * e : -p * e) * win; }
  double join(int q, double p, double win) const { // where a head sets in so that its wave lies on the other's: no beating, and the PITCH is true
    double po = p + 0.5; if (po >= 1) po -= 1;
    if (turn[1 - q] <= 0) return 3;
    const int st = std::max(1, (int)(fs / 12000)), span = 96; const auto a = (uint32_t)head(1 - q, po, win), b = (uint32_t)head(q, p, win); float x[span], best = 0; int lag = 0; for (int j = 0; j < span; j++) x[j] = oct[w - 1 - a - (uint32_t)(j * st)];
    for (int l = 0; l < (int)(0.0125 * fs); l += st) { float c = 0, e = 1e-9f; for (int j = 0; j < span; j++) { const float y = oct[w - 1 - b - (uint32_t)(l + j * st)]; c += x[j] * y, e += y * y; } c = c > 0 ? c * c / e : 0; if (c > best * 1.0001f) best = c, lag = l; }
    return 3 + lag;
  }
  void reverb(float *a, float *b, int n) { // eight lines that move a little, each into all the others
    static constexpr double L[8] = {0.0317, 0.0379, 0.0413, 0.0479, 0.0533, 0.0617, 0.0671, 0.0739}, D[4] = {0.00477, 0.00359, 0.01273, 0.00931}; static constexpr float SL[8] = {1, 1, -1, 1, -1, 1, -1, -1}, SR[8] = {1, -1, 1, 1, 1, -1, -1, 1};
    const bool sh = type == X_SHIMMER; const double sz = 0.45 + k[3] * 0.009, T = fxm::decay(k[0]); const float tn = onePole(fxm::tone(k[1])), lowK = onePole(40), oc = sh && fxm::semis(k[2]) ? k[5] / 100 * 0.62f : 0; /* PITCH 0: a plain reverb, else it would never die out */ const double ratio = sh ? std::exp2(fxm::semis(k[2]) / 12.0) : 1; const float top = onePole(ratio > 1 ? 0.35 * fs / ratio : 20000); const double pd = sh ? 3 : 3 + k[2] * 0.0025 * fs, slow = 1 - std::exp(-1 / (0.25 * fs)); float g[8]; for (int j = 0; j < 8; j++) g[j] = (float)std::pow(10.0, -3 * L[j] * sz / T);
    if (first) len = pd, len2 = sz;
    const double win = 0.055 * fs;
    for (int i = 0; i < n; i++, w++) {
      len += (pd - len) * slow, len2 += (sz - len2) * slow, ph += 0.43 / fs; if (ph >= 1) ph -= 1;
      pre[0][w] = a[i], pre[1][w] = b[i]; float in[2] = {pre[0].at(w, len), pre[1].at(w, len)};
      if (sh) { // the tail, moved by PITCH, back in: two heads that run at another speed. One takes a new PITCH only where it is silent
        ph2 += 1 / win; if (ph2 >= 1) ph2 -= 1; float up8 = 0; for (int q = 0; q < 2; q++) { double p = ph2 + q * 0.5; if (p >= 1) p -= 1; if (turn[q] <= 0 || p < 1 / win) turn[q] = ratio, base[q] = 3, base[q] = join(q, p, win);
          up8 += w ? oct.at(w - 1, head(q, p, win)) * (0.5f - 0.5f * sin1f((float)p + 0.25f)) : 0; }
        z[0][6] = flat(z[0][6] + (up8 - z[0][6]) * onePole(7000)); if (first && !i) z[0][9] = oc; z[0][9] += (oc - z[0][9]) * (float)slow; const float x = std::tanh(z[0][6] * 2) * 0.5f * z[0][9]; in[0] += x, in[1] += x;
      }
      for (int s = 0; s < 2; s++) for (int q = 0; q < 4; q++) { const Line &d = dif[s * 4 + q]; const float y = d[w - (uint32_t)(D[q] * (s ? 1.06 : 1) * fs)], c = q < 2 ? 0.7f : 0.6f, v = flat(in[s] + y * c); d[w] = v, in[s] = y - v * c; }
      float x[8], sum = 0;
      for (int j = 0; j < 8; j++) { const float y = tank[j].at(w - 1, L[j] * len2 * fs * 1.0 + 0.00022 * fs * (1.1 + sin1f((float)(ph + j * 0.125)))); lp[j] = flat(lp[j] + (y - lp[j]) * tn), lo[j] = flat(lo[j] + (lp[j] - lo[j]) * lowK); x[j] = (lp[j] - lo[j]) * g[j], sum += x[j]; }
      sum *= 0.25f; float l = 0, r = 0; for (int j = 0; j < 8; j++) { tank[j][w] = x[j] - sum + in[j & 1] * 0.5f; l += x[j] * SL[j], r += x[j] * SR[j]; }
      a[i] = l * 0.55f, b[i] = r * 0.55f; if (sh) z[0][7] = flat(z[0][7] + ((l + r) * 0.4f - z[0][7]) * top), z[0][8] = flat(z[0][8] + (z[0][7] - z[0][8]) * top), oct[w] = z[0][8];
    }
  }
};
} // namespace lj
