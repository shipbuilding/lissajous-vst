// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 oasi instruments
// The screen. Colour says what moves a thing: A blue, B orange, the functions green, chance yellow; white is what sounds, and values
#pragma once
#include "Processor.h"
#include "Screen.h"
#include <functional>

namespace ui {
extern std::atomic<int> theme; void setTheme(int); // 0 dark, 1 light: one choice for every window, and it is kept
struct Tone { // a colour with a part to play: what it looks like depends on the theme
  juce::uint32 c[2]; operator juce::Colour() const { return juce::Colour(c[theme.load(std::memory_order_relaxed) & 1]); }
  juce::Colour withAlpha(float a) const { return juce::Colour(*this).withAlpha(a); }
};
inline constexpr Tone BG{{0xff0c0e10, 0xfff6f7f7}}, PANEL{{0xff212528, 0xffdfe1e2}}, LINE{{0xff434a50, 0xffb9bec1}}, DIM{{0xff9ba3a8, 0xff596166}}, INK{{0xffeef0ed, 0xff1b2125}}, GLASS{{0xff0a0d0f, 0xffeceeee}}, GRID{{0xff1c272b, 0xffd5d9db}}, GRID2{{0xff344046, 0xffb4babd}},
  TROUGH{{0xff16191b, 0xffd1d4d6}}, SEL{{0xff434a50, 0xfff8f9f9}}, TRACK{{0xff121416, 0xffc6cacc}}, CAPA{{0xff4a5157, 0xfffdfdfd}}, CAPB{{0xff2c3135, 0xffe3e5e6}}, EDGE{{0x24ffffff, 0xffffffff}}, SHADE{{0x99000000, 0x42303a42}}, ONINK{{0xff14171a, 0xfffbfcfc}}, DOT{{0xff4b5258, 0xffa3aaae}},
  CA{{0xff62aefc, 0xff0f66d0}}, CB{{0xffff9a52, 0xffd35400}}, CF{{0xff5ccf92, 0xff08804e}}, CR{{0xffefcb55, 0xff966800}}, CP{{0xffb7a8e6, 0xff6b4cc8}}, REC{{0xffff5a5a, 0xffcf2222}};
inline juce::Colour rowColour(int r) { return r == lj::R_A ? CA : r == lj::R_B ? CB : r == lj::R_FLUX || r == lj::R_STEP || r == lj::R_BELL ? CR : r >= lj::R_VELO ? CP : CF; }
juce::Font font(float h, bool bold = false); // the engraving
juce::Font digits(float h);                  // what is measured
void glass(juce::Graphics &, juce::Rectangle<float>); // a screen let into the panel

struct Widget : juce::Component { virtual void poll() {} int drop = -1; }; // drop: the column of the pin board a source dropped here goes to
struct Reach { float lo, hi; }; Reach reachOf(const Processor &, int row); // how far a source can swing
struct Dots { // the slow sources pinned to one thing, as small dots: drag one for its depth, double click takes it out
  Processor &pr; juce::uint32 on = 0; int held = -1, from = 0, y0 = 0;
  bool poll(int col); void paint(juce::Graphics &, juce::Point<float> centre) const; int at(juce::Point<float> p, juce::Point<float> centre) const;
  bool down(const juce::MouseEvent &, juce::Point<float> centre, int col); void drag(const juce::MouseEvent &, int col); juce::String tip(juce::Point<float> p, juce::Point<float> centre, int col) const;
};

struct Num { // a parameter of the host, or a number of a pattern
  std::function<float()> get; std::function<void(float)> set; std::function<void()> start, stop; std::function<juce::String()> text; float def = 0; // get and set: 0..1
};
struct Knob : Widget, juce::TooltipClient {
  Knob(Processor &p, juce::String name, Num v, Tone c, int col = -1, bool two = false) : pr(p), label(std::move(name)), val(std::move(v)), colour(c), pinCol(col), bipolar(two), dots{p} { setTitle(label), drop = col; }
  void paint(juce::Graphics &) override; void poll() override;
  void mouseDown(const juce::MouseEvent &) override; void mouseDrag(const juce::MouseEvent &) override; void mouseUp(const juce::MouseEvent &) override;
  void mouseDoubleClick(const juce::MouseEvent &) override; void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
  Processor &pr; juce::String label; Num val; Tone colour; int pinCol; bool bipolar;
  bool big = false; juce::StringArray marks; // names on the scale, evenly apart
  void setLabel(const juce::String &t) { if (t != label) label = t, setTitle(t), repaint(); }
  std::function<float(float)> snap; // where a drag comes to rest
  float shown = -1, live = -1, raw = 0; juce::String words; int lastY = 0, turn = 0; bool down = false; Dots dots; float part[lj::ROWS] = {}, span[lj::ROWS][2] = {}; juce::String getTooltip() override; juce::Image face; void drawFace(juce::Graphics &);
};
struct Choice : Widget { // every option in sight
  Choice(juce::String name, juce::StringArray o, std::function<int()> g, std::function<void(int)> s, Tone c) : label(std::move(name)), opts(std::move(o)), get(std::move(g)), set(std::move(s)), colour(c) { setTitle(label); }
  void paint(juce::Graphics &) override; void mouseDown(const juce::MouseEvent &) override;
  void poll() override { if (const int v = get(); v != shown) shown = v, repaint(); }
  juce::String label; juce::StringArray opts; std::function<int()> get; std::function<void(int)> set; Tone colour; int shown = -1; int perRow = 0;
};
struct Key : Widget, juce::TooltipClient {
  Key(juce::String t, std::function<void()> f, std::function<bool()> o = {}, Tone c = INK) : text(std::move(t)), hit(std::move(f)), on(std::move(o)), colour(c) { setTitle(text); }
  void paint(juce::Graphics &) override; void mouseDown(const juce::MouseEvent &e) override { if (dots && dots->down(e, spot(), drop)) { repaint(); return; } hit(); poll(); }
  void mouseDrag(const juce::MouseEvent &e) override { if (dots && dots->held >= 0) dots->drag(e, drop), repaint(); } void mouseUp(const juce::MouseEvent &) override { if (dots) dots->held = -1, repaint(); }
  juce::Point<float> spot() const { return {(float)getWidth() - 14, (float)getHeight() / 2}; } juce::String getTooltip() override { return dots ? dots->tip(getMouseXYRelative().toFloat(), spot(), drop) : juce::String(); } std::unique_ptr<Dots> dots;
  void poll() override { if (dots && dots->poll(drop)) repaint(); if (on) { if (const bool v = on(); v != lit) lit = v, repaint(); } if (lamps) if (const int v = lamps(); v != lampsNow) lampsNow = v, repaint(); }
  void setText(const juce::String &t) { if (t != text) text = t, repaint(); }
  juce::String text; std::function<void()> hit; std::function<bool()> on; Tone colour; bool lit = false; std::function<int()> lamps; int lampN = 0, lampsNow = 0; bool tab = false; // small ones: what is on behind a tab
};
struct Figure : Widget { // the big screen: it only shows what Screen has drawn
  Figure(Processor &p, int w, int hh) : screen(p, w, hh) { setOpaque(false), setInterceptsMouseClicks(false, false); }
  void paint(juce::Graphics &g) override { if (pic.isValid()) g.drawImage(pic, getLocalBounds().toFloat()); else glass(g, getLocalBounds().toFloat()); }
  void poll() override { screen.shown(true); if (screen.take(pic)) repaint(); }
  Screen screen; juce::Image pic;
};
struct Port : Widget, juce::TooltipClient { // a source to take hold of and drop on a knob
  Port(juce::String t, std::function<int()> r) : text(std::move(t)), row(std::move(r)) { setTitle(text), setMouseCursor(juce::MouseCursor::DraggingHandCursor); }
  void paint(juce::Graphics &) override; void mouseEnter(const juce::MouseEvent &) override { repaint(); } void mouseExit(const juce::MouseEvent &) override { repaint(); }
  void mouseDown(const juce::MouseEvent &e) override { move(e, 0); } void mouseDrag(const juce::MouseEvent &e) override { move(e, 1); } void mouseUp(const juce::MouseEvent &e) override { move(e, 2); }
  juce::Point<float> plug() const { return {(float)getWidth() - 9, (float)getHeight() / 2}; } juce::String getTooltip() override { return "Drag onto a knob"; }
  juce::String text; std::function<int()> row; std::function<void(const juce::MouseEvent &, int)> move; float size = 16;
};
struct Curve : Widget { // a function, and where it is; or the chance of the steps
  Curve(Processor &p, int w) : pr(p), which(w) { setInterceptsMouseClicks(false, false); }
  void paint(juce::Graphics &) override; void poll() override; Processor &pr; int which; float seen[6] = {}; std::vector<float> trail[3] = {std::vector<float>(90), std::vector<float>(90), std::vector<float>(90)}; int at = 0, skip = 0; float held = 0;
};
struct FxView : Widget { // what an effect does: a curve, a response, or its echoes
  FxView(Processor &p, int s) : pr(p), slot(s) { setInterceptsMouseClicks(false, false); int i = 0; for (auto *e : {"on", "type", "a", "b", "c", "d", "mix"}) src[i++] = p.ap.getRawParameterValue("fx" + juce::String(s + 1) + e); }
  void paint(juce::Graphics &) override; void poll() override; Processor &pr; int slot; float seen[8] = {}; double t = 0; std::atomic<float> *src[7] = {};
};
struct Pins : Widget {
  explicit Pins(Processor &p) : pr(p) {}
  void paint(juce::Graphics &) override; void poll() override;
  void mouseDown(const juce::MouseEvent &) override; void mouseDrag(const juce::MouseEvent &) override; void mouseUp(const juce::MouseEvent &) override;
  void mouseMove(const juce::MouseEvent &) override; void mouseExit(const juce::MouseEvent &) override { hr = hc = -1, repaint(); }
  void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &) override;
  static bool may(int r, int c) { return r >= 0 && c >= 0 && (r >= lj::R_FN1 || c < lj::C_GT); }
  void at(juce::Point<int>, int &r, int &c) const; float cw() const { return ((float)getWidth() - X0 - 4 * GAP) / lj::COLS; } float ch() const { return ((float)getHeight() - Y0) / lj::ROWS; }
  float cx(int c) const { return X0 + (float)c * cw() + (float)lj::faceOf(c) * GAP; }
  static constexpr float X0 = 52, Y0 = 40, GAP = 7;
  Processor &pr; int hr = -1, hc = -1, dr = -1, dc = -1, from = 0, y0 = 0; bool moved = false, had = false; int seen[lj::ROWS][lj::COLS] = {};
};
struct Steps : Widget {
  explicit Steps(Processor &p) : pr(p) {}
  void paint(juce::Graphics &) override; void poll() override; void edit(const juce::MouseEvent &, bool first);
  void mouseDown(const juce::MouseEvent &e) override { edit(e, true); } void mouseDrag(const juce::MouseEvent &e) override { edit(e, false); }
  Processor &pr; int col = -1, y0 = 0, from = 0; std::function<int()> which; int seen[6] = {}; lj::Pattern was;
};
struct Look : juce::LookAndFeel_V4 { juce::Font getPopupMenuFont() override { return font(16); } void dress(); };
} // namespace ui

class Editor : public juce::AudioProcessorEditor, private juce::Timer {
 public:
  explicit Editor(Processor &); ~Editor() override { pr.rec = false, tips.setLookAndFeel(nullptr); }
  void paint(juce::Graphics &) override {}
  void resized() override;
  void test(int row, juce::Point<int> from, juce::Point<int> to, bool drop); void showTab(int); void tick() { timerCallback(); }
  static constexpr int W = 1280, H = 912;

 private:
  void timerCallback() override; void menu(); void save(); void load(); void recNote(int note);
  struct Stage : juce::Component { Editor &e; explicit Stage(Editor &x) : e(x) { setOpaque(true); } void paint(juce::Graphics &g) override { e.cached(g); } } stage{*this};
  struct Cable : juce::Component { Editor &e; juce::Point<float> a, b; int row = -1; ui::Widget *over = nullptr; explicit Cable(Editor &x) : e(x) { setInterceptsMouseClicks(false, false); } void paint(juce::Graphics &) override; } cable{*this};
  ui::Port *port(juce::Rectangle<int>, const juce::String &name, std::function<int()> row); void pull(ui::Port *, const juce::MouseEvent &, int what);
  void paintStage(juce::Graphics &); void cached(juce::Graphics &);
  template <class T, class... A> T *add(int tab, juce::Rectangle<int> r, A &&...a) { auto w = std::make_unique<T>(std::forward<A>(a)...); T *p = w.get(); p->setBounds(r); stage.addAndMakeVisible(p); widgets.push_back({std::move(w), tab}); return p; }
  ui::Num param(const juce::String &id); ui::Knob *knob(int tab, juce::Rectangle<int>, const juce::String &name, const juce::String &id, ui::Tone, int col = -1, bool two = false);
  ui::Choice *choice(int tab, juce::Rectangle<int>, const juce::String &name, const juce::String &id, ui::Tone); ui::Key *flag(int tab, juce::Rectangle<int>, const juce::String &name, const juce::String &id, ui::Tone);
  ui::Knob *patKnob(juce::Rectangle<int>, const juce::String &name, int lj::Pattern::*m, int lo, int hi, int col);
  struct Item { std::unique_ptr<ui::Widget> w; int tab; };
  Processor &pr; std::vector<Item> widgets; int tab = 1, recPos = 0; ui::Key *name = nullptr, *recB = nullptr; juce::MidiKeyboardComponent piano; ui::Knob *fxK[lj::FXS][lj::FXK] = {}; ui::Key *fxName[lj::FXS] = {}; void fxMenu(int slot); juce::Image plates; float platesAt = 0; int platesTab = 0, fxSeen[lj::FXS] = {-1, -1, -1}; ui::Knob *rndK[2] = {}; std::unique_ptr<juce::FileChooser> chooser;
  int themeSeen = -1; void dress(); ui::Look look; juce::TooltipWindow tips{this, 600};
};
