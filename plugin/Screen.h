// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 oasi instruments
// The big screen is drawn on a thread of its own, so that the window never waits for it. SCOPE: a beam with a slow glow. HOME: the FM-1's:
// two phase circles, every route between them, and what comes out on a ruler of frequencies
#pragma once
#include "Processor.h"
namespace ui {
class Screen : private juce::Thread {
 public:
  Screen(Processor &, int w, int h); ~Screen() override { stopThread(2000); }
  bool take(juce::Image &); // a new picture, if there is one
  void shown(bool b) { if (b && !isThreadRunning()) startThread(Priority::low); else if (!b) signalThreadShouldExit(); }
  static constexpr float LOW = 82, TOP = 24, ZOOM = 2; double cost = 0; // ms a picture
  void frame(); // (tests)
 private:
  void run() override; void scope(juce::Graphics &); void home(juce::Graphics &); void beam(juce::Rectangle<int>); void grid(juce::Graphics &, juce::Rectangle<float>, int, int);
  Processor &pr; const int W, H; juce::Image back, done; juce::CriticalSection lock; bool fresh = false; std::vector<float> light, glow, glow2; int lw = 0, lh = 0, seen = 0; juce::Image tube; double drift = 0;
};
} // namespace ui
