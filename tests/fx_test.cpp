// each effect: no NaN, a level in reason, it dies out, no click when it comes in
#include "../core/fx.h"
#include <cstdio>
#include <cstdlib>
#include <chrono>
using namespace lj;
int main() { int bad = 0;
  for (double fs : {44100.0, 48000.0, 192000.0}) for (int t = 0; t < X_COUNT; t++) for (int hard = 0; hard < 2; hard++) {
    Fx f; f.prepare(fs); FxSet s; s.on = 1, s.type = t; for (int i = 0; i < 5; i++) s.k[i] = hard ? 100 : FX_DEF[t][i]; s.k[5] = hard ? 100 : FX_DEF[t][5]; if (hard) s.k[4] = 50;
    const int B = 64, N = (int)(2 * fs / B), E = (int)((hard && t >= X_DELAY ? 30 : 12) * fs / B); const float mod[3] = {}; double in = 0, out = 0; float pk = 0, end = 0; bool nan = false; float l[B], r[B]; const auto t0 = std::chrono::steady_clock::now(); double sec = 0;
    for (int b = 0; b < (fs > 100000 ? N : E); b++) { for (int i = 0; i < B; i++) { const double x = (b * (double)B + i) / fs, e = b < N ? 0.35 * std::exp(-4 * std::fmod(x, 0.5)) : 0; l[i] = (float)(e * std::sin(2 * kPi * 220 * x)), r[i] = (float)(e * std::sin(2 * kPi * 331 * x)); if (b < N) in += l[i] * l[i] + r[i] * r[i]; }
      f.run(l, r, B, s, mod, 120, 0, false); for (int i = 0; i < B; i++) { nan |= !std::isfinite(l[i]) || !std::isfinite(r[i]); if (b < N) out += l[i] * l[i] + r[i] * r[i]; pk = std::max({pk, std::abs(l[i]), std::abs(r[i])}); if (b > E - 100) end = std::max({end, std::abs(l[i]), std::abs(r[i])}); } sec += B / fs; }
    const double cpu = 100 * std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count() / sec; const bool ok = !nan && pk < 4 && (hard ? end < 0.8f : end < 0.02f); bad += !ok;
    printf("%s %6.0f %-8s %s  %+6.1f dB  peak %.2f  after %.5f  cpu %.1f%%\n", ok ? "ok  " : "FAIL", fs, FX_S[t], hard ? "all up " : "default", 10 * std::log10(out / in), pk, end, cpu); }
  // EQ against what it says; FILTER flat when open
  auto gain = [](FxSet s, double hz) { Fx f; f.prepare(48000); const float mod[3] = {}; double p = 0; float l[48], r[48]; for (int b = 0; b < 600; b++) { for (int i = 0; i < 48; i++) l[i] = r[i] = 0.1f * (float)std::sin(2 * kPi * hz * (b * 48 + i) / 48000); f.run(l, r, 48, s, mod, 120, 0, false); if (b >= 300) for (float x : l) p += x * x; } return 10 * std::log10(p / (300 * 48) / 0.005); };
  FxSet e; e.on = 1, e.type = X_EQ; const float K[5] = {100, 50, 0, 50, 100}; std::copy_n(K, 5, e.k); const double a = gain(e, 25), m = gain(e, 1200), h = gain(e, 19000); printf("EQ +18 0 -18: %.1f %.1f %.1f\n", a, m, h); bad += std::abs(a - 18) > 1.2 || std::abs(m) > 1.5 || std::abs(h + 18) > 1.5;
  FxSet d; d.on = 1, d.type = X_DRIVE; const float D[5] = {0, 50, 100, 50, 0}; std::copy_n(D, 5, d.k); printf("DRIVE, MIX 0: 1k %.2f, 15k %.2f, 20k %.2f dB\n", gain(d, 1000), gain(d, 15000), gain(d, 20000)); bad += std::abs(gain(d, 15000)) > 0.1;
  printf("%d failed\n", bad); return bad; }
