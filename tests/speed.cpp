// how long a voice's work and the screen's take
#include "../plugin/Editor.h"
#include <chrono>
using namespace juce; using Clock = std::chrono::steady_clock;
static double ms(Clock::time_point a) { return std::chrono::duration<double, std::milli>(Clock::now() - a).count(); }
int main() {
  ScopedJuceInitialiser_GUI gui; Processor p; AudioBuffer<float> b(2, 256); MidiBuffer none;
  auto play = [&](double sec) { for (int i = 0; i < sec * 48000 / 256; i++) none.clear(), p.processBlock(b, none); };
  for (int q : {1, 2}) for (int v : {0, 2, 3}) { p.loadPreset(5), p.set("quality", (float)q), p.set("voices", (float)v), p.set("fx1on", 1), p.set("fx2on", 1), p.set("fx3on", 1), p.prepareToPlay(48000, 256); MidiBuffer m; for (int i = 0; i < 8; i++) m.addEvent(MidiMessage::noteOn(1, 48 + i * 3, (uint8)100), 0); p.processBlock(b, m); play(0.2); const auto t = Clock::now(); play(2); printf("audio x%d voices %d + 3 fx: %.1f%% of a core\n", 4 << q, v ? 1 << v : 1, ms(t) / 20); }
  p.set("quality", 1), p.prepareToPlay(48000, 256);
  for (int pre : {0, 12, 5}) { p.loadPreset(pre); p.set("open", 100); MidiBuffer m; m.addEvent(MidiMessage::noteOn(1, 60, (uint8)100), 0); p.processBlock(b, m); play(0.5);
    std::unique_ptr<AudioProcessorEditor> e(p.createEditor()); auto *ed = dynamic_cast<Editor *>(e.get()); ed->setSize(Editor::W, Editor::H); for (int i = 0; i < 20; i++) none.clear(), p.processBlock(b, none), ed->tick(); double a = 0, d = 0; auto t0 = Clock::now(); for (int i = 0; i < 40; i++) { for (int k = 0; k < 6; k++) none.clear(), p.processBlock(b, none); auto t = Clock::now(); ed->tick(); a += ms(t); t = Clock::now(); (void)ed->createComponentSnapshot(ed->getLocalBounds(), true, 2.f); d += ms(t); } double q = 0; for (int s = 0; s < 2; s++) { p.screen = s; ui::Screen sc(p, 408, 350); t0 = Clock::now(); for (int i = 0; i < 20; i++) { for (int k = 0; k < 6; k++) none.clear(), p.processBlock(b, none); sc.frame(); } q = ms(t0) / 20; printf("  the big screen, on its own thread, %s: %.1f ms\n", s ? "HOME" : "SCOPE", q); } printf("screen, sound %d: tick %.1f ms, all of it drawn at 2x %.1f ms\n", pre, a / 40, d / 40); }
}
