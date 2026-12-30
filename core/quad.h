// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 oasi instruments
// Four voices at once, a lane each: what a voice does waits for what it did a sample ago, so side by side they cost as much as one.
// The same sums as oscStep in dsp.h; the phase is a 32-bit turn here. GCC and Clang; others take the voices one by one
#pragma once
#include "dsp.h"
#if defined(__GNUC__) || defined(__clang__)
#define LJ_QUAD 1
namespace lj {
namespace quad {
typedef float V __attribute__((vector_size(16)));
typedef int32_t I __attribute__((vector_size(16)));
typedef uint32_t U __attribute__((vector_size(16)));
static inline V all(float x) { return V{x, x, x, x}; }
static inline V pick(I m, V a, V b) { return (V)((m & (I)a) | (~m & (I)b)); }
static inline V vabs(V x) { return (V)((I)x & 0x7FFFFFFF); }
static inline V vmin(V a, V b) { return pick(a < b, a, b); }
static inline V vmax(V a, V b) { return pick(a > b, a, b); }
static inline V clip(V x, float lo, float hi) { return vmin(vmax(x, all(lo)), all(hi)); }
static inline V toV(I x) { return __builtin_convertvector(x, V); }
static inline V nearest(V x) { return toV(__builtin_convertvector(x + pick(x < 0.f, all(-0.5f), all(0.5f)), I)); }
static inline V wave(V x) { // sin(2 pi x), x in -0.5 .. 0.5
  const V ax = vabs(x); const V f = pick(ax > 0.25f, 0.5f - ax, ax), y = (V)(((I)f | ((I)x & (int32_t)0x80000000))) * 6.28318530718f, z = y * y;
  return y * (1.f + z * (-1.6666666664e-1f + z * (8.3333315e-3f + z * (-1.98409e-4f + z * (2.7526e-6f - z * 2.39e-8f)))));
}
static inline V vsin(V x) { return wave(x - nearest(x)); }
static inline V turn(U p) { return toV((I)p) * 2.3283064365386963e-10f; }
static inline V softTop(V x) { return 0.75f * wave(0.25f * clip(x, -1.f, 1.f)); }
static inline V blep(V t, V dt) { const V u = t / dt, w = (t - 1.f) / dt; return pick(t < dt, u + u - u * u - 1.f, pick(t > 1.f - dt, w * w + w + w + 1.f, all(0))); }

struct Set { V timb, am, symm, d[2][3]; };
template <int WV, int TO> static inline V step(U &was, U p, const Set &k, V a, V b, bool ring) {
  const V off = 0.5f * (a * k.d[0][0] + b * k.d[1][0]); const V o = off - nearest(off);
  const U ph = p + (U)(__builtin_convertvector(o * 4294967040.f * 0.5f, I) * 2);
  constexpr bool SAWS = WV == WV_SAW || TO == Y_SAW, HARD = WV == WV_SQU || TO == Y_SQU;
  V st = all(0), saw = all(0), hard = all(1); const V x = turn(ph);
  if (SAWS || HARD) st = clip(vabs(turn(ph - was)), 1e-6f, 0.5f);
  was = ph;
  if (SAWS) saw = 2.f * x - blep(x + 0.5f, st);
  if (HARD) hard = clip(0.0664f / st, 1.5625f, 10.f);
  V s;
  if (WV == WV_SIN) s = wave(x); else if (WV == WV_TRI) s = vabs(turn(ph + 0x40000000u)) * 4.f - 1.f; else if (WV == WV_SAW) s = saw; else s = softTop(wave(x) * hard);
  const V t = vmax(k.timb + 4.f * (k.d[0][2] * (1.f + a) + k.d[1][2] * (1.f + b)), all(0)), y = k.symm;
  if (TO == Y_SAW) s += (saw - s) * vmin(t * 0.265625f, all(1));
  else if (TO == Y_SQU) { const V q = vmin(t * 0.25f, all(1)); s += (softTop((s + y) * (1.f + q * (hard - 1.f))) - s) * vmin(2.f * q, all(1)); }
  else {
    const V f = vsin((s * (1.f + t) + y) * 0.25f); V r = s + (f - s) * vmax(vmin(2.f * t, all(1)), vmin(4.f * y, all(1)));
    if (TO == Y_FOLD2) r += (vsin(f * 0.375f) - r) * 0.4272f;
    s = pick((t > 0.f) | (y > 0.f), r, s);
  }
  if (ring) s *= clip(1.f - vmin(k.d[0][1] + k.d[1][1], all(1)) + a * k.d[0][1] + b * k.d[1][1], -1.f, 1.f);
  return s * k.am;
}
struct Four { U p[2], was[2]; V a, b; };
struct Ways { U inc[2]; I dinc[2]; Set k[2], d[2]; };

template <int A, int B> static void run(Four &f, Ways &w, float back, int n, V *outA, V *outB, bool ringA, bool ringB) { // A, B: wave * 4 + to
  U p0 = f.p[0], p1 = f.p[1], w0 = f.was[0], w1 = f.was[1], i0 = w.inc[0], i1 = w.inc[1]; V a1 = f.a, b1 = f.b; Set ka = w.k[0], kb = w.k[1];
  auto on = [](Set &k, const Set &d) { k.timb += d.timb, k.am += d.am, k.symm += d.symm; for (int r = 0; r < 2; r++) for (int c = 0; c < 3; c++) k.d[r][c] += d.d[r][c]; };
  for (int j = 0; j < n; j++) {
    on(ka, w.d[0]), on(kb, w.d[1]), i0 += (U)w.dinc[0], i1 += (U)w.dinc[1], p0 += i0, p1 += i1;
    const V a = step<A / 4, A % 4>(w0, p0, ka, a1, b1, ringA); a1 += (a - a1) * back;
    const V b = step<B / 4, B % 4>(w1, p1, kb, a, b1, ringB); b1 += (b - b1) * back;
    outA[j] = a, outB[j] = b;
  }
  f.p[0] = p0, f.p[1] = p1, f.was[0] = w0, f.was[1] = w1, f.a = a1, f.b = b1;
}
typedef void (*Run)(Four &, Ways &, float, int, V *, V *, bool, bool);
template <int N> struct Fill { static void in(Run *t) { t[N] = run<N / 16, N % 16>; Fill<N - 1>::in(t); } };
template <> struct Fill<-1> { static void in(Run *) {} };
static inline Run kernel(const Kind &q) { static const auto T = [] { struct { Run t[256]; } r; Fill<255>::in(r.t); return r; }(); return T.t[(q.wave[0] * 4 + q.to[0]) * 16 + q.wave[1] * 4 + q.to[1]]; }
static inline uint32_t fix(double turns) { return (uint32_t)(int64_t)std::llround((turns - std::floor(turns)) * 4294967296.0); }
} // namespace quad

// up to four voices' oscillators, n samples. d, from, to: null for an empty lane
static inline void quadRun(Duo *const *d, const Osc *const *from, const Osc *const *to, const Kind &q, float back, int n, quad::V *a, quad::V *b) {
  using namespace quad; Four f; Ways w; const float r = 1.f / (float)n; static const Osc none; Duo idle; bool ring[2] = {false, false};
  for (int l = 0; l < 4; l++) {
    const Duo &v = d[l] ? *d[l] : idle; const Osc &o = d[l] ? *from[l] : none, &t = d[l] ? *to[l] : none; f.a[l] = v.a, f.b[l] = v.b;
    for (int i = 0; i < 2; i++) {
      f.p[i][l] = fix(v.p[i]), f.was[i][l] = fix(v.was[i]); const int32_t i0 = (int32_t)std::llround(o.inc[i] * 4294967296.0), i1 = (int32_t)std::llround(t.inc[i] * 4294967296.0); w.inc[i][l] = (uint32_t)i0, w.dinc[i][l] = (i1 - i0) / n;
      auto go = [&](V &k, V &dk, float x, float y) { k[l] = x, dk[l] = (y - x) * r; };
      go(w.k[i].timb, w.d[i].timb, o.timb[i], t.timb[i]), go(w.k[i].am, w.d[i].am, o.am[i], t.am[i]), go(w.k[i].symm, w.d[i].symm, o.symm[i], t.symm[i]);
      for (int s = 0; s < 2; s++) for (int c = 0; c < 3; c++) go(w.k[i].d[s][c], w.d[i].d[s][c], o.d[s][i * 3 + c], t.d[s][i * 3 + c]);
      for (int s = 0; s < 2; s++) ring[i] |= o.d[s][i * 3 + 1] != 0 || t.d[s][i * 3 + 1] != 0;
    }
  }
  kernel(q)(f, w, back, n, a, b, ring[0], ring[1]);
  for (int l = 0; l < 4; l++) if (d[l]) { Duo &v = *d[l]; v.a = f.a[l], v.b = f.b[l]; for (int i = 0; i < 2; i++) v.p[i] = f.p[i][l] / 4294967296.0, v.was[i] = f.was[i][l] / 4294967296.0; }
}
} // namespace lj
#endif
