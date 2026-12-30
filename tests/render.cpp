// render a preset to raw floats: preset rate os seconds hold note file [seq pattern]
#include "../core/engine.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
int main(int c, char **v) {
  using namespace lj; Engine e; const int fs = atoi(v[2]); loadFactory(atoi(v[1]), e.P);
  e.prepare(fs, atoi(v[3])); const int n = (int)(atof(v[4]) * fs), off = (int)(atof(v[5]) * fs); std::vector<float> l((size_t)n), r(l);
  if (c > 8) e.play.seq = true, e.play.host = false, e.patWant = atoi(v[8]);
  auto t = std::chrono::steady_clock::now();
  if (c <= 8) e.noteOn(atoi(v[6]), 100);
  for (int i = 0; i < n; i += 128) { if (i <= off && off < i + 128) e.noteOff(atoi(v[6])); e.render(&l[(size_t)i], &r[(size_t)i], std::min(128, n - i), Host()); }
  const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count();
  float pk = 0; bool bad = false; for (float x : l) pk = std::max(pk, std::abs(x)), bad |= !std::isfinite(x);
  printf("%-12s peak %.3f cpu %.1f%% latency %.1f%s\n", FACTORY[atoi(v[1])].name, pk, 100 * s / atof(v[4]), e.latency(), bad ? " NAN" : "");
  FILE *f = fopen(v[7], "wb"); for (int i = 0; i < n; i++) { float a[2] = {l[(size_t)i], r[(size_t)i]}; fwrite(a, 4, 2, f); } fclose(f);
}
