// SHIMMER: PITCH is what it says, and the tail dies out at every PITCH. GLIDE: also with 2 to 8 voices
#include "../core/engine.h"
#include <cstdio>
using namespace lj;
static double power(const std::vector<float> &v, double hz, double fs) { double a = 0, b = 0; for (size_t i = 0; i < v.size(); i++) { const double w = 0.5 - 0.5 * std::cos(2 * kPi * (double)i / (double)v.size()), p = 2 * kPi * hz * (double)i / fs; a += v[i] * w * std::cos(p), b += v[i] * w * std::sin(p); } return 10 * std::log10((a * a + b * b) / (double)v.size() + 1e-20); }
int main() { int bad = 0; const double fs = 48000;
  for (int st : {-12, -5, -1, 0, 1, 7, 12, 19, 24}) for (int full = 0; full < 2; full++) {
    Fx f; f.prepare(fs); FxSet s; s.on = 1, s.type = X_SHIMMER; std::copy_n(FX_DEF[X_SHIMMER], FXK, s.k); s.k[2] = (float)((st + 12) / 0.36), s.k[4] = 100; if (full) s.k[5] = 100;
    const float mod[3] = {}; float l[48], r[48], early = 0, late = 0; std::vector<float> cut; const double hz = 500, to = hz * std::exp2(st / 12.0);
    for (int b = 0; b < 20000; b++) { for (int i = 0; i < 48; i++) l[i] = r[i] = b < 3000 ? 0.2f * (float)std::sin(2 * kPi * hz * (b * 48 + i) / fs) : 0; f.run(l, r, 48, s, mod, 120, 0, false); for (float x : l) { if (b >= 2000 && b < 3000) cut.push_back(x); if (b >= 3000 && b < 3500) early = std::max(early, std::abs(x)); if (b >= 19000) late = std::max(late, std::abs(x)); } }
    const double at = power(cut, to, fs), off = std::max(power(cut, to * std::exp2(1 / 24.0), fs), power(cut, to * std::exp2(-1 / 24.0), fs)); const float fall = 20 * std::log10(late / early + 1e-9f); const bool ok = fxm::semis(s.k[2]) == st && at > off + 9 && (fall < -20); bad += !ok;
    printf("%s PITCH %+3d AMOUNT %3.0f: there %.0f dB, a quarter tone off %.0f dB, 16 s later %.0f dB\n", ok ? "ok  " : "FAIL", st, s.k[5], at, off, fall); }
  for (int voices : {1, 2, 4, 8}) {
    Engine e; e.prepare(fs, 4); e.P.voices = voices, e.P.glide = 80, e.P.freq[0] = e.P.freq[1] = 60, e.P.pin[R_FN1][C_GT] = 100, e.P.fmode[0] = M_HOLD; float l[480], r[480]; Host h; auto run = [&](int ms) { for (int i = 0; i < ms / 10; i++) e.render(l, r, 480, h); };
    e.noteOn(48, 100), run(500); const double a = e.view.hz[0]; if (voices > 1) e.noteOff(48); e.noteOn(72, 100), run(30); const double b = e.view.hz[0]; run(2500); const double c = e.view.hz[0];
    const bool ok = std::abs(a / noteHz(48) - 1) < 0.01 && b > a * 1.02 && b < noteHz(72) * 0.8 && std::abs(c / noteHz(72) - 1) < 0.01; bad += !ok; printf("%s GLIDE, %d voices: %.1f, after 30 ms %.1f, at last %.1f Hz\n", ok ? "ok  " : "FAIL", voices, a, b, c); }
  printf("%d failed\n", bad); return bad; }
