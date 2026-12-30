// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 oasi instruments
// voices, what moves them, the arpeggiator and the sequencer. All of it runs on the audio thread
#pragma once
#include "patch.h"
#include "factory.h"
#include "quad.h"
namespace lj {
constexpr int VOICES = 8, MAX_OS = 16, MAX_TICK = 80, SCOPE = 32768;

struct Rng {
  uint64_t s = 0x9E3779B97F4A7C15ull;
  uint32_t next() { s += 0x9E3779B97F4A7C15ull; uint64_t z = s; z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull; z = (z ^ (z >> 27)) * 0x94D049BB133111EBull; return (uint32_t)((z ^ (z >> 31)) >> 32); }
  int below(int n) { return (int)(next() % (uint32_t)n); }
  float bi() { return (float)next() / 2147483648.f - 1.f; }
};

static inline double timeOf(double p) { return 0.001 * std::exp2(p / 10.0); } // seconds: 1 ms .. 6.6 s
static inline float depthOf(float v) { return (v * 200.f + v * v * 1.2f) / 32768.f; }
static inline float hillShape(float x, float curve) { // CURVE -50..50: hanging, straight, bulging
  float u = curve < 0 ? x : 1.f - x, e = u * u * u * u;
  e = curve < 0 ? e : 1.f - e;
  return x + (e - x) * std::abs(curve) / 50.f;
}
static inline float gateCut(float c) { return 44100.f * c / std::sqrt(1.f - c) * (1.f + 3.f * c * c * c * c * c * c * c * c); } // rad/s
static inline float gateRate(int mode, float v) { return gateCut(mode == G_VCA ? 0.93f : 0.0061f + v * v * 0.9239f); }

// a patch's own corner of the pin board. md, am: what the slow sources add (null: nothing)
static inline void oscPins(const Patch &P, Osc &k, Kind &q, double hzA, double hzB, const float *md, const float *am, float by) {
  const double most = std::max(hzA, hzB);
  const float keep = (float)clampv(698.2 / std::max(most, 1.0), 0.2747, 1.0);
  float cross[2] = {depthOf(P.amt[0]), depthOf(P.amt[1])};
  if (md) for (int i = 0; i < 2; i++) if (md[C_AB + i] != 0) cross[i] = depthOf(clampv(P.amt[i] + md[C_AB + i] * 100.f, 0.f, 100.f));
  auto go = [by](float &v, float to) { v += (to - v) * by; if (std::abs(v - to) < 1e-5f) v = to; };
  for (int r = 0; r < 2; r++) for (int c = 0; c < 6; c++) {
    float d = P.pin[r][c] / 100.f * ((c < 3) == (r == 1) ? cross[r] : depthOf(50.f));
    d = c % 3 == 1 ? clampv(d * 2.f, -1.f, 1.f) : d * keep;
    go(k.d[r][c], d);
  }
  for (int i = 0; i < 2; i++) {
    q.wave[i] = (uint8_t)P.wave[i], q.to[i] = (uint8_t)P.to[i];
    float t = clampv(P.timb[i] * 0.0378418f + (md ? md[i ? C_BTI : C_ATI] * 5.f : 0.f), 0.f, 9.766f);
    if (q.wave[i] == WV_SQU && q.to[i] == Y_SQU) q.wave[i] = WV_SIN, t = 4.f; // there already
    go(k.timb[i], t), go(k.am[i], am ? am[i] : 1.f);
    go(k.symm[i], clampv(P.symm[i] * 0.0050659f + (md ? md[C_SA + i] * 0.50659f : 0.f), 0.f, 0.50659f));
  }
}

struct Voice {
  Duo duo; Osc now, next; Kind kind;
  double dc = 0; float dcOut = 0;
  float lamp = 0, l1 = 0, l2 = 0, g = 0, w = 0;
  float cur[2] = {0, 0}; float fn[2] = {0, 0}; int fs[2] = {0, 0};
  float step = 0, bell = 0, src[ROWS] = {}, tm[2][2] = {}, cv[2] = {0, 0};
  int root = 60, vel = 100, stage = 0; bool gate = false, fresh = true, draw = false, slide = false; uint32_t age = 0;
};

struct View { // for the screen: written now and then, read without a lock; a torn value only shows for a frame
  std::vector<float> a = std::vector<float>(SCOPE), b = std::vector<float>(SCOPE), out = std::vector<float>(SCOPE);
  int at = 0, mul = 4; float hz[2] = {0, 0}, lamp = 0, fn[2] = {0, 0}, raw[2] = {0, 0}, src[ROWS] = {}; int leg[2] = {0, 0}; int seqPos = -1, pat = 0; float comp[FXS] = {}; Osc osc; Kind kind; double ph[2] = {0, 0}; bool skip = false, sounding = false; float bpm = 120;
  uint16_t missed = 0;
};
struct Host { bool playing = false, hasPos = false; double bpm = 120, ppq = 0; };

class Engine {
 public:
  Patch P; Play play; Pattern pats[PATS]; int patWant = 0; View view;
  Engine() { for (int i = 0; i < PATS; i++) pats[i] = PATTERNS[i]; }

  void prepare(double rate, int oversample) {
    fs = rate, os = clampv(oversample, 1, MAX_OS), inner = fs * os;
    tick = clampv((int)std::lround(16.0 * fs / 44100.0), 8, MAX_TICK), dt = tick / fs, per44 = dt / (16.0 / 44100.0);
    const size_t n = (size_t)(tick * os);
    for (auto *b : {&xl, &xr, &ba, &bb}) b->assign(n, 0.f);
#if LJ_QUAD
    qa.assign(n, quad::V{}), qb.assign(n, quad::V{});
#endif
    for (auto &f : fx) f.prepare(fs);
    down[0].make(os), down[1].make(os), back = backCoeff(inner);
    dcK = (float)(1.0 - std::exp(-2.0 * kPi * 7.0 / inner));
    have = 0, reset();
  }
  void reset() {
    for (auto &v : vo) v = Voice();
    ghost = Voice(), some = false, nstack = nlatch = nkept = 0, seqRun = arpRun = false, stepV = -1, tickAcc = 0, lastTick = -1, view.seqPos = -1, have = 0, level = 0;
    down[0].clear(), down[1].clear();
  }
  double latency() const { return latencyOf(P); }
  double latencyOf(const Patch &p) const { double l = down[0].latency(); for (int i = 0; i < FXS; i++) l += fx[i].latency(p.fx[i]); return l; }
  int oversampling() const { return os; }

  // ---- keys
  void noteOn(int note, int vel) {
    note = clampv(note, 0, 127), vel = clampv(vel, 1, 127);
    if (play.arp && play.latch) {
      if (!nstack) nlatch = 0;
      add(latchSet, nlatch, note);
    }
    if (!nstack) letGo();
    drop(stack, nstack, note);
    if (nstack == 16) drop(stack, nstack, stack[0]);
    stack[nstack++] = note, lastVel = vel;
    if (keysPlay()) startKey(note, vel);
  }
  void noteOff(int note) {
    const bool top = nstack && stack[nstack - 1] == note;
    drop(stack, nstack, note);
    if (!keysPlay()) return;
    if (P.voices > 1) {
      if (P.hold) add(kept, nkept, note); else release(note);
    } else if (nstack) {
      if (top) vo[0].root = stack[nstack - 1]; // legato, back to a note still held
    } else if (!P.hold) vo[0].gate = false;
  }
  void allOff() { nstack = nlatch = nkept = 0; for (auto &v : vo) v.gate = false; stepV = -1; }
  float modWheel = 0, after = 0, bend = 0; // 0..1, 0..1, -1..1

  // out: n frames, both sides. A host's place and tempo at the first of them
  void render(float *l, float *r, int n, const Host &h) {
    for (int i = 0; i < n;) {
      if (!have) {
        Host now = h;
        now.ppq += i / fs * h.bpm / 60.0;
        block(now), have = tick;
      }
      const int m = std::min(n - i, have), at = tick - have;
      std::copy_n(&xl[(size_t)at], m, l + i), std::copy_n(&xr[(size_t)at], m, r + i);
      have -= m, i += m;
    }
  }
  bool running() const { return seqRun; }

 private:
  double fs = 48000, inner = 384000, dt = 0, per44 = 1; int os = 8, tick = 17, have = 0;
  std::vector<float> xl, xr, ba, bb;
#if LJ_QUAD
  std::vector<quad::V> qa, qb;
#endif
  Down down[2]; float back = 0.1f, dcK = 0, level = 0, drv = 1;
  Voice vo[VOICES], ghost; uint32_t ageNow = 0; int lead = 0; bool ghostHit = false; float gmd[COLS] = {}; Fx fx[FXS]; Rng rng; float from[2] = {0, 0}; bool some = false; // where the last note of several is: the next one glides from there
  int stack[16], nstack = 0, latchSet[16], nlatch = 0, kept[16], nkept = 0, lastVel = 100;
  double tickAcc = 0; int64_t lastTick = -1; int rndTick = 0, lastMode = -1;
  double rndPh = 0; float rndFrom = 0, rndTo = 0, flux = 0; bool rndNew = false; int rndSeen = 0;
  bool seqRun = false, arpRun = false; int stepV = -1, arpI = 0, tickCnt = 0, seqI = 0, seqAt = -1, seqLen = 16, seqRot = 0, seqRat = 1, seqNote = 0, pat = 0; double stepAge = 0, gateLen = 0;
  double tpPos = 0, tpFrom = 0, tpTo = 0; int tpDone = 0, tpLen = 0;
  bool wasSeq = false;

  static void drop(int *s, int &n, int v) { int j = 0; for (int i = 0; i < n; i++) if (s[i] != v) s[j++] = s[i]; n = j; }
  static void add(int *s, int &n, int v) { for (int i = 0; i < n; i++) if (s[i] == v) return; if (n < 16) s[n++] = v; }
  bool keysPlay() const { return !seqRun && !play.arp; }
  int polyN() const { return clampv(P.voices, 1, VOICES); }
  void letGo() { for (int i = 0; i < nkept; i++) release(kept[i]); nkept = 0; if (P.voices == 1 && P.hold) vo[0].gate = false; }
  void release(int note) { for (auto &v : vo) if (v.gate && v.root == note) v.gate = false; }
  void startKey(int note, int vel) { start(P.voices > 1 ? alloc(note) : 0, note, vel); }
  int alloc(int note) {
    const int n = polyN(); int best = -1;
    for (int v = 0; v < n; v++) if (vo[v].stage && vo[v].root == note) return v;
    for (int v = 0; v < n; v++) if (!vo[v].stage) return v;
    for (int v = 0; v < n; v++) if (!vo[v].gate && (best < 0 || vo[v].age < vo[best].age)) best = v;
    if (best >= 0) return best;
    best = 0;
    for (int v = 1; v < n; v++) if (vo[v].age < vo[best].age) best = v;
    return best;
  }
  void setTimes(Voice &x) { for (int i = 0; i < 2; i++) x.tm[i][0] = P.fn[i][0], x.tm[i][1] = P.fn[i][1], x.cv[i] = P.fn[i][2] - 50.f; }
  void start(int v, int note, int vel) { // from where everything is: no clicks
    Voice &x = vo[v];
    x.fresh = x.stage == 0;
    x.root = clampv(note, 0, 127), x.vel = vel, x.gate = true, x.stage = 1, x.fs[0] = 1, ghost.fs[0] = 1;
    if (P.trig2 == T_KEY) x.fs[1] = 1, ghost.fs[1] = 1;
    x.slide = P.voices > 1 && P.glide > 0 && some;
    if (x.slide) for (int i = 0; i < 2; i++) x.cur[i] = P.freq[i] + from[i];
    if (x.fresh) { setTimes(x); x.duo = Duo(); }
    if (P.rclock == K_KEY || !x.age) x.draw = true;
    x.age = ++ageNow, lead = v;
  }
  float withPins(int c, float v, float span, float lo, float hi) const { return clampv(v + gmd[c] * span, lo, hi); }

  // ---- what moves
  void hill(Voice &x, int i, bool again, bool &rose, bool &fell) {
    float &v = x.fn[i]; const int mode = P.fmode[i];
    if (!x.fs[i] && mode == M_CYCLE && again) x.fs[i] = 1;
    double left = dt;
    for (int guard = 0; guard < 4 && left > 0; guard++) { // what is over at the top goes on down: a short CYCLE keeps its time
      if (x.fs[i] == 1) {
        const double T = timeOf(x.tm[i][0]), need = (1.0 - v) * T;
        if (need > left) { v += (float)(left / T); break; }
        v = 1.f, left -= need, rose = true, x.fs[i] = mode == M_HOLD ? 2 : 3;
      } else if (x.fs[i] == 3) {
        const double T = timeOf(x.tm[i][1]), need = v * T;
        if (need > left) { v -= (float)(left / T); break; }
        v = 0.f, left -= need, fell = true, x.fs[i] = mode == M_CYCLE && again ? 1 : 0;
      } else break;
    }
    if (mode == M_HOLD && !x.gate && x.fs[i] && x.fs[i] < 3) x.fs[i] = 3;
  }
  float drawBell(float s) {
    float w = (rng.bi() + rng.bi() + rng.bi() + rng.bi()) * 0.25f, u = rng.bi();
    return s < 50 ? w * s / 50.f : w + (u - w) * (s - 50.f) / 50.f;
  }
  void movers(Voice &x, bool again, bool draws) {
    float *s = x.src; bool top = false, end = false, no = false;
    hill(x, 0, again, top, end);
    if ((P.trig2 == T_EOR && top) || (P.trig2 == T_EOC && end)) x.fs[1] = 1;
    hill(x, 1, again, no, no);
    if (draws && (rndNew || (P.rclock == K_EOC && end))) x.draw = true;
    s[R_FN1] = hillShape(x.fn[0], x.cv[0]), s[R_FN2] = hillShape(x.fn[1], x.cv[1]);
    const float a1 = s[R_FN1] * P.amount[0] / 100.f, a2 = s[R_FN2] * P.amount[1] / 100.f;
    s[R_SUM] = clampv(a1 + a2, -1.f, 1.f), s[R_OR] = std::max(a1, a2);
    s[R_FLUX] = flux, s[R_STEP] = x.step, s[R_BELL] = x.bell, s[R_VELO] = x.vel / 127.f, s[R_WHEEL] = modWheel, s[R_AFTER] = after;
    float md[COLS] = {};
    for (int r = R_FN1; r < ROWS; r++) for (int c : {C_R1, C_F1, C_R2, C_F2, C_ST, C_SP, C_V1, C_V2}) md[c] += s[r] * P.pin[r][c] / 100.f;
    if (x.draw) { // STEPS and SPREAD count when a value is drawn, never between
      x.draw = false;
      const int n = clampv((int)std::lround(P.rnd[1] + md[C_ST] * 14.f), 2, 16);
      x.step = (float)rng.below(n) * 2.f / (float)(n - 1) - 1.f, x.bell = drawBell(clampv(P.rnd[2] + md[C_SP] * 100.f, 0.f, 100.f));
      s[R_STEP] = x.step, s[R_BELL] = x.bell;
      if (&x == &vo[lead]) ghost.step = x.step, ghost.bell = x.bell;
    }
    for (int i = 0; i < 2; i++) {
      x.tm[i][0] = clampv(P.fn[i][0] + md[i ? C_R2 : C_R1] * 64.f, 0.f, 127.f), x.tm[i][1] = clampv(P.fn[i][1] + md[i ? C_F2 : C_F1] * 64.f, 0.f, 127.f);
      x.cv[i] = clampv(P.fn[i][2] - 50.f + md[C_V1 + i] * 100.f, -50.f, 50.f);
    }
  }
  void random() {
    const float v = clampv(P.rnd[0] + gmd[C_RT] * 127.f, 0.f, 127.f);
    rndPh += noteHz(v * 119.0 / 127.0) / 256.0 * dt;
    const bool turn = rndPh >= 1;
    if (turn) rndPh -= 1, rndFrom = rndTo, rndTo = rng.bi();
    flux = rndFrom + (rndTo - rndFrom) * 0.5f * (1.f - sin1(rndPh * 0.5 + 0.25));
    if (P.rclock == K_BEAT || P.rclock == K_16TH) { const int t = rndTick / (P.rclock == K_BEAT ? 24 : 6); rndNew = t != rndSeen, rndSeen = t; }
    else rndNew = P.rclock == K_RATE && turn;
  }
  void ghostRun() { // a voice nobody hears: what there is only one of follows it
    if (ghostHit) ghost.fs[0] = 1, ghost.fs[1] = P.trig2 == T_KEY ? 1 : ghost.fs[1], ghost.draw = P.rclock == K_KEY, ghostHit = false;
    const Voice &l = vo[lead];
    ghost.gate = l.gate, ghost.vel = l.vel;
    movers(ghost, l.gate || seqRun || (P.open > 0 && P.voices == 1), !l.stage);
    for (int c = C_RT; c < COLS; c++) if (c == C_RT || c >= C_LE) { gmd[c] = 0; for (int r = R_FN1; r < ROWS; r++) gmd[c] += ghost.src[r] * P.pin[r][c] / 100.f; }
  }

  bool control(Voice &x) {
    const bool poly = P.voices > 1, drone = P.open > 0 && !poly;
    movers(x, x.gate || drone, true);
    float md[COLS] = {}, am[2] = {1, 1};
    for (int r = R_FN1; r < ROWS; r++) for (int c = 0; c < COLS; c++) {
      const float d = P.pin[r][c], s = x.src[r];
      if (d == 0) continue;
      if (c == C_AFM || c == C_BFM) md[c] += s * d * std::abs(d) / 10000.f * 48.f;
      else if (c == C_AAM || c == C_BAM) {
        const float u = r >= R_FLUX && r <= R_BELL ? (s + 1.f) * 0.5f : s;
        am[c == C_BAM] *= clampv(d > 0 ? 1.f - (1.f - u) * d / 100.f : 1.f + u * d / 100.f, 0.f, 1.f);
      } else md[c] += s * d / 100.f;
    }
    const float gl = P.glide > 0 ? (float)std::min(1.0, dt / timeOf(P.glide * 0.875)) : 1.f;
    double hz[2];
    for (int i = 0; i < 2; i++) {
      const float to = P.freq[i] + (float)(x.root - 60);
      x.cur[i] = (x.fresh && !x.slide) || gl >= 1.f || std::abs(to - x.cur[i]) < 2e-4f ? to : x.cur[i] + (to - x.cur[i]) * gl;
      hz[i] = std::min(noteHz(clampv((double)(x.cur[i] + bend * 2.f + md[i ? C_BFM : C_AFM]), -60.0, 135.0)), fs * 0.45);
    }
    if (&x == &vo[lead]) from[0] = x.cur[0] - P.freq[0], from[1] = x.cur[1] - P.freq[1], some = true;
    const int rt = ratioAt((double)P.freq[0] - P.freq[1]);
    if (rt >= 0 && md[C_AFM] == md[C_BFM]) hz[0] = hz[1] * RATIO[rt].p / RATIO[rt].q; // exactly: the figure stands still
    const bool first = x.fresh; x.fresh = false;
    x.next.inc[0] = hz[0] / inner, x.next.inc[1] = hz[1] / inner;
    oscPins(P, x.next, x.kind, hz[0], hz[1], md, am, first ? 1.f : (float)(0.25 * per44));
    if (first) x.now = x.next;
    if (&x == &vo[lead]) view.hz[0] = (float)hz[0], view.hz[1] = (float)hz[1], view.osc = x.next, view.kind = x.kind, view.ph[0] = x.duo.p[0], view.ph[1] = x.duo.p[1];

    const float open = clampv((poly && !x.gate ? 0.f : P.open / 100.f) + md[C_GT], 0.f, 1.f); // the lamp: lights at once, goes out slowly
    if (open > x.lamp) x.lamp += (open - x.lamp) * (float)std::min(1.0, 0.27466 * per44);
    else {
      const float rg = clampv(P.ring + md[C_RG] * 100.f, 0.f, 100.f);
      float fall = 0.48828f / (4.f + rg * rg / 24.f);
      fall -= fall * (1.f - x.lamp) * 0.5f;
      x.lamp = std::max(open, x.lamp - (float)(((x.lamp - open) * fall + 1.9e-6f) * per44));
    }
    if (!x.gate && !x.fs[0] && !x.fs[1] && open <= 0 && x.lamp < 4.8e-4f && x.g < 5e-4f && !drone) { x = Voice(); return false; }
    return true;
  }

  void block(const Host &h) {
    transport(h), random();
    if (P.open > 0 && P.voices == 1 && !vo[0].stage) vo[0].stage = 1, vo[0].fresh = true, lead = 0; // it sounds by itself
    const int n = tick * os;
    std::fill(xl.begin(), xl.end(), 0.f), std::fill(xr.begin(), xr.end(), 0.f);
    static constexpr float PAN[VOICES] = {-0.275f, 0.275f, -0.61f, 0.61f, -0.12f, 0.12f, -0.44f, 0.44f};
    const bool poly = P.voices > 1; bool any = false;
    int live[VOICES], count = 0;
    for (int w = 0; w < VOICES; w++) {
      Voice &x = vo[w];
      if (w >= polyN()) x.gate = false;
      if (x.stage && control(x)) live[count++] = w;
    }
    any = count > 0;
    const float gn = poly ? 0.3967f : 0.5798f, dcF = (float)(1 - std::pow(1 - (double)dcK, os));
    auto level = [&](const Voice &x, float &g1, float &w1) { const float v = x.lamp; g1 = P.gmode == G_LPF ? std::min(1.f, v * 32.f) : v, w1 = 1.f - std::exp(-gateRate(P.gmode, v) / (float)inner); };
#if LJ_QUAD
    for (int at = 0; at < count; at += 4) { // four side by side
      using quad::V; Duo *d[4] = {}; const Osc *from[4] = {}, *to[4] = {}; V g = {}, dg = {}, wc = {}, dw = {}, l1 = {}, l2 = {}, dc = {}, gl = {}, gr = {}; const int m = std::min(4, count - at); const float r = 1.f / (float)n;
      for (int l = 0; l < m; l++) {
        Voice &x = vo[live[at + l]]; d[l] = &x.duo, from[l] = &x.now, to[l] = &x.next; float g1, w1; level(x, g1, w1); const float p = poly ? PAN[live[at + l]] : 0.f;
        g[l] = x.g, dg[l] = (g1 - x.g) * r, wc[l] = x.w, dw[l] = (w1 - x.w) * r, l1[l] = x.l1, l2[l] = x.l2, dc[l] = (float)x.dc, gl[l] = gn * (1.f - p * 0.5f), gr[l] = gn * (1.f + p * 0.5f), x.g = g1, x.w = w1;
      }
      quadRun(d, from, to, vo[live[at]].kind, back, n, qa.data(), qb.data());
      for (int i = 0; i < n; i += os) {
        V sum = {}; for (int j = i; j < i + os; j++) sum += qb[(size_t)j];
        dc += (sum * (1.f / (float)os) - dc) * dcF; // the slow part of it, once a frame
        for (int j = i; j < i + os; j++) {
          g += dg, wc += dw, l1 += (qb[(size_t)j] - dc - l1) * wc, l2 += (l1 - l2) * wc;
          const V y = l2 * g, a = y * gl, b = y * gr; xl[(size_t)j] += a[0] + a[1] + a[2] + a[3], xr[(size_t)j] += b[0] + b[1] + b[2] + b[3];
        }
      }
      for (int l = 0; l < m; l++) {
        Voice &x = vo[live[at + l]]; x.l1 = l1[l], x.l2 = l2[l], x.dc = dc[l], x.now = x.next;
        if (live[at + l] == lead) { const int st = std::max(1, os / 4); view.mul = os / st; for (int i = 0; i < n; i += st) scope(qa[(size_t)i][l], qb[(size_t)i][l]); }
      }
    }
#else
    for (int c = 0; c < count; c++) {
      Voice &x = vo[live[c]]; duoRun(x.duo, x.now, x.next, x.kind, back, n, ba.data(), bb.data()), x.now = x.next;
      float g1, w1; level(x, g1, w1); const float dg = (g1 - x.g) / (float)n, dw = (w1 - x.w) / (float)n, p = poly ? PAN[live[c]] : 0.f, gl = gn * (1.f - p * 0.5f), gr = gn * (1.f + p * 0.5f);
      for (int i = 0; i < n; i += os) {
        float sum = 0; for (int j = i; j < i + os; j++) sum += bb[(size_t)j];
        x.dc += (sum / (float)os - x.dc) * dcF;
        for (int j = i; j < i + os; j++) { x.g += dg, x.w += dw, x.l1 += (bb[(size_t)j] - (float)x.dc - x.l1) * x.w, x.l2 += (x.l1 - x.l2) * x.w; xl[(size_t)j] += x.l2 * x.g * gl, xr[(size_t)j] += x.l2 * x.g * gr; }
      }
      x.g = g1, x.w = w1;
      if (live[c] == lead) { const int st = std::max(1, os / 4); view.mul = os / st; for (int i = 0; i < n; i += st) scope(ba[(size_t)i], bb[(size_t)i]); }
    }
#endif
    ghostRun();
    const float d1 = 1.f + P.drive / 32.f, dd = (d1 - drv) / (float)n;
    for (int i = 0; i < n; i++) { // DRIVE, and a round top: at the inner rate too
      drv += dd;
      for (auto *b : {&xl, &xr}) { float &s = (*b)[(size_t)i]; const float c = clampv(s * drv, -1.5f, 1.5f); s = (c - c * c * c * 0.148148f) * 0.885f; }
    }
    drv = d1;
    down[0].run(xl.data(), tick), down[1].run(xr.data(), tick);
    for (int i = 0; i < FXS; i++) fx[i].run(xl.data(), xr.data(), tick, P.fx[i], &gmd[C_X1 + i * 3], bpmNow(h), h.ppq, h.playing && h.hasPos && play.host), view.comp[i] = fx[i].seen();
    for (auto *b : {&xl, &xr}) for (int i = 0; i < tick; i++) { float &s = (*b)[(size_t)i]; const float a = std::abs(s); if (a > 0.9f) s = std::copysign(0.9f + 0.3f * std::tanh((a - 0.9f) / 0.3f), s); } // a last round ceiling
    const Voice &l = vo[lead];
    view.lamp = l.lamp, view.sounding = any, view.pat = pat;
    for (int i = 0; i < 2; i++) view.fn[i] = l.src[R_FN1 + i], view.raw[i] = l.fn[i], view.leg[i] = l.fs[i];
    for (int r = R_FN1; r < ROWS; r++) view.src[r] = l.src[r];
    view.src[R_FLUX] = flux;
  }
  void scope(float a, float b) { view.a[(size_t)view.at] = a, view.b[(size_t)view.at] = b, view.at = (view.at + 1) % SCOPE; }

  // ---- the player
  double bpmNow(const Host &h) const {
    if (play.host) return clampv(h.bpm, 20.0, 400.0);
    const double t = play.tempo;
    return clampv(play.walk ? t + tpPos * (tpPos < 0 ? play.low : play.high) : t, 20.0, 400.0);
  }
  void tempoTick() { // from place to place between LOW and HIGH
    if (!play.walk || play.host) { tpPos = tpFrom = tpTo = 0, tpDone = tpLen = 0; return; }
    if (tpDone >= tpLen) {
      double to = tpTo + rng.bi() * 0.5;
      tpFrom = tpPos, tpTo = to > 1 ? 2 - to : to < -1 ? -2 - to : to, tpDone = 0, tpLen = 24 * EVERY_BEATS[clampv(play.every, 0, 5)];
    }
    tpPos = tpFrom + (tpTo - tpFrom) * ++tpDone / tpLen;
  }
  void transport(const Host &h) {
    const double bpm = bpmNow(h);
    view.bpm = (float)bpm;
    const bool locked = play.host && h.playing && h.hasPos, run = play.seq && (!play.host || h.playing), arp = play.arp && !run;
    const int mode = (run ? 3 : arp ? 2 : 0) | (P.voices > 1 ? 4 : 0);
    if (mode != lastMode && lastMode >= 0) { for (auto &v : vo) v.gate = false; stepV = -1, arpRun = false, nkept = 0; }
    lastMode = mode;
    int64_t now = lastTick; int ticks = 0;
    if (locked) {
      now = (int64_t)std::floor(h.ppq * 24.0 + 1e-6);
      if (now != lastTick) ticks = now == lastTick + 1 ? 1 : 2; // 2: it jumped
      lastTick = now;
    } else {
      lastTick = -1, tickAcc += dt * bpm / 60.0 * 24.0;
      if (tickAcc >= 1) tickAcc -= std::floor(tickAcc), ticks = 1;
    }
    if (run && !seqRun) { // a start
      seqRun = true, seqAt = -1, view.missed = 0, pat = patWant, tickCnt = 0, seqI = 0;
      tpPos = tpFrom = tpTo = 0, tpDone = tpLen = 0;
      if (locked) { place(now); if (now % 6 == 0) seqStep(bpm); }
      else tickAcc = 0, seqStep(bpm);
      if (ticks) rndTick++;
      ticks = 0;
    } else if (!run && seqRun) seqRun = false, view.seqPos = -1;
    if (!run) pat = patWant;

    const int *set = play.latch ? latchSet : stack; const int nset = play.latch ? nlatch : nstack;
    if (arp && nset && !arpRun) {
      arpRun = true, arpI = 0, tickCnt = 0;
      if (!locked) tickAcc = 0;
      arpStep(set, nset, bpm);
      if (locked) tickCnt = (int)(((now % rate()) + rate()) % rate());
      ticks = 0;
    } else if (arpRun && (!arp || !nset)) { arpRun = false; if (stepV >= 0) vo[stepV].gate = false; }
    if (ticks) {
      rndTick++, tempoTick();
      if (seqRun) {
        if (ticks == 2) { place(now); if (tickCnt == 0) seqStep(bpm); }
        else if (++tickCnt >= 6) tickCnt = 0, seqStep(bpm);
        else if (seqRat > 1 && seqNote && tickCnt % (6 / seqRat) == 0) stepStart(6.0 / seqRat, bpm), stepNote(seqNote);
      } else if (arpRun) {
        tickCnt = locked ? (int)(((now % rate()) + rate()) % rate()) : (tickCnt + 1) % rate();
        if (tickCnt == 0) arpStep(set, nset, bpm);
      }
    }
    stepAge += dt;
    if ((seqRun || arpRun) && stepV >= 0 && vo[stepV].gate && stepAge >= gateLen) vo[stepV].gate = false;
  }
  int rate() const { return RATE_TICKS[clampv(play.arpRate, 0, 5)]; }
  void place(int64_t t) { // the step that belongs to this place in the song
    const Pattern &p = pats[pat];
    const int64_t s = std::max<int64_t>(0, t) / 6; const int round = p.dir == W_PING && p.len > 1 ? 2 * p.len - 2 : p.len;
    seqI = (int)(s % round), tickCnt = (int)(std::max<int64_t>(0, t) % 6), seqLen = p.len, seqRat = 1;
    if (tickCnt) seqI++; // that one has gone by
  }
  void stepStart(double ticks, double bpm) {
    const double len = ticks * 60.0 / (bpm * 24.0), g = seqRun ? withPins(C_SG, play.seqGate, 100, 5, 100) : clampv(play.arpGate, 5.f, 100.f);
    stepAge = 0, gateLen = g >= 99.5 ? 1e9 : len * g / 100.0;
  }
  void stepNote(int note) {
    if (P.voices > 1) { if (stepV >= 0) vo[stepV].gate = false; stepV = alloc(note); } else stepV = 0;
    start(stepV, note, lastVel);
  }
  void arpStep(const int *set, int n, double bpm) {
    int held[16], list[64], m = 0;
    std::copy_n(set, n, held);
    if (play.arpMode != A_ORDER) std::sort(held, held + n);
    for (int o = 0; o < clampv(play.arpOct, 1, 4); o++) for (int i = 0; i < n; i++) if (held[i] + 12 * o <= 127) list[m++] = held[i] + 12 * o;
    if (!m) return;
    int at = arpI % m;
    if (play.arpMode == A_RAND) at = rng.below(m);
    else if (play.arpMode == A_UPDN && m > 1) { const int p = 2 * m - 2, k = arpI % p; at = k < m ? k : p - k; }
    else if (play.arpMode == A_DOWN) at = m - 1 - at;
    arpI++, stepStart(rate(), bpm), stepNote(list[at]);
  }
  void seqStep(double bpm) {
    const bool lenPin = pinned(C_LE), rotPin = pinned(C_RO);
    int len = lenPin && seqI ? seqLen : pats[pat].len, dir = pats[pat].dir;
    if (seqI >= (dir == W_PING && len > 1 ? 2 * len - 2 : len)) {
      seqI = 0;
      if (pat != patWant) pat = patWant, seqAt = -1, view.missed = 0, dir = pats[pat].dir;
    }
    const Pattern &p = pats[pat];
    if (!seqI) len = clampv((int)std::lround(withPins(C_LE, (float)p.len, STEPS, 1, STEPS)), 1, STEPS);
    seqLen = len;
    if (!seqI || !rotPin) seqRot = ((p.rotate + (int)std::lround(gmd[C_RO] * 8.f)) % len + len) % len;
    int at = seqI % len;
    if (dir == W_REV) at = len - 1 - at;
    else if (dir == W_PING) at = seqI < len ? seqI : 2 * len - 2 - seqI;
    else if (dir == W_WALK) { const int r = rng.below(4); at = seqAt < 0 ? 0 : (seqAt + (r > 1 ? 1 : r ? 0 : len - 1)) % len; }
    if (rng.below(100) < (int)withPins(C_RA, (float)p.rand, 100, 0, 100)) at = rng.below(len);
    seqAt = at;
    const int step = (at + seqRot) % len, note = p.note[step];
    const bool skip = note && rng.below(100) >= (int)withPins(C_CH, (float)p.chance, 100, 0, 100);
    view.missed = (uint16_t)((view.missed & ~(1u << step)) | (uint32_t)skip << step), ghostHit |= skip;
    const bool on = note && !skip;
    seqRat = on && rng.below(100) < (int)withPins(C_RC, (float)p.ratchet, 100, 0, 100) ? 2 + rng.below(2) : 1;
    const int oct = on && rng.below(100) < (int)withPins(C_OC, (float)p.octave, 100, 0, 100) ? (rng.below(2) ? 1 : -1) : 0;
    seqNote = on ? note + (nstack ? stack[nstack - 1] - 60 : 0) + 12 * oct : 0;
    view.seqPos = step, view.skip = skip;
    stepStart(6.0 / seqRat, bpm);
    if (on) stepNote(seqNote); else if (stepV >= 0) vo[stepV].gate = false;
    seqI++;
  }
  bool pinned(int c) const { for (int r = R_FN1; r < ROWS; r++) if (P.pin[r][c]) return true; return false; }
};

static inline void loadFactory(int i, Patch &p) {
  const Factory &f = FACTORY[i]; const float *v = f.v; const uint8_t *k = f.k;
  p = Patch();
  for (int j = 0; j < 2; j++) {
    p.freq[j] = v[j], p.amt[j] = v[2 + j], p.timb[j] = v[4 + j], p.symm[j] = v[6 + j], p.wave[j] = k[j], p.to[j] = k[2 + j], p.fmode[j] = k[5 + j], p.amount[j] = v[16 + j];
    for (int m = 0; m < 3; m++) p.fn[j][m] = v[10 + 3 * j + m];
  }
  p.ring = v[8], p.open = v[9], p.glide = v[18], p.drive = v[19], p.gmode = k[4], p.trig2 = k[7], p.voices = k[8] ? 4 : 1, p.hold = k[9];
  for (int m = 0; m < 3; m++) p.rnd[m] = FACTORY_RND[i][m];
  p.rclock = (int)FACTORY_RND[i][3];
  const int *x = FACTORY_FX[i], t = x[0] < 128 ? x[0] >> 5 : x[0] - 124; // the FM-1 had one effect: here it stands in the slot of its kind
  static constexpr int KIND[10] = {-1, X_DELAY, X_REVERB, X_SHIMMER, X_CRUSH, X_PHASER, X_CHORUS, X_FLANGER, X_TAPE, X_PAN};
  static constexpr int REST[FXS] = {X_CHORUS, X_DELAY, X_REVERB};
  for (int s = 0; s < FXS; s++) { p.fx[s].type = REST[s], p.fx[s].on = 0, std::copy_n(FX_DEF[REST[s]], FXK, p.fx[s].k); }
  if (t > 0 && t < 10) {
    const int k = KIND[t], s = k >= X_REVERB ? 2 : k >= X_DELAY ? 1 : 0; FxSet &e = p.fx[s]; const float a = (float)x[1] / 1.27f, b = (float)x[2] / 1.27f, m = (float)x[3] / 1.27f;
    e.on = 1, e.type = k, std::copy_n(FX_DEF[k], FXK, e.k), e.k[4] = k >= X_DELAY ? m * 0.55f : k == X_CRUSH ? m : m * 0.5f;
    if (k == X_REVERB) e.k[0] = 25 + b * 0.45f, e.k[2] = a * 0.6f; else if (k == X_SHIMMER) e.k[0] = 25 + b * 0.5f, e.k[5] = 25 + a * 0.4f; else if (k == X_DELAY || k == X_TAPE) { static constexpr int AT[10] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 10}; e.k[0] = ((float)AT[x[1] * 10 >> 7] + 0.5f) * 100.f / TIMES, e.k[1] = b * 0.8f; }
    else if (k == X_CRUSH) e.k[0] = a, e.k[1] = b; else if (k == X_PHASER || k == X_FLANGER) e.k[0] = a, e.k[2] = 50 + b * 0.45f; else e.k[0] = a, e.k[1] = b;
  }
  for (int n = 0; n < f.n; n++) p.pin[f.pins[n].r][f.pins[n].c] = f.pins[n].d;
}
constexpr int FACTORIES = 16;
} // namespace lj
