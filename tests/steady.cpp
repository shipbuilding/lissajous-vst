#include "../core/dsp.h"
#include <cstdio>
#include <cstdlib>
using namespace lj; // fs os hz ratio ab ba timb waveA waveB to file
int main(int, char **v) { const int fs = atoi(v[1]), os = atoi(v[2]), N = 65536; const long k0 = (long)(atof(v[3]) * N / fs) | 1; const double inner = (double)fs * os;
  auto depth = [](double a) { return (float)((a * 200 + a * a * 1.2) / 32768); }; const double hz = (double)k0 * fs / N, ra = atof(v[4]);
  const float keep = (float)clampv(698.2 / (hz * std::max(1.0, ra)), 0.2747, 1.0);
  Osc k; k.inc[1] = hz / inner, k.inc[0] = k.inc[1] * ra; k.d[0][3] = depth(atof(v[5])) * keep, k.d[1][0] = depth(atof(v[6])) * keep, k.timb[1] = (float)atof(v[7]) * 0.0378418f;
  Kind q; q.wave[0] = (uint8_t)atoi(v[8]), q.wave[1] = (uint8_t)atoi(v[9]), q.to[1] = (uint8_t)atoi(v[10]);
  Down d; d.make(os); Duo du; std::vector<float> a((size_t)(64 * os)), b(a); FILE *f = fopen(v[11], "wb");
  for (int i = 0; i < N * 2; i += 64) { duoRun(du, k, k, q, backCoeff(inner), 64 * os, a.data(), b.data()); d.run(b.data(), 64); if (i >= N) fwrite(b.data(), 4, 64, f); }
  fclose(f); printf("%ld\n", k0); }
