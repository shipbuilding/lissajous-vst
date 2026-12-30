// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 oasi instruments
#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "../core/dice.h"

class Processor : public juce::AudioProcessor, private juce::AsyncUpdater, private juce::AudioProcessorValueTreeState::Listener {
 public:
  Processor();
  ~Processor() override { for (auto *q : {"quality", "fx1on", "fx2on", "fx3on", "fx1type", "fx2type", "fx3type"}) ap.removeParameterListener(q, this); cancelPendingUpdate(); }
  void prepareToPlay(double, int) override;
  void releaseResources() override {}
  bool isBusesLayoutSupported(const BusesLayout &l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
  void processBlock(juce::AudioBuffer<float> &, juce::MidiBuffer &) override;
  juce::AudioProcessorEditor *createEditor() override;
  bool hasEditor() const override { return true; }
  const juce::String getName() const override { return "LISSAJOUS"; }
  bool acceptsMidi() const override { return true; }
  bool producesMidi() const override { return false; }
  double getTailLengthSeconds() const override { return 8; }
  int getNumPrograms() override { return 1; }
  int getCurrentProgram() override { return 0; }
  void setCurrentProgram(int) override {}
  const juce::String getProgramName(int) override { return {}; }
  void changeProgramName(int, const juce::String &) override {}
  void getStateInformation(juce::MemoryBlock &) override;
  void setStateInformation(const void *, int) override;

  // ---- for the screen (message thread)
  void loadPreset(int i);
  lj::Patch patchNow() const;               // the knobs and the pins
  void setPatch(const lj::Patch &);          // onto the parameters
  void throwDice(int what, int by);          // by 0: back to where it began
  void throwPins(int face, int by);
  void clearPins(int face);
  void setFxType(int slot, int type);
  int pin(int r, int c) const { return pins[r][c].load(std::memory_order_relaxed); }
  void setPin(int r, int c, int v) { pins[r][c].store((int8_t)v, std::memory_order_relaxed); }
  lj::Pattern pattern(int i) { const juce::SpinLock::ScopedLockType g(patLock); return pats[i]; }
  void setPattern(int i, const lj::Pattern &p) { const juce::SpinLock::ScopedLockType g(patLock); pats[i] = p, patsNew = true; }
  void set(const juce::String &id, float v); // a real value
  float get(const char *id) const { return ap.getRawParameterValue(id)->load(); }
  std::unique_ptr<juce::XmlElement> toXml();
  void fromXml(const juce::XmlElement &);

  juce::AudioProcessorValueTreeState ap;
  juce::MidiKeyboardState keys;
  lj::Engine engine; // the screen reads engine.view only
  lj::Dice dice;
  int preset = 0; juce::String presetName;
  std::atomic<int> screen{0}, chance{0}; // SCOPE or HOME; which of FLUX, STEP, BELL is looked at
  void rethrow() { diceSync(); setPatch(dice.go()); diceOut = patchNow(); }
  std::atomic<bool> rec{false}; // step recording: the notes played go to the screen
  bool recPop(int &n) { bool got = false; recQ.read(1).forEach([&](int i) { n = recN[i], got = true; }); return got; }

 private:
  static juce::AudioProcessorValueTreeState::ParameterLayout layout();
  void parameterChanged(const juce::String &, float) override { triggerAsyncUpdate(); }
  void handleAsyncUpdate() override;
  void diceSync();
  std::atomic<int8_t> pins[lj::ROWS][lj::COLS];
  lj::Pattern pats[lj::PATS]; juce::SpinLock patLock; bool patsNew = true;
  lj::Patch diceOut; bool diced = false;
  juce::AbstractFifo recQ{64}; int recN[64] = {};
  std::atomic<float> cc74{-1}, cc71{-1};
  double rate = 48000, coreLatency = 0, driveLatency = 0; int os = 8;
  juce::SmoothedValue<float> out;
  struct Raw { std::atomic<float> *freq[2], *amt[2], *timb[2], *skew[2], *wave[2], *to[2], *gmode, *ring, *open, *fn[2][3], *fmode[2], *amount[2], *trig2, *rnd[3], *clock, *voices, *glide, *drive, *hold, *out,
      *seq, *arp, *latch, *arpmode, *arprate, *arpoct, *arpgate, *seqgate, *sync, *tempo, *low, *high, *walk, *every, *pattern, *fx[lj::FXS][8]; } raw;
  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Processor)
};
