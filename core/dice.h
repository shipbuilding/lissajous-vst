// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 oasi instruments
// RANDOMIZE: throw number n of a sound. A throw is worked out from its number, so one can go back to every one of them.
// Pitch and level stay: not the FREQs, not the gate, its RING and what opens it. Not for the audio thread
#pragma once
#include "engine.h"
namespace lj {
enum { D_ALL, D_CROSS, D_WAVE, D_FUNC, D_RND, D_DEPTH, D_COUNT };
class Dice {
 public:
  int amount[D_COUNT] = {40, 40, 40, 40, 40, 40}, n[D_COUNT] = {}, pins[FACES + 1] = {6, 4, 3, 3, 3, 3}, pn[FACES + 1] = {};
  void begin(const Patch &p, uint32_t s) { from = p, seed = s | 1u, heard = false; std::fill_n(n, (int)D_COUNT, 0), std::fill_n(pn, FACES + 1, 0); }
  Patch go() { // the sound as the throws say
    if (!heard) was = listen(from), heard = true;
    Patch p = from;
    for (int f = 0; f <= FACES; f++) if (pn[f]) p = best(p, 100 + f, pn[f]);
    for (int w = 0; w < D_COUNT; w++) if (n[w]) p = best(p, w, n[w]);
    return p;
  }

 private:
  Patch from; uint32_t seed = 1, x = 1; bool heard = false; int much = 40;
  struct Ear { double loud = 0, same = 0; }; Ear was;
  int die(int lo, int hi) { x ^= x << 13, x ^= x >> 17, x ^= x << 5; return lo + (int)((x >> 8) % (uint32_t)(hi - lo + 1)); }
  static bool opens(const Patch &p, int r) { return p.pin[r][C_GT] != 0; }
  static bool shapes(const Patch &p, int f) { return f > 1 ? opens(p, R_FLUX) || opens(p, R_STEP) || opens(p, R_BELL) : opens(p, R_FN1 + f) || opens(p, R_SUM) || opens(p, R_OR); }
  static bool multiple(const Patch &p) { for (int i = 1; i <= 8; i++) if (std::abs(p.freq[0] - p.freq[1] - 12 * std::log2((double)i)) < 0.16) return true; return false; }
  static bool inTune(const Patch &p, int r, int c) {
    if (r < R_FN1) return c < C_GT && c != C_BAM && multiple(p);
    switch (c) {
      case C_ATI: case C_BTI: case C_AB: case C_BA: case C_SA: case C_SB: return true;
      case C_R1: case C_F1: case C_V1: return !shapes(p, 0);
      case C_R2: case C_F2: case C_V2: return !shapes(p, 1);
      case C_RT: case C_ST: case C_SP: return !shapes(p, 2);
      default: return false;
    }
  }
  void num(float &v, bool in, int lo, int hi) { const int to = die(lo, hi); if (in) v += ((float)to - v) * (float)much / 100.f; }
  int pick(bool in, int hi, int v) { const bool yes = die(1, 100) <= much; const int to = die(0, hi); return in && yes ? to : v; }
  void knobs(Patch &p, int what) {
    auto in = [what](int w) { return what == D_ALL || what == w; };
    for (float &a : p.amt) { const bool free = multiple(p); num(a, in(D_CROSS), free ? 5 : (int)(a * 0.75f), free ? 90 : std::min(100, (int)a + 8)); }
    for (int i = 0; i < 2; i++) p.wave[i] = pick(in(D_WAVE), 3, p.wave[i]), p.to[i] = pick(in(D_WAVE), 3, p.to[i]), num(p.timb[i], in(D_WAVE), 0, 90), num(p.symm[i], in(D_WAVE), 0, 60);
    for (int i = 0; i < 2; i++) {
      const bool f = in(D_FUNC) && !shapes(p, i);
      num(p.fn[i][0], f, 0, 100), num(p.fn[i][1], f, 45, 105), num(p.fn[i][2], f, 0, 100);
      const int m = pick(f, 3, 9); if (m < 4) p.fmode[i] = std::min(m, (int)M_CYCLE);
    }
    const bool rn = in(D_RND) && !shapes(p, 2);
    num(p.rnd[0], rn, 20, 110), num(p.rnd[1], rn, 2, 12), p.rnd[1] = std::round(p.rnd[1]), num(p.rnd[2], rn, 10, 100), p.rclock = pick(rn, K_COUNT - 1, p.rclock);
    for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) {
      int d = p.pin[r][c], to = die(15, 95);
      if (d && in(D_DEPTH) && inTune(p, r, c)) { to = (d < 0) != (die(0, 3) == 0) ? -to : to; d += (to - d) * much / 100; p.pin[r][c] = (int8_t)(d ? d : 1); }
    }
  }
  static bool faceIn(int f, int c) { return !f || faceOf(c) == f - 1; }
  static bool may(const Patch &p, int f, int r, int c) { return f >= 4 ? r >= R_FN1 && c != C_OC : inTune(p, r, c); }
  void board(Patch &p, int face) {
    static const int FROM[8] = {R_FN1, R_FN2, R_FN2, R_SUM, R_FLUX, R_STEP, R_BELL, R_OR}, WHERE[8] = {0, 0, 0, 0, 1, 1, 2, 2};
    for (int r = 0; r < ROWS; r++) for (int c = 0; c < COLS; c++) if (faceIn(face, c) && may(p, face, r, c)) p.pin[r][c] = 0;
    for (int i = 0, tries = 0; i < pins[face] && tries < 200; tries++) {
      const int any = WHERE[die(0, 7)], f = face ? face - 1 : any; int r = FROM[die(0, 7)], d = die(20, 80);
      const int minus = die(0, 2), own = die(0, 4), who = die(0, 1), way = die(0, 2); int c = f * FACE;
      if (f == 0 && own < 3) r = who, c = (own ? !who : who) * 3 + way, d = 50 + d * 5 / 8;
      else if (f == 0) c = who ? C_BTI : C_ATI;
      else c += die(0, f == FACES - 1 ? COLS - C_X1 - 1 : FACE - 1);
      if (!p.pin[r][c] && may(p, face, r, c)) p.pin[r][c] = (int8_t)(minus ? d : -d), i++;
    }
  }
  // how a sound sounds, worked out off the air: how loud, and how truly it repeats
  static Ear listen(const Patch &P) {
    constexpr int N = 2400, L = 1100; const double rate = 96000; Ear e; std::vector<float> a(N + L + 600), b(a);
    for (float src : {0.21f, 0.85f}) {
      Osc k; Kind q; Duo d; float md[COLS] = {}, am[2] = {1, 1};
      for (int r = R_FN1; r < ROWS; r++) for (int c = C_ATI; c < COLS; c++) if (const int v = P.pin[r][c]) {
        if (c == C_BAM) am[1] *= v > 0 ? 1 - (1 - src) * (float)v / 100 : 1 + src * (float)v / 100; else if (c != C_BFM) md[c] += src * (float)v / 100;
      }
      double hz[2] = {noteHz(P.freq[0]), noteHz(P.freq[1])}; const int rt = ratioAt((double)P.freq[0] - P.freq[1]);
      if (rt >= 0) hz[0] = hz[1] * RATIO[rt].p / RATIO[rt].q;
      k.inc[0] = std::min(0.4, hz[0] / rate), k.inc[1] = std::min(0.4, hz[1] / rate);
      oscPins(P, k, q, hz[0], hz[1], md, am, 1.f), duoRun(d, k, k, q, backCoeff(rate), (int)a.size(), a.data(), b.data());
      double mean = 0; for (float v : b) mean += v; mean /= (double)b.size();
      for (float &v : b) v -= (float)mean, e.loud += v * v;
      double top = 0;
      for (int l = 50; l < L; l += 2) { double en = 1e-9, df = 0; for (int i = 600; i < 600 + N; i += 5) { const double u = b[(size_t)i], w = b[(size_t)(i + l)]; en += u * u + w * w, df += (u - w) * (u - w); } top = std::max(top, 1 - df / en); }
      e.same += top;
    }
    e.loud += 1e-9; return e;
  }
  double off(const Patch &p) const { const Ear e = listen(p); const double r = std::max(e.loud / was.loud, was.loud / e.loud); return std::max(0.0, r - 1.5) + std::max(0.0, was.same - e.same - 0.25) * 8; }
  Patch best(const Patch &p, int w, int k) { // it throws until one is good; else the nearest
    Patch b = p; double o = 1e30;
    for (int i = 0; i < 10 && o > 0; i++) {
      Patch q = p; x = (seed ^ ((uint32_t)(k * 16 + i) + ((uint32_t)w << 12)) * 0x9E3779B9u) | 1u;
      for (int j = 0; j < 6; j++) die(0, 1);
      if (w < 100) much = amount[w], knobs(q, w); else board(q, w - 100);
      const double v = off(q); if (v < o) o = v, b = q;
    }
    return b;
  }
};
} // namespace lj
