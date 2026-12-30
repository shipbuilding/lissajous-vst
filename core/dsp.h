// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 oasi instruments
// LISSAJOUS: the sound itself, for any sample rate. No framework in here: a plugin and a module can share it.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace lj {
constexpr double kPi = 3.14159265358979323846;

template <class T> static inline T clampv(T v, T lo, T hi) { return v < lo ? lo : v > hi ? hi : v; }

// sin(2 pi x), x in turns, any size. Within 2e-7
static inline float sin1(double turns) {
  float x = (float)(turns - std::floor(turns + 0.5)); // -0.5 .. 0.5
  if (x > 0.25f) x = 0.5f - x; else if (x < -0.25f) x = -0.5f - x;
  const float y = x * 6.28318530718f, z = y * y;
  return y * (1.f + z * (-1.6666666664e-1f + z * (8.3333315e-3f + z * (-1.98409e-4f + z * (2.7526e-6f - z * 2.39e-8f)))));
}
static inline float sin1f(float turns) {
  float x = turns - std::floor(turns + 0.5f);
  if (x > 0.25f) x = 0.5f - x; else if (x < -0.25f) x = -0.5f - x;
  const float y = x * 6.28318530718f, z = y * y;
  return y * (1.f + z * (-1.6666666664e-1f + z * (8.3333315e-3f + z * (-1.98409e-4f + z * (2.7526e-6f - z * 2.39e-8f)))));
}
static inline double noteHz(double n) { return 440.0 * std::exp2((n - 69.0) / 12.0); }

// ---- half of the rate, linear phase, over 100 dB down
class Half {
 public:
  void make(int quarter) { // 4 * quarter - 1 taps
    const int n = 4 * quarter - 1, mid = n / 2;
    c.clear();
    double sum = 0, b0 = i0(10.0);
    std::vector<double> h;
    for (int i = 0; i < n; i++) {
      const int k = i - mid;
      if (k % 2 == 0) continue; // all the even ones are 0, but the one in the middle
      const double w = i0(10.0 * std::sqrt(std::max(0.0, 1.0 - std::pow(2.0 * i / (n - 1) - 1.0, 2)))) / b0;
      h.push_back(std::sin(kPi * k / 2) / (kPi * k) * w), sum += h.back();
    }
    for (double v : h) c.push_back((float)(v * 0.5 / sum));
    len = (int)c.size();
    odd.assign((size_t)len * 2, 0.f), even.assign((size_t)len, 0.f);
    clear();
  }
  void clear() { std::fill(odd.begin(), odd.end(), 0.f), std::fill(even.begin(), even.end(), 0.f), at = 0; }
  double latency() const { return (len - 1) / 2.0; } // in frames of the lower rate, at the middle
  void run(float *x, int n) { // n in, n / 2 out, in place
    const int m = len;
    for (int i = 0; i < n; i += 2) {
      at = at ? at - 1 : m - 1;
      odd[(size_t)at] = odd[(size_t)(at + m)] = x[i];
      const float *o = &odd[(size_t)at];
      float y = 0;
      for (int j = 0; j < m / 2; j++) y += c[(size_t)j] * (o[j] + o[m - 1 - j]);
      y += 0.5f * even[(size_t)((at + m / 2) % m)];
      even[(size_t)at] = x[i + 1];
      x[i / 2] = y;
    }
  }

 private:
  static double i0(double x) { double s = 1, t = 1; for (int k = 1; k < 40; k++) t *= (x / 2 / k) * (x / 2 / k), s += t; return s; }
  std::vector<float> c, odd, even;
  int len = 0, at = 0;
};

class Down { // 1, 2, 4, 8, 16 times down to 1
 public:
  void make(int times) {
    n = 0;
    for (int t = times; t > 1; t /= 2, n++) h[n].make(t == 2 ? 36 : t == 4 ? 8 : 5);
    os = times;
  }
  void clear() { for (int i = 0; i < n; i++) h[i].clear(); }
  double latency() const { double l = 0; for (int i = 0, t = os / 2; i < n; i++, t /= 2) l += h[i].latency() / t; return l; }
  void run(float *x, int frames) { for (int i = 0, m = frames * os; i < n; i++, m /= 2) h[i].run(x, m); }

 private:
  Half h[4];
  int n = 0, os = 1;
};

// ---- the two oscillators
enum { WV_SIN, WV_TRI, WV_SAW, WV_SQU, WV_COUNT };
enum { Y_FOLD, Y_FOLD2, Y_SAW, Y_SQU, Y_COUNT };

struct Osc {        // one block's settings. They slide from where they were to here
  double inc[2] = {0, 0}; // turns a sample
  float d[2][6] = {};     // A's and B's depth into A FM AM TI, B FM AM TI
  float timb[2] = {0, 0}, am[2] = {1, 1}, symm[2] = {0, 0};
};
struct Kind { uint8_t wave[2] = {0, 0}, to[2] = {0, 0}; };
struct Duo {
  double p[2] = {0, 0}, was[2] = {0, 0};
  float a = 0, b = 0; // what goes back in, a little smoothed
};

static inline float softTop(float x) { return 0.75f * sin1f(0.25f * clampv(x, -1.f, 1.f)); }
static inline float blep(float t, float dt) { // t: 0..1 after the jump
  if (t < dt) { t /= dt; return t + t - t * t - 1.f; }
  if (t > 1.f - dt) { t = (t - 1.f) / dt; return t * t + t + t + 1.f; }
  return 0.f;
}
static inline float wrap(double x) { return (float)(x - std::floor(x + 0.5)); }

// i: 0 A, 1 B. a, b: what the two last gave
static inline float oscStep(Duo &v, const Osc &k, const Kind &q, int i, float a, float b) {
  const float *da = &k.d[0][i * 3], *db = &k.d[1][i * 3];
  const double ph = v.p[i] + 0.5 * (double)(a * da[0] + b * db[0]);
  float step = std::abs(wrap(ph - v.was[i]));
  v.was[i] = ph;
  step = clampv(step, 1e-6f, 0.5f);
  const int wave = q.wave[i], to = q.to[i];
  float s, saw = 0;
  if (wave == WV_SAW || to == Y_SAW) {
    const float x = wrap(ph);
    saw = 2.f * x - blep(x < 0 ? x + 0.5f : x + 0.5f, step);
  }
  const float hard = wave == WV_SQU || to == Y_SQU ? clampv(0.0664f / step, 1.5625f, 10.f) : 1.f;
  switch (wave) {
    case WV_SIN: s = sin1(ph); break;
    case WV_TRI: s = std::abs(wrap(ph + 0.25)) * 4.f - 1.f; break;
    case WV_SAW: s = saw; break;
    default: s = softTop(sin1(ph) * hard);
  }
  float t = k.timb[i] + 4.f * (da[2] * (1.f + a) + db[2] * (1.f + b));
  t = t < 0 ? 0 : t;
  const float y = k.symm[i];
  if (to == Y_SAW) {
    s += (saw - s) * std::min(t * 0.265625f, 1.f);
  } else if (to == Y_SQU) {
    const float p = std::min(t * 0.25f, 1.f), w = std::min(2.f * p, 1.f);
    s += (softTop((s + y) * (1.f + p * (hard - 1.f))) - s) * w;
  } else if (t > 0 || y > 0) {
    const float f = sin1f((s * (1.f + t) + y) * 0.25f);
    s += (f - s) * std::max(std::min(2.f * t, 1.f), std::min(4.f * y, 1.f));
    if (to == Y_FOLD2) s += (sin1f(f * 0.375f) - s) * 0.4272f;
  }
  if (da[1] != 0 || db[1] != 0) {
    const float g = 1.f - std::min(da[1] + db[1], 1.f) + a * da[1] + b * db[1];
    s *= clampv(g, -1.f, 1.f);
  }
  return s * k.am[i];
}

// n samples at the inner rate, from one block's settings to the next one's. back: how fast the way back is
static inline void duoRun(Duo &v, const Osc &from, const Osc &to, const Kind &q, float back, int n, float *outA, float *outB) {
  Osc k = from, d;
  const float r = 1.f / (float)n;
  for (int i = 0; i < 2; i++) {
    d.inc[i] = (to.inc[i] - from.inc[i]) / n, d.timb[i] = (to.timb[i] - from.timb[i]) * r;
    d.am[i] = (to.am[i] - from.am[i]) * r, d.symm[i] = (to.symm[i] - from.symm[i]) * r;
    for (int c = 0; c < 6; c++) d.d[i][c] = (to.d[i][c] - from.d[i][c]) * r;
  }
  for (int j = 0; j < n; j++) {
    for (int i = 0; i < 2; i++) {
      k.inc[i] += d.inc[i], k.timb[i] += d.timb[i], k.am[i] += d.am[i], k.symm[i] += d.symm[i];
      for (int c = 0; c < 6; c++) k.d[i][c] += d.d[i][c];
      v.p[i] += k.inc[i];
      if (v.p[i] >= 1.0) { v.p[i] -= 1.0; v.was[i] -= 1.0; }
    }
    const float a = oscStep(v, k, q, 0, v.a, v.b);
    v.a += (a - v.a) * back;
    const float b = oscStep(v, k, q, 1, a, v.b);
    v.b += (b - v.b) * back;
    outA[j] = a, outB[j] = b;
  }
}
static inline float backCoeff(double rate) { return (float)(1.0 - std::exp(-std::log(2.0) * 88200.0 / rate)); } // as the FM-1's: 9.7 kHz, at any rate
} // namespace lj
