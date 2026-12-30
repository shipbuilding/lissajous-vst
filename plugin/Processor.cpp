// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 oasi instruments
#include "Processor.h"
#include "Editor.h"
using namespace juce;
namespace {
const int VOICE_N[4] = {1, 2, 4, 8};
String hzText(float n) { const double h = lj::noteHz(n); return h < 10 ? String(h, 2) + " Hz" : h < 1000 ? String(h, 1) + " Hz" : String(h / 1000, 2) + " kHz"; }
String msText(float p) { const double s = lj::timeOf(p) * 1000; return s < 10 ? String(s, 1) + " ms" : s < 1000 ? String(roundToInt(s)) + " ms" : String(s / 1000, 2) + " s"; }
} // namespace

AudioProcessorValueTreeState::ParameterLayout Processor::layout() {
  AudioProcessorValueTreeState::ParameterLayout l;
  auto num = [&l](const char *id, const char *name, float lo, float hi, float def, float step = 0, std::function<String(float)> text = {}) {
    AudioParameterFloatAttributes a;
    if (text) a = a.withStringFromValueFunction([text](float v, int) { return text(v); });
    else a = a.withStringFromValueFunction([](float v, int) { return String(roundToInt(v)); });
    l.add(std::make_unique<AudioParameterFloat>(ParameterID(id, 1), name, NormalisableRange<float>(lo, hi, step), def, a));
  };
  auto pick = [&l](const char *id, const char *name, StringArray s, int def) { l.add(std::make_unique<AudioParameterChoice>(ParameterID(id, 1), name, s, def)); };
  auto flag = [&l](const char *id, const char *name, bool def) { l.add(std::make_unique<AudioParameterBool>(ParameterID(id, 1), name, def)); };
  num("afreq", "A Freq", -48, 120, 60, 0, hzText), num("bfreq", "B Freq", -48, 120, 48, 0, hzText);
  num("ab", "A>B", 0, 100, 0), num("ba", "B>A", 0, 100, 0);
  const StringArray waves{"SIN", "TRI", "SAW", "SQU"}, ways{"FOLD", "FLD2", "SAW", "SQU"}, modes{"ONCE", "HOLD", "CYCLE"};
  pick("awave", "A Wave", waves, 0), num("atimb", "A Timbre", 0, 100, 0), pick("ato", "A To", ways, 0), num("askew", "A Skew", 0, 100, 0);
  pick("bwave", "B Wave", waves, 0), num("btimb", "B Timbre", 0, 100, 0), pick("bto", "B To", ways, 0), num("bskew", "B Skew", 0, 100, 0);
  pick("gmode", "Gate Mode", {"LPG", "VCA", "LPF"}, 0), num("ring", "Ring", 0, 100, 40), num("open", "Gate Open", 0, 100, 0);
  num("f1rise", "Func 1 Rise", 0, 127, 6, 0, msText), num("f1fall", "Func 1 Fall", 0, 127, 80, 0, msText), num("f1curve", "Func 1 Curve", 0, 100, 35), pick("f1mode", "Func 1 Mode", modes, 1);
  num("f2rise", "Func 2 Rise", 0, 127, 40, 0, msText), num("f2fall", "Func 2 Fall", 0, 127, 70, 0, msText), num("f2curve", "Func 2 Curve", 0, 100, 50), pick("f2mode", "Func 2 Mode", modes, 0);
  num("amt1", "Logic Amt 1", -100, 100, 100), num("amt2", "Logic Amt 2", -100, 100, 100), pick("trig2", "Trig 2", {"KEY", "EOR", "EOC"}, 0);
  num("rate", "Random Rate", 0, 127, 50, 0, [](float v) { const double h = lj::noteHz(v * 119.0 / 127.0) / 256; return String(h, h < 1 ? 2 : 1) + " Hz"; });
  num("steps", "Random Steps", 2, 16, 5, 1), num("spread", "Random Spread", 0, 100, 50), pick("clock", "Random Clock", {"KEY", "BEAT", "16TH", "EOC", "FREE"}, 0);
  pick("voices", "Voices", {"MONO", "2", "4", "8"}, 0), num("glide", "Glide", 0, 127, 0), num("drive", "Drive", 0, 127, 0), flag("hold", "Hold", false);
  num("out", "Output", -36, 12, 0, 0, [](float v) { return String(v, 1) + " dB"; }), pick("quality", "Quality", {"x4", "x8", "x16"}, 1);
  flag("seq", "Seq", false), flag("arp", "Arp", false), flag("latch", "Arp Latch", false);
  pick("arpmode", "Arp Mode", {"UP", "DOWN", "UPDN", "RAND", "ORDER"}, 0), pick("arprate", "Arp Rate", {"1/4", "1/8", "1/8T", "1/16", "16T", "1/32"}, 3), pick("arpoct", "Arp Octaves", {"1", "2", "3", "4"}, 0);
  num("arpgate", "Arp Gate", 5, 100, 65), num("seqgate", "Seq Gate", 5, 100, 65);
  pick("sync", "Tempo Source", {"HOST", "OWN"}, 0), num("tempo", "Tempo", 40, 240, 120, 0, [](float v) { return String(v, 1); });
  num("low", "Tempo Low", 0, 100, 10), num("high", "Tempo High", 0, 100, 10), flag("walk", "Tempo Walk", false), pick("every", "Walk Every", {"1 BEAT", "2 BEAT", "1 BAR", "2 BAR", "4 BAR", "8 BAR"}, 2);
  num("pattern", "Pattern", 1, 16, 1, 1);
  StringArray fx; for (auto *s : lj::FX_S) fx.add(s);
  static const char *IDS[lj::FXS][7] = {{"fx1on", "fx1type", "fx1a", "fx1b", "fx1c", "fx1d", "fx1mix"}, {"fx2on", "fx2type", "fx2a", "fx2b", "fx2c", "fx2d", "fx2mix"}, {"fx3on", "fx3type", "fx3a", "fx3b", "fx3c", "fx3d", "fx3mix"}};
  static const char *N[7] = {" On", " Type", " Knob 1", " Knob 2", " Knob 3", " Knob 4", " Mix"}; const int T[lj::FXS] = {lj::X_CHORUS, lj::X_DELAY, lj::X_REVERB};
  for (int s = 0; s < lj::FXS; s++) for (int k = 0; k < 7; k++) { const String name = "FX " + String(s + 1) + N[k]; if (k == 0) flag(IDS[s][k], name.toRawUTF8(), false); else if (k == 1) pick(IDS[s][k], name.toRawUTF8(), fx, T[s]); else num(IDS[s][k], name.toRawUTF8(), 0, 100, lj::FX_DEF[T[s]][k - 2]); }
  for (int s = 0; s < lj::FXS; s++) l.add(std::make_unique<AudioParameterFloat>(ParameterID("fx" + String(s + 1) + "e", 2), "FX " + String(s + 1) + " Amount", NormalisableRange<float>(0, 100), 45.f, AudioParameterFloatAttributes().withStringFromValueFunction([](float v, int) { return String(roundToInt(v)); })));
  return l;
}

Processor::Processor() : AudioProcessor(BusesProperties().withOutput("Output", AudioChannelSet::stereo(), true)), ap(*this, nullptr, "LISSAJOUS", layout()) {
  auto p = [this](const String &id) { auto *v = ap.getRawParameterValue(id); jassert(v); return v; };
  for (int i = 0; i < 2; i++) {
    const String o = i ? "b" : "a", f = i ? "f2" : "f1", n = i ? "2" : "1";
    raw.freq[i] = p(o + "freq"), raw.timb[i] = p(o + "timb"), raw.skew[i] = p(o + "skew"), raw.wave[i] = p(o + "wave"), raw.to[i] = p(o + "to"), raw.amt[i] = p(i ? "ba" : "ab");
    raw.fn[i][0] = p(f + "rise"), raw.fn[i][1] = p(f + "fall"), raw.fn[i][2] = p(f + "curve"), raw.fmode[i] = p(f + "mode"), raw.amount[i] = p("amt" + n);
  }
  raw.gmode = p("gmode"), raw.ring = p("ring"), raw.open = p("open"), raw.trig2 = p("trig2"), raw.rnd[0] = p("rate"), raw.rnd[1] = p("steps"), raw.rnd[2] = p("spread"), raw.clock = p("clock");
  raw.voices = p("voices"), raw.glide = p("glide"), raw.drive = p("drive"), raw.hold = p("hold"), raw.out = p("out"), raw.seq = p("seq"), raw.arp = p("arp"), raw.latch = p("latch");
  raw.arpmode = p("arpmode"), raw.arprate = p("arprate"), raw.arpoct = p("arpoct"), raw.arpgate = p("arpgate"), raw.seqgate = p("seqgate"), raw.sync = p("sync"), raw.tempo = p("tempo");
  raw.low = p("low"), raw.high = p("high"), raw.walk = p("walk"), raw.every = p("every"), raw.pattern = p("pattern");
  for (int s = 0; s < lj::FXS; s++) { int k = 0; for (auto *e : {"on", "type", "a", "b", "c", "d", "mix", "e"}) raw.fx[s][k++] = p("fx" + String(s + 1) + e); }
  for (int i = 0; i < lj::PATS; i++) pats[i] = lj::PATTERNS[i];
  for (auto &r : pins) for (auto &c : r) c = 0;
  loadPreset(0);
  if (wrapperType == wrapperType_Standalone) set("sync", 1); // no host to follow
  for (auto *q : {"quality", "fx1on", "fx2on", "fx3on", "fx1type", "fx2type", "fx3type"}) ap.addParameterListener(q, this);
}

lj::Patch Processor::patchNow() const {
  lj::Patch p; auto i = [](const std::atomic<float> *a) { return roundToInt(a->load(std::memory_order_relaxed)); }; auto f = [](const std::atomic<float> *a) { return a->load(std::memory_order_relaxed); };
  for (int j = 0; j < 2; j++) {
    p.freq[j] = f(raw.freq[j]), p.amt[j] = f(raw.amt[j]), p.timb[j] = f(raw.timb[j]), p.symm[j] = f(raw.skew[j]), p.wave[j] = i(raw.wave[j]), p.to[j] = i(raw.to[j]), p.fmode[j] = i(raw.fmode[j]), p.amount[j] = f(raw.amount[j]);
    for (int m = 0; m < 3; m++) p.fn[j][m] = f(raw.fn[j][m]);
  }
  p.gmode = i(raw.gmode), p.ring = f(raw.ring), p.open = f(raw.open), p.trig2 = i(raw.trig2), p.rclock = i(raw.clock), p.voices = VOICE_N[jlimit(0, 3, i(raw.voices))], p.glide = f(raw.glide), p.drive = f(raw.drive), p.hold = i(raw.hold);
  for (int m = 0; m < 3; m++) p.rnd[m] = f(raw.rnd[m]);
  for (int s = 0; s < lj::FXS; s++) { p.fx[s].on = i(raw.fx[s][0]), p.fx[s].type = jlimit(0, lj::X_COUNT - 1, i(raw.fx[s][1])); for (int k = 0; k < lj::FXK; k++) p.fx[s].k[k] = f(raw.fx[s][2 + k]); }
  for (int r = 0; r < lj::ROWS; r++) for (int c = 0; c < lj::COLS; c++) p.pin[r][c] = pins[r][c].load(std::memory_order_relaxed);
  return p;
}

void Processor::set(const String &id, float v) { if (auto *p = ap.getParameter(id)) { const float n = p->convertTo0to1(v); if (n != p->getValue()) p->beginChangeGesture(), p->setValueNotifyingHost(n), p->endChangeGesture(); } }

void Processor::setPatch(const lj::Patch &p) {
  for (int j = 0; j < 2; j++) {
    const String o = j ? "b" : "a", f = j ? "f2" : "f1";
    set(o + "freq", p.freq[j]), set(j ? "ba" : "ab", p.amt[j]), set(o + "timb", p.timb[j]), set(o + "skew", p.symm[j]), set(o + "wave", (float)p.wave[j]), set(o + "to", (float)p.to[j]);
    set(f + "rise", p.fn[j][0]), set(f + "fall", p.fn[j][1]), set(f + "curve", p.fn[j][2]), set(f + "mode", (float)p.fmode[j]), set(j ? "amt2" : "amt1", p.amount[j]);
  }
  set("gmode", (float)p.gmode), set("ring", p.ring), set("open", p.open), set("trig2", (float)p.trig2), set("rate", p.rnd[0]), set("steps", p.rnd[1]), set("spread", p.rnd[2]), set("clock", (float)p.rclock);
  set("voices", p.voices > 4 ? 3.f : p.voices > 2 ? 2.f : p.voices > 1 ? 1.f : 0.f), set("glide", p.glide), set("drive", p.drive), set("hold", (float)p.hold);
  for (int s = 0; s < lj::FXS; s++) { const String x = "fx" + String(s + 1); set(x + "on", (float)p.fx[s].on), set(x + "type", (float)p.fx[s].type); int k = 0; for (auto *e : {"a", "b", "c", "d", "mix", "e"}) set(x + e, p.fx[s].k[k++]); }
  for (int r = 0; r < lj::ROWS; r++) for (int c = 0; c < lj::COLS; c++) setPin(r, c, p.pin[r][c]);
}
void Processor::setFxType(int s, int t) { const String x = "fx" + String(s + 1); set(x + "type", (float)t); int k = 0; for (auto *e : {"a", "b", "c", "d", "mix", "e"}) set(x + e, lj::FX_DEF[t][k++]); }
void Processor::loadPreset(int i) { preset = i, presetName = lj::FACTORY[i].name; lj::Patch p; lj::loadFactory(i, p); setPatch(p); }

static bool sameSound(const lj::Patch &a, const lj::Patch &b) {
  auto near = [](float x, float y) { return std::abs(x - y) < 0.01f; }; bool ok = a.trig2 == b.trig2 && a.rclock == b.rclock && a.gmode == b.gmode;
  for (int j = 0; j < 2; j++) {
    ok &= near(a.freq[j], b.freq[j]) && near(a.amt[j], b.amt[j]) && near(a.timb[j], b.timb[j]) && near(a.symm[j], b.symm[j]) && a.wave[j] == b.wave[j] && a.to[j] == b.to[j] && a.fmode[j] == b.fmode[j] && near(a.amount[j], b.amount[j]);
    for (int m = 0; m < 3; m++) ok &= near(a.fn[j][m], b.fn[j][m]);
  }
  for (int m = 0; m < 3; m++) ok &= near(a.rnd[m], b.rnd[m]);
  return ok && std::memcmp(a.pin, b.pin, sizeof a.pin) == 0;
}
void Processor::diceSync() { const auto now = patchNow(); if (!diced || !sameSound(now, diceOut)) dice.begin(now, (uint32_t)Random::getSystemRandom().nextInt()), diced = true; }
void Processor::throwDice(int what, int by) { diceSync(); dice.n[what] = by ? jmax(0, dice.n[what] + by) : 0; setPatch(dice.go()); diceOut = patchNow(); }
void Processor::throwPins(int face, int by) { diceSync(); dice.pn[face] = by ? jmax(0, dice.pn[face] + by) : 0; setPatch(dice.go()); diceOut = patchNow(); }
void Processor::clearPins(int face) { for (int r = 0; r < lj::ROWS; r++) for (int c = 0; c < lj::COLS; c++) if ((!face || lj::faceOf(c) == face - 1) && c != lj::C_GT) setPin(r, c, 0); }

void Processor::prepareToPlay(double sr, int) {
  rate = sr, os = 4 << roundToInt(get("quality"));
  while (os > 1 && rate * os > 900000) os /= 2; // enough
  { const SpinLock::ScopedLockType g(patLock); patsNew = true; }
  engine.P = patchNow(), engine.prepare(sr, os); { lj::Patch none; coreLatency = engine.latencyOf(none), none.fx[0].on = 1, none.fx[0].type = lj::X_DRIVE, driveLatency = engine.latencyOf(none) - coreLatency; } setLatencySamples(roundToInt(engine.latency())), out.reset(sr, 0.02), out.setCurrentAndTargetValue(Decibels::decibelsToGain(get("out")));
}
void Processor::handleAsyncUpdate() {
  const float a = cc74.exchange(-1), b = cc71.exchange(-1);
  if (a >= 0) set("btimb", a);
  if (b >= 0) set("ab", b);
  int want = 4 << roundToInt(get("quality"));
  while (want > 1 && rate * want > 900000) want /= 2;
  if (const int l = roundToInt([&] { double d = coreLatency; const auto p = patchNow(); for (const auto &x : p.fx) d += x.on && x.type == lj::X_DRIVE ? driveLatency : 0.0; return d; }()); l != getLatencySamples()) setLatencySamples(l);
  if (want != os) { suspendProcessing(true); { const ScopedLock g(getCallbackLock()); prepareToPlay(rate, 0); } suspendProcessing(false); }
}

void Processor::processBlock(AudioBuffer<float> &b, MidiBuffer &midi) {
  ScopedNoDenormals nd;
  const int n = b.getNumSamples();
  keys.processNextMidiBuffer(midi, 0, n, true);
  engine.P = patchNow();
  auto i = [](const std::atomic<float> *a) { return roundToInt(a->load(std::memory_order_relaxed)); }; auto f = [](const std::atomic<float> *a) { return a->load(std::memory_order_relaxed); };
  auto &y = engine.play;
  y.seq = i(raw.seq), y.arp = i(raw.arp), y.latch = i(raw.latch), y.arpMode = i(raw.arpmode), y.arpRate = i(raw.arprate), y.arpOct = i(raw.arpoct) + 1, y.arpGate = f(raw.arpgate), y.seqGate = f(raw.seqgate);
  y.host = !i(raw.sync), y.tempo = f(raw.tempo), y.low = f(raw.low), y.high = f(raw.high), y.walk = i(raw.walk), y.every = i(raw.every), engine.patWant = jlimit(0, 15, i(raw.pattern) - 1);
  { const SpinLock::ScopedTryLockType g(patLock); if (g.isLocked() && patsNew) std::copy_n(pats, (int)lj::PATS, engine.pats), patsNew = false; }
  lj::Host h;
  if (auto *ph = getPlayHead()) if (auto pos = ph->getPosition()) {
    h.playing = pos->getIsPlaying(), h.bpm = pos->getBpm().orFallback(120.0);
    if (auto q = pos->getPpqPosition()) h.ppq = *q, h.hasPos = true;
  }
  float *l = b.getWritePointer(0), *r = b.getWritePointer(1); int at = 0;
  auto upTo = [&](int to) { if (to > at) { engine.render(l + at, r + at, to - at, h); h.ppq += (to - at) / rate * h.bpm / 60.0; at = to; } };
  for (const auto m : midi) {
    upTo(jlimit(0, n, m.samplePosition)); const auto e = m.getMessage();
    if (e.isNoteOn()) { engine.noteOn(e.getNoteNumber(), e.getVelocity()); if (rec) recQ.write(1).forEach([&](int k) { recN[k] = e.getNoteNumber(); }); }
    else if (e.isNoteOff()) engine.noteOff(e.getNoteNumber());
    else if (e.isPitchWheel()) engine.bend = (float)(e.getPitchWheelValue() - 8192) / 8192.f;
    else if (e.isChannelPressure()) engine.after = (float)e.getChannelPressureValue() / 127.f;
    else if (e.isAftertouch()) engine.after = (float)e.getAfterTouchValue() / 127.f;
    else if (e.isAllNotesOff() || e.isAllSoundOff()) engine.allOff();
    else if (e.isController()) {
      const int c = e.getControllerNumber(); const float v = (float)e.getControllerValue();
      if (c == 1) engine.modWheel = v / 127.f;
      if (c == 74) cc74 = v * 100.f / 127.f, triggerAsyncUpdate();
      if (c == 71) cc71 = v * 100.f / 127.f, triggerAsyncUpdate();
    }
  }
  upTo(n), midi.clear();
  out.setTargetValue(Decibels::decibelsToGain(raw.out->load()));
  for (int s = 0; s < n; s++) { const float g = out.getNextValue(); l[s] *= g, r[s] *= g; }
}

std::unique_ptr<XmlElement> Processor::toXml() {
  auto x = ap.copyState().createXml(); String s;
  for (int r = 0; r < lj::ROWS; r++) for (int c = 0; c < lj::COLS; c++) if (pin(r, c)) s << lj::ROW_S[r] << "," << c << "," << pin(r, c) << ";";
  x->setAttribute("pins", s), x->setAttribute("preset", preset), x->setAttribute("name", presetName), x->setAttribute("screen", screen.load()), x->setAttribute("chance", chance.load());
  auto *ps = x->createNewChildElement("PATTERNS");
  for (int i = 0; i < lj::PATS; i++) {
    const auto p = pattern(i); auto *e = ps->createNewChildElement("P"); StringArray a; for (auto v : p.note) a.add(String((int)v));
    e->setAttribute("notes", a.joinIntoString(" ")), e->setAttribute("len", p.len), e->setAttribute("dir", p.dir), e->setAttribute("chance", p.chance), e->setAttribute("rotate", p.rotate), e->setAttribute("ratchet", p.ratchet), e->setAttribute("octave", p.octave), e->setAttribute("rand", p.rand);
  }
  return x;
}
void Processor::fromXml(const XmlElement &x) {
  if (!x.hasTagName(ap.state.getType())) return;
  XmlElement only(x); if (auto *q = only.getChildByName("PATTERNS")) only.removeChildElement(q, true);
  const String name = x.getStringAttribute("name"); for (auto a : {"pins", "preset", "name", "screen", "chance"}) only.removeAttribute(a);
  ap.replaceState(ValueTree::fromXml(only));
  if (!x.getChildByAttribute("id", "fx1e")) for (int s = 0; s < lj::FXS; s++) if (const String f = "fx" + String(s + 1); roundToInt(get((f + "type").toRawUTF8())) == lj::X_SHIMMER) set(f + "e", get((f + "c").toRawUTF8())), set(f + "c", lj::FX_DEF[lj::X_SHIMMER][2]); // before 0.4 knob 3 was the amount, always an octave
  preset = jlimit(0, lj::FACTORIES - 1, x.getIntAttribute("preset")), presetName = name;
  if (x.hasAttribute("screen")) screen = jlimit(0, 1, x.getIntAttribute("screen")), chance = jlimit(0, 2, x.getIntAttribute("chance"));
  for (auto &r : pins) for (auto &c : r) c = 0;
  for (const auto &t : StringArray::fromTokens(x.getStringAttribute("pins"), ";", "")) {
    const auto a = StringArray::fromTokens(t, ",", ""); if (a.size() != 3) continue;
    for (int r = 0; r < lj::ROWS; r++) if (a[0] == lj::ROW_S[r] && isPositiveAndBelow(a[1].getIntValue(), (int)lj::COLS) && (r >= lj::R_FN1 || a[1].getIntValue() < lj::C_GT)) setPin(r, a[1].getIntValue(), jlimit(-100, 100, a[2].getIntValue()));
  }
  if (auto *ps = x.getChildByName("PATTERNS")) { int i = 0; for (auto *e : ps->getChildIterator()) { if (i >= lj::PATS) break;
    lj::Pattern p; const auto a = StringArray::fromTokens(e->getStringAttribute("notes"), " ", ""); for (int k = 0; k < lj::STEPS && k < a.size(); k++) p.note[k] = (uint8_t)jlimit(0, 127, a[k].getIntValue());
    auto g = [e](const char *n, int lo, int hi) { return jlimit(lo, hi, e->getIntAttribute(n)); };
    p.len = g("len", 1, 16), p.dir = g("dir", 0, lj::W_COUNT - 1), p.chance = g("chance", 0, 100), p.rotate = g("rotate", 0, 15), p.ratchet = g("ratchet", 0, 100), p.octave = g("octave", 0, 100), p.rand = g("rand", 0, 100), setPattern(i++, p); } }
  diced = false, triggerAsyncUpdate();
}
void Processor::getStateInformation(MemoryBlock &m) { copyXmlToBinary(*toXml(), m); }
void Processor::setStateInformation(const void *d, int n) { if (auto x = getXmlFromBinary(d, n)) fromXml(*x); }
AudioProcessorEditor *Processor::createEditor() { return new Editor(*this); }
AudioProcessor *JUCE_CALLTYPE createPluginFilter() { return new Processor(); }
