// four side by side against one by one
#include "../core/quad.h"
#include <cstdio>
#include <vector>
using namespace lj;
int main() { int bad = 0; double worst = -300; // with a way back, an edge that falls a hair apart grows (it is chaos): there only the first block is held against it
  for (int loop = 0; loop < 2; loop++) for (int w = 0; w < 256; w++) { Kind q; q.wave[0] = w >> 6, q.to[0] = w >> 4 & 3, q.wave[1] = w >> 2 & 3, q.to[1] = w & 3; const double fs = 384000; const float bk = backCoeff(fs); Duo a[4], b[4]; Osc from[4], to[4]; double err = 0, sum = 0;
    for (int l = 0; l < 4; l++) { Osc &o = from[l]; const double hz = 110 * (l + 1); o.inc[0] = std::round(hz * 1.5 / fs * 4294967296.0) / 4294967296.0, o.inc[1] = std::round(hz / fs * 4294967296.0) / 4294967296.0; o.timb[0] = 0.3f * l, o.timb[1] = 0.8f, o.symm[1] = 0.1f * l, o.d[0][3] = 0.15f, o.d[1][0] = loop * 0.05f * l, o.d[0][4] = l & 1 ? 0.5f : 0, o.d[1][2] = loop * 0.1f; to[l] = o; to[l].timb[1] = 1.1f; }
    Duo *d[4]; const Osc *f[4], *t[4]; for (int l = 0; l < 4; l++) d[l] = &a[l], f[l] = &from[l], t[l] = &to[l];
    std::vector<quad::V> qa(128), qb(128); std::vector<float> x(128), y(128);
    for (int k = 0; k < (loop ? 1 : 20); k++) { const auto *const *F = k & 1 ? t : f, *const *T = k & 1 ? f : t; quadRun(d, F, T, q, bk, 128, qa.data(), qb.data()); for (int l = 0; l < 4; l++) { duoRun(b[l], *F[l], *T[l], q, bk, 128, x.data(), y.data()); for (int i = 0; i < 128; i++) { const double e = qb[i][l] - y[i]; err += e * e, sum += y[i] * y[i]; } } }
    const double dbs = 10 * std::log10(err / sum + 1e-30); worst = std::max(worst, dbs); if (!(dbs < -80)) bad++, printf("%d%d %d%d: %.0f dB\n", q.wave[0], q.to[0], q.wave[1], q.to[1], dbs); }
  printf("2 x 256 kinds, the difference at most %.0f dB; %d failed\n", worst, bad); return bad; }
