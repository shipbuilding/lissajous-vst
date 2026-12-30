// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 oasi instruments
// a sound: what the knobs and the pins say; the patterns
#pragma once
#include "fx.h"
namespace lj {
enum { R_A, R_B, R_FN1, R_FN2, R_SUM, R_FLUX, R_STEP, R_BELL, R_OR, R_VELO, R_WHEEL, R_AFTER, ROWS };
enum { C_AFM, C_AAM, C_ATI, C_BFM, C_BAM, C_BTI, C_GT, C_R1, C_F1, C_R2, C_F2, C_RT, C_ST, C_SP,
       C_AB, C_BA, C_SA, C_SB, C_RG, C_V1, C_V2, C_LE, C_RO, C_RA, C_CH, C_RC, C_OC, C_SG,
       C_X1, COLS = C_X1 + 9 };
constexpr int FACE = 7, FACES = 5, FXS = 3;
constexpr const char *ROW_S[ROWS] = {"A", "B", "FN1", "FN2", "SUM", "FLUX", "STEP", "BELL", "MAX", "VELO", "WHEEL", "AFTER"};
constexpr const char *COL_S[COLS] = {"FM", "AM", "TIMBRE", "FM", "AM", "TIMBRE", "GATE", "RISE 1", "FALL 1", "RISE 2", "FALL 2", "RATE", "STEPS", "SPREAD",
  "A>B", "B>A", "SKEW A", "SKEW B", "RING", "CURVE 1", "CURVE 2", "LENGTH", "ROTATE", "RAND", "CHANCE", "RATCHET", "OCTAVE", "GATE", "", "", "MIX 1", "", "", "MIX 2", "", "", "MIX 3"}; // the empty ones: what the effect calls its first two knobs
static inline int faceOf(int c) { return c < C_X1 ? c / FACE : FACES - 1; }
enum { M_ONCE, M_HOLD, M_CYCLE, M_COUNT };
enum { T_KEY, T_EOR, T_EOC, T_COUNT };
enum { G_LPG, G_VCA, G_LPF, G_COUNT };
enum { K_KEY, K_BEAT, K_16TH, K_EOC, K_RATE, K_COUNT };

struct Patch {
  float freq[2] = {60, 48};             // A and B at C4: a MIDI note
  float amt[2] = {0, 0}, timb[2] = {0, 0}, symm[2] = {0, 0}; // 0..100
  int wave[2] = {0, 0}, to[2] = {0, 0};
  int gmode = G_LPG;
  float ring = 40, open = 0;
  float fn[2][3] = {{6, 80, 35}, {40, 70, 50}}; // RISE FALL 0..127, CURVE 0..100
  int fmode[2] = {M_ONCE, M_ONCE};
  float amount[2] = {100, 100};
  int trig2 = T_KEY;
  float rnd[3] = {50, 5, 50}; int rclock = K_KEY; // RATE STEPS SPREAD, CLOCK
  int voices = 1; float glide = 0, drive = 0; int hold = 0;
  FxSet fx[FXS];
  int8_t pin[ROWS][COLS] = {};
};

constexpr int STEPS = 16, PATS = 16;
enum { W_FWD, W_REV, W_PING, W_WALK, W_COUNT };
struct Pattern {
  uint8_t note[STEPS] = {}; // 0: a rest
  int len = 16, dir = W_FWD, chance = 100, rotate = 0, ratchet = 0, octave = 0, rand = 0;
};
struct Play { // what is kept for every sound
  bool seq = false, arp = false, latch = false;
  int arpMode = 0, arpRate = 3, arpOct = 1; float arpGate = 80, seqGate = 65; // % of a step
  bool host = true; float tempo = 120, low = 10, high = 10; bool walk = false; int every = 2;
};
enum { A_UP, A_DOWN, A_UPDN, A_RAND, A_ORDER, A_COUNT };
constexpr int RATE_TICKS[6] = {24, 12, 8, 6, 4, 3};
constexpr int EVERY_BEATS[6] = {1, 2, 4, 8, 16, 32};

constexpr int RATIOS = 35;
struct Ratio { int p, q; };
constexpr Ratio RATIO[RATIOS] = {{1,8},{1,7},{1,6},{1,5},{1,4},{2,7},{1,3},{2,5},{1,2},{4,7},{3,5},{2,3},{5,7},{3,4},{4,5},{5,6},{7,8},{1,1},
  {8,7},{6,5},{5,4},{4,3},{7,5},{3,2},{5,3},{7,4},{2,1},{5,2},{3,1},{7,2},{4,1},{5,1},{6,1},{7,1},{8,1}};
static inline double ratioNote(int i) { return 12.0 * std::log2((double)RATIO[i].p / RATIO[i].q); }
static inline int ratioAt(double d) { // the one within a cent, -1 none
  static const auto notes = [] { struct { double n[RATIOS]; } r; for (int i = 0; i < RATIOS; i++) r.n[i] = ratioNote(i); return r; }();
  for (int i = 0; i < RATIOS; i++) if (std::abs(d - notes.n[i]) < 0.0101) return i;
  return -1;
}
} // namespace lj
