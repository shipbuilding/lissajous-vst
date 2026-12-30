// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 oasi instruments
#include "Editor.h"
#include <complex>
#include <BinaryData.h>
using namespace juce;
namespace ui {
Font font(float h, bool bold) {
  static const auto a = Typeface::createSystemTypefaceFor(BinaryData::IBMPlexSansCondensedMedium_ttf, BinaryData::IBMPlexSansCondensedMedium_ttfSize), b = Typeface::createSystemTypefaceFor(BinaryData::IBMPlexSansCondensedSemiBold_ttf, BinaryData::IBMPlexSansCondensedSemiBold_ttfSize);
  return Font(FontOptions(bold ? b : a).withHeight(h));
}
Font digits(float h) { static const auto t = Typeface::createSystemTypefaceFor(BinaryData::B612MonoRegular_ttf, BinaryData::B612MonoRegular_ttfSize); return Font(FontOptions(t).withHeight(h)); }
std::atomic<int> theme{0};
static File kept() { return File::getSpecialLocation(File::userApplicationDataDirectory)
#if JUCE_MAC
  .getChildFile("Application Support")
#endif
  .getChildFile("LISSAJOUS").getChildFile("theme"); }
void setTheme(int t) { theme = t; const auto f = kept(); f.getParentDirectory().createDirectory(), f.replaceWithText(t ? "light" : "dark"); }
void Look::dress() {
  setColour(PopupMenu::backgroundColourId, SEL), setColour(PopupMenu::textColourId, INK), setColour(PopupMenu::headerTextColourId, DIM), setColour(PopupMenu::highlightedBackgroundColourId, INK), setColour(PopupMenu::highlightedTextColourId, ONINK);
  setColour(TooltipWindow::backgroundColourId, SEL), setColour(TooltipWindow::textColourId, INK), setColour(TooltipWindow::outlineColourId, LINE);
}
void glass(Graphics &g, Rectangle<float> r) { g.setColour(GLASS), g.fillRoundedRectangle(r, 4.f), g.setColour(GRID), g.drawRoundedRectangle(r.reduced(0.5f), 4.f, 1.f); }
static void soft(Graphics &g, const Path &p, int rad, int down) { DropShadow(SHADE, rad, {0, down}).drawForPath(g, p); }
// ---- what is pinned to a knob or a key
Reach reachOf(const Processor &p, int r) {
  const float a = p.get("amt1") / 100, b = p.get("amt2") / 100, z = 0;
  if (r == lj::R_SUM) return {jmax(-1.f, jmin(z, a) + jmin(z, b)), jmin(1.f, jmax(z, a) + jmax(z, b))};
  if (r == lj::R_OR) return {jmax(jmin(z, a), jmin(z, b)), jmax(jmax(z, a), jmax(z, b))};
  return r == lj::R_FLUX || r == lj::R_STEP || r == lj::R_BELL ? Reach{-1, 1} : Reach{0, 1};
}
bool Dots::poll(int c) { uint32 d = 0; if (c >= 0) for (int r = lj::R_FN1; r < lj::ROWS; r++) if (pr.pin(r, c)) d |= 1u << r; const bool n = d != on; on = d; return n; }
static int count(uint32 d) { return BigInteger((int64)d).countNumberOfSetBits(); }
void Dots::paint(Graphics &g, Point<float> c) const { float x = c.x - 4.5f * (float)(count(on) - 1); for (int i = 0; i < lj::ROWS; i++) if (on >> i & 1) { const float d = i == held ? 9.f : 6.5f; g.setColour(PANEL), g.fillEllipse(Rectangle<float>(d + 2, d + 2).withCentre({x, c.y})), g.setColour(rowColour(i)), g.fillEllipse(Rectangle<float>(d, d).withCentre({x, c.y})), x += 9; } }
int Dots::at(Point<float> p, Point<float> c) const { float x = c.x - 4.5f * (float)(count(on) - 1), best = 7; int r = -1; for (int i = 0; i < lj::ROWS; i++) if (on >> i & 1) { const float d = p.getDistanceFrom({x, c.y}); if (d < best) best = d, r = i; x += 9; } return r; }
bool Dots::down(const MouseEvent &e, Point<float> c, int col) { held = on ? at(e.position, c) : -1; if (held < 0) return false; if (e.getNumberOfClicks() > 1) { pr.setPin(held, col, 0), held = -1, poll(col); return true; } from = pr.pin(held, col), y0 = e.y; return true; }
void Dots::drag(const MouseEvent &e, int col) { const int d = y0 - e.y; if (d || pr.pin(held, col) != from) { const int v = jlimit(-100, 100, from + d); pr.setPin(held, col, v ? v : 1); } }
String Dots::tip(Point<float> p, Point<float> c, int col) const { const int r = on ? at(p, c) : -1; return r < 0 ? String() : String(lj::ROW_S[r]) + " " + String(pr.pin(r, col)) + ": drag for the depth, double click takes it out"; }
// ---- knob
void Knob::poll() {
  const float v = val.get(); const String t = v != shown || (++turn & 7) == 0 ? val.text() : words; float l = v; bool n = dots.poll(pinCol);
  if (dots.on) { const float by = pinCol >= lj::C_R1 && pinCol <= lj::C_F2 ? 0.504f : pinCol == lj::C_ATI || pinCol == lj::C_BTI ? 1.32f : 1.f; const bool fm = pinCol == lj::C_AFM || pinCol == lj::C_BFM;
    for (int r = lj::R_FN1; r < lj::ROWS; r++) if (dots.on >> r & 1) {
      const float p = (float)pr.pin(r, pinCol) / 100.f, d = fm ? p * std::abs(p) * 48.f / 168.f : p * by, now = pr.engine.view.src[r] * d; const auto k = reachOf(pr, r); l += now;
      if (std::abs(now - part[r]) > 0.004f || std::abs(k.lo * d - span[r][0]) + std::abs(k.hi * d - span[r][1]) > 0.001f) part[r] = now, span[r][0] = k.lo * d, span[r][1] = k.hi * d, n = true;
    } }
  l = dots.on ? jlimit(0.f, 1.f, l) : -1;
  if (n || v != shown || t != words || std::abs(l - live) > 0.004f) shown = v, words = t, live = l, repaint();
}
struct Dial { Rectangle<float> lab, txt, body; Point<float> c; float R, ra, k, wide, lane; Point<float> on(float rad, float v) const { return c.getPointOnCircumference(rad, ang(v)); } static float ang(float v) { return -2.44f + 4.88f * v; } };
static Dial dial(const Knob &n) {
  Dial d; auto r = n.getLocalBounds().toFloat(); d.lab = r.removeFromTop(n.label.isEmpty() ? 0.f : n.big ? 18.f : 15.f), d.txt = r.removeFromBottom(n.big ? 24.f : 18.f); d.c = r.getCentre();
  d.R = jmin(r.getWidth(), r.getHeight()) / 2 - (n.big && !n.marks.isEmpty() ? 11.f : 1.5f), d.wide = n.big ? 4.5f : 3.f; if (n.big) d.R -= 5; d.lane = n.big ? d.R + 3.8f : d.R - 1.2f, d.ra = d.R - (n.big ? 9.f : 5.f), d.k = d.ra - d.wide / 2 - (n.big ? 5.f : 2.8f), d.body = Rectangle<float>(d.k * 2, d.k * 2).withCentre(d.c); return d;
}
void Knob::drawFace(Graphics &g) { // the scale, the groove and the cap: they stay
  const auto d = dial(*this); const auto c = d.c; const auto body = d.body;
  if (big) { const int parts = marks.isEmpty() ? 10 : marks.size() - 1, fine = marks.isEmpty() ? 5 : 10, all = parts * fine;
    for (int i = 0; i <= all; i++) { const float v = (float)i / (float)all; const bool major = i % fine == 0; g.setColour(DIM.withAlpha(major ? 1.f : 0.45f)), g.drawLine({d.on(d.R, v), d.on(d.R - (major ? 5.f : 2.5f), v)}, major ? 1.1f : 0.7f); }
    g.setFont(font(11)), g.setColour(DIM); for (int i = 0; i < marks.size(); i++) g.drawText(marks[i], Rectangle<float>(26, 12).withCentre(d.on(d.R + 15, (float)i / (float)parts)), Justification::centred, false); }
  { Path p; p.addCentredArc(c.x, c.y, d.ra, d.ra, 0, Dial::ang(0), Dial::ang(1), true); g.setColour(TRACK), g.strokePath(p, PathStrokeType(d.wide, PathStrokeType::curved, PathStrokeType::rounded)); }
  Path cap; cap.addEllipse(body); soft(g, cap, big ? 12 : 6, big ? 5 : 3);
  g.setGradientFill(ColourGradient(CAPA, c.x, body.getY(), CAPB, c.x, body.getBottom(), false)), g.fillEllipse(body);
  g.setGradientFill(ColourGradient(EDGE, c.x, body.getY(), Colour(EDGE).withAlpha(0.f), c.x, c.y, false)), g.drawEllipse(body.reduced(0.5f), 1.f);
  if (big) { const auto in = body.reduced(d.k * 0.2f); g.setGradientFill(ColourGradient(Colour(CAPB).interpolatedWith(CAPA, 0.25f), c.x, in.getY(), Colour(CAPA).interpolatedWith(CAPB, 0.35f), c.x, in.getBottom(), false)), g.fillEllipse(in); } // a shallow dish
}
static void keep(Graphics &g, Image &im, Component &c, std::function<void(Graphics &)> draw) { // draws once for each size
  const float z = jlimit(1.f, 4.f, g.getInternalContext().getPhysicalPixelScaleFactor()); const int w = roundToInt((float)c.getWidth() * z), h = roundToInt((float)c.getHeight() * z);
  if (im.getWidth() != w || im.getHeight() != h) { im = Image(Image::ARGB, jmax(1, w), jmax(1, h), true); Graphics q(im); q.addTransform(AffineTransform::scale((float)w / (float)c.getWidth(), (float)h / (float)c.getHeight())); draw(q); }
  g.drawImage(im, c.getLocalBounds().toFloat());
}
void Knob::paint(Graphics &g) {
  keep(g, face, *this, [this](Graphics &q) { drawFace(q); }); const auto d = dial(*this); const auto c = d.c;
  g.setFont(font(big ? 15.f : 13.f)), g.setColour(DIM), g.drawText(label, d.lab, Justification::centred, false);
  { Path p; const float from = Dial::ang(bipolar ? 0.5f : 0.f), to = Dial::ang(shown); if (std::abs(to - from) > 0.01f) p.addCentredArc(c.x, c.y, d.ra, d.ra, 0, jmin(from, to), jmax(from, to), true), g.setColour(colour), g.strokePath(p, PathStrokeType(d.wide, PathStrokeType::curved, PathStrokeType::rounded)); }
  g.setColour(INK), g.drawLine({d.on(d.k - (big ? 4.f : 2.5f), shown), d.on(d.k * (big ? 0.62f : 0.45f), shown)}, big ? 2.6f : 2.f);
  // outside the scale: how far each source can take it, pale; how far it takes it now, full
  int lane = 0; for (int r = lj::R_FN1; r < lj::ROWS; r++) if (dots.on >> r & 1) { const float w = jmax(1.2f, (big ? 4.f : 3.2f) - 1.1f * (float)lane++); auto arc = [&](float a, float b, float al) { a = jlimit(0.f, 1.f, a), b = jlimit(0.f, 1.f, b); if (std::abs(a - b) < 0.004f) return; Path p; p.addCentredArc(c.x, c.y, d.lane, d.lane, 0, Dial::ang(jmin(a, b)), Dial::ang(jmax(a, b)), true); g.setColour(rowColour(r).withAlpha(al)), g.strokePath(p, PathStrokeType(w)); };
    arc(shown + span[r][0], shown + span[r][1], 0.32f), arc(shown, shown + part[r], 1.f); }
  if (live >= 0) { const auto o = d.on(d.lane, live); const float q = big ? 7.f : 5.5f; g.setColour(PANEL), g.fillEllipse(Rectangle<float>(q + 2.5f, q + 2.5f).withCentre(o)), g.setColour(INK), g.fillEllipse(Rectangle<float>(q, q).withCentre(o)); } // where all of them hold it now
  dots.paint(g, {c.x, d.txt.getY() - 3});
  const int h = dots.held; g.setColour(h >= 0 ? Colour(rowColour(h)) : Colour(big ? colour : INK)), g.setFont(digits(big ? 16.f : 11.5f)), g.drawText(h >= 0 ? String(lj::ROW_S[h]) + " " + String(pr.pin(h, pinCol)) : words, d.txt, Justification::centred, false);
}
String Knob::getTooltip() { const auto d = dial(*this); return dots.tip(getMouseXYRelative().toFloat(), {d.c.x, d.txt.getY() - 3}, pinCol); }
void Knob::mouseDown(const MouseEvent &e) { const auto d = dial(*this); if (dots.down(e, {d.c.x, d.txt.getY() - 3}, pinCol)) { repaint(); return; } lastY = e.y - e.x, raw = val.get(), down = true; val.start(); }
void Knob::mouseDrag(const MouseEvent &e) {
  if (dots.held >= 0) { dots.drag(e, pinCol), poll(), repaint(); return; } if (!down) return;
  const int y = e.y - e.x; const bool fine = e.mods.isShiftDown() || e.mods.isCommandDown();
  raw = jlimit(0.f, 1.f, raw + (float)(lastY - y) / (fine ? 2400.f : 220.f)), lastY = y; val.set(snap && !fine ? snap(raw) : raw), poll();
}
void Knob::mouseUp(const MouseEvent &) { if (dots.held >= 0) dots.held = -1, repaint(); if (down) val.stop(), down = false; }
void Knob::mouseDoubleClick(const MouseEvent &) { if (!down) return; val.start(), val.set(val.def), val.stop(), raw = val.def, poll(); }
void Knob::mouseWheelMove(const MouseEvent &e, const MouseWheelDetails &w) { val.start(), val.set(jlimit(0.f, 1.f, val.get() + w.deltaY * (e.mods.isShiftDown() ? 0.01f : 0.1f))), val.stop(), poll(); }

// ---- choice, button
void Choice::paint(Graphics &g) {
  auto r = getLocalBounds().toFloat();
  if (label.isNotEmpty()) g.setFont(font(13)), g.setColour(DIM), g.drawText(label, r.removeFromTop(16), Justification::centredLeft, false);
  const int per = perRow ? perRow : opts.size(), rows = (opts.size() + per - 1) / per; const float w = r.getWidth() / (float)per, h = r.getHeight() / (float)rows;
  g.setColour(TROUGH), g.fillRoundedRectangle(r, 5.f);
  for (int i = 0; i < opts.size(); i++) {
    const auto b = Rectangle<float>(r.getX() + (float)(i % per) * w, r.getY() + (float)(i / per) * h, w, h).reduced(2.f); const bool on = i == shown;
    if (on) { Path p; p.addRoundedRectangle(b, 3.5f); soft(g, p, 3, 1), g.setColour(SEL), g.fillPath(p); }
    g.setColour(on ? colour : DIM), g.setFont(font(13.5f, on)), g.drawText(opts[i], b, Justification::centred, false);
  }
}
void Choice::mouseDown(const MouseEvent &e) {
  const int top = label.isNotEmpty() ? 16 : 0, per = perRow ? perRow : opts.size(), rows = (opts.size() + per - 1) / per; if (e.y < top) return;
  const int i = jlimit(0, rows - 1, (e.y - top) * rows / jmax(1, getHeight() - top)) * per + jlimit(0, per - 1, e.x * per / getWidth()); if (i < opts.size()) set(i), poll();
}
void Key::paint(Graphics &g) {
  const auto r = getLocalBounds().toFloat();
  if (tab) { if (lit) { Path p; p.addRoundedRectangle(r.getX(), r.getY(), r.getWidth(), r.getHeight() + 4, 6, 6, true, true, false, false); g.setColour(PANEL), g.fillPath(p); } }
  else { const auto b = r.reduced(1); Path p; p.addRoundedRectangle(b, 5.f); if (lit) g.setColour(colour); else if (on) g.setColour(TROUGH); else soft(g, p, 2, 1), g.setGradientFill(ColourGradient(Colour(CAPA).interpolatedWith(CAPB, theme ? 0.3f : 0.7f), 0, b.getY(), CAPB, 0, b.getBottom(), false)); g.fillPath(p); }
  const float tw = lampN ? GlyphArrangement::getStringWidth(font(14.5f, lit), text) : 0.f;
  for (int i = 0; i < lampN; i++) g.setColour(lampsNow >> i & 1 ? CR : LINE), g.fillEllipse(Rectangle<float>(6, 6).withCentre({r.getCentreX() + tw / 2 + 14 + 10 * (float)i, r.getCentreY()}));
  g.setColour(tab ? lit ? INK : DIM : lit ? ONINK : on ? DIM : INK), g.setFont(font(14.5f, lit)), g.drawText(text, r, Justification::centred, false);
  if (dots) dots->paint(g, spot());
}
void Port::paint(Graphics &g) {
  const auto r = getLocalBounds().toFloat(); const Tone c = [this] { const int w = row(); return w == lj::R_FLUX || w == lj::R_STEP || w == lj::R_BELL ? CR : w >= lj::R_VELO ? CP : CF; }(); const bool hot = isMouseOver();
  if (hot) g.setColour(c.withAlpha(0.14f)), g.fillRoundedRectangle(r, 5.f);
  g.setColour(c), g.setFont(font(size, true)), g.drawText(text, r.withTrimmedLeft(4), Justification::centredLeft, false);
  g.drawEllipse(Rectangle<float>(11, 11).withCentre(plug()), 1.6f), g.fillEllipse(Rectangle<float>(hot ? 7.f : 5.f, hot ? 7.f : 5.f).withCentre(plug()));
}

// ---- the functions' curves; the three kinds of chance
void Curve::poll() {
  const auto &v = pr.engine.view;
  if (which < 2) {
    static const char *ID[2][3] = {{"f1rise", "f1fall", "f1curve"}, {"f2rise", "f2fall", "f2curve"}}; static const char *MODE[2] = {"f1mode", "f2mode"}; held = v.leg[which] == 2 ? jmin(1.f, held + (1 - held) * 0.06f) : 0; // how long it is held: the dot goes on, slower and slower
    const float n[6] = {pr.get(ID[which][0]), pr.get(ID[which][1]), pr.get(ID[which][2]), std::round(v.raw[which] * 120), pr.get(MODE[which]), (float)v.leg[which] + std::round(held * 60)};
    if (!std::equal(n, n + 6, seen)) std::copy_n(n, 6, seen), repaint();
  } else { at = (at + 1) % 90; for (int i = 0; i < 3; i++) trail[i][(size_t)at] = v.src[lj::R_FLUX + i]; if (++skip & 1) repaint(); }
}
void Curve::paint(Graphics &g) {
  const auto r = getLocalBounds().toFloat().reduced(1); const auto &v = pr.engine.view; glass(g, r); const auto in = r.reduced(5, 4); g.setColour(GRID); for (int i = 0; i <= 4; i++) g.fillRect(in.getX() + in.getWidth() * (float)i / 4, in.getY(), 0.8f, in.getHeight()); g.fillRect(in.getX(), in.getCentreY(), in.getWidth(), 0.8f);
  if (which < 2) {
    const float up = (float)lj::timeOf(seen[0]), dn = (float)lj::timeOf(seen[1]), cv = seen[2] - 50, a = std::sqrt(up), b = std::sqrt(dn), top = roundToInt(seen[4]) == lj::M_HOLD ? 0.32f : 0.f, up1 = jlimit(0.06f, 0.94f, a / (a + b)) * (1 - top), dn0 = up1 + top; // roots: a short one stays in sight. HOLD: it stays up as long as the key is down
    auto X = [&](float x) { return in.getX() + x * in.getWidth(); }; auto Y = [&](float y) { return in.getBottom() - y * in.getHeight(); }; auto y = [&](float x) { return x < up1 ? lj::hillShape(x / up1, cv) : x <= dn0 ? 1.f : lj::hillShape(jmax(0.f, (1 - x) / (1 - dn0)), cv); };
    Path p; for (int i = 0; i <= 120; i++) { const float x = (float)i / 120; if (i) p.lineTo(X(x), Y(y(x))); else p.startNewSubPath(X(x), Y(y(x))); }
    const int leg = v.leg[which]; if (top > 0) g.setColour(CF.withAlpha(leg == 2 ? 0.34f : 0.12f)), g.fillRect(X(up1), Y(1), top * in.getWidth(), in.getHeight());
    g.setColour(CF), g.strokePath(p, PathStrokeType(1.8f));
    if (leg) { const float raw = v.raw[which], x = leg == 1 ? raw * up1 : leg == 2 ? up1 + top * held : dn0 + (1 - raw) * (1 - dn0); const Point<float> o(X(x), Y(y(x))); g.setColour(INK.withAlpha(0.5f)), g.fillRect(o.x - 0.5f, o.y, 1.f, in.getBottom() - o.y), g.setColour(INK), g.fillEllipse(Rectangle<float>(7, 7).withCentre(o)); }
    return;
  }
  const int k = pr.chance; const auto &t = trail[k]; auto val = [&](int i) { return t[(size_t)((at + 1 + i) % 90)]; }; auto Y = [&](float x) { return in.getCentreY() - jlimit(-1.f, 1.f, x) * in.getHeight() * 0.47f; };
  if (k == 0) { Path p; for (int i = 0; i < 90; i++) { const Point<float> q(in.getX() + in.getWidth() * (float)i / 89, Y(val(i))); if (i) p.lineTo(q); else p.startNewSubPath(q); } g.setColour(CR.withAlpha(0.15f)), g.strokePath(p, PathStrokeType(5.f)), g.setColour(CR), g.strokePath(p, PathStrokeType(1.6f)); }
  else if (k == 1) { // the steps it can stand on, and where it stood
    const int n = jlimit(2, 16, roundToInt(pr.get("steps"))); g.setColour(GRID2); for (int i = 0; i < n; i++) g.fillRect(in.getX(), Y(-1 + 2 * (float)i / (float)(n - 1)) - 0.4f, in.getWidth(), 0.8f);
    g.setColour(CR); for (int i = 0; i < 90; i++) { const float x = in.getX() + in.getWidth() * (float)i / 90, y = Y(val(i)); g.fillRect(x, y - 1, in.getWidth() / 90 + 0.5f, 2.f); if (i && std::abs(val(i) - val(i - 1)) > 0.001f) { const float y0 = Y(val(i - 1)); g.fillRect(x, jmin(y, y0), 1.2f, std::abs(y - y0)); } }
  } else { // the bell it draws from, and the draws
    const float w = jmax(0.04f, pr.get("spread") / 100 * 0.45f); Path p; for (int i = 0; i <= 80; i++) { const float x = (float)i / 40 - 1, y = std::exp(-x * x / (2 * w * w)); const Point<float> q(in.getX() + in.getWidth() * (float)i / 80, in.getBottom() - y * in.getHeight() * 0.9f); if (i) p.lineTo(q); else p.startNewSubPath(q); }
    g.setColour(CR), g.strokePath(p, PathStrokeType(1.6f)); for (int i = 0; i < 90; i++) if (!i || std::abs(val(i) - val(i - 1)) > 0.0005f) { g.setColour(CR.withAlpha(0.15f + 0.6f * (float)i / 90)); g.fillEllipse(Rectangle<float>(4, 4).withCentre({in.getCentreX() + jlimit(-1.f, 1.f, val(i)) * in.getWidth() / 2, in.getBottom() - 4})); }
  }
  g.setColour(INK); const float now = val(89); if (k < 2) g.fillEllipse(Rectangle<float>(6, 6).withCentre({in.getRight() - 1, Y(now)})); else g.fillEllipse(Rectangle<float>(7, 7).withCentre({in.getCentreX() + jlimit(-1.f, 1.f, now) * in.getWidth() / 2, in.getBottom() - 4}));
}

// ---- what an effect does
void FxView::poll() {
  float n[8]; for (int i = 0; i < 7; i++) n[i] = src[i]->load(); n[7] = std::floor(pr.engine.view.comp[slot] * 60); const int ty = roundToInt(n[1]); t += 1 / 30.0;
  const bool runs = n[0] > 0.5f && (ty <= lj::X_PAN); if (runs || !std::equal(n, n + 8, seen)) std::copy_n(n, 8, seen), repaint();
}
void FxView::paint(Graphics &g) {
  const auto r = getLocalBounds().toFloat(); glass(g, r); const auto in = r.reduced(8, 6); const bool on = seen[0] > 0.5f; const int ty = jlimit(0, lj::X_COUNT - 1, roundToInt(seen[1])); const float *k = seen + 2; const Colour c = on ? INK : DIM.withAlpha(0.45f); const float W = in.getWidth(), H = in.getHeight();
  g.setColour(GRID); for (int i = 0; i <= 10; i++) g.drawLine(in.getX() + W * (float)i / 10, in.getY(), in.getX() + W * (float)i / 10, in.getBottom(), 0.8f); for (int i = 0; i <= 4; i++) g.drawLine(in.getX(), in.getY() + H * (float)i / 4, in.getRight(), in.getY() + H * (float)i / 4, 0.8f);
  auto plot = [&](auto f) { Path p; for (int i = 0; i <= 240; i++) { const float x = (float)i / 240; const Point<float> q(in.getX() + x * W, in.getBottom() - jlimit(0.f, 1.f, (float)f(x)) * H); if (i) p.lineTo(q); else p.startNewSubPath(q); } g.setColour(c.withMultipliedAlpha(0.14f)), g.strokePath(p, PathStrokeType(4.5f)), g.setColour(c), g.strokePath(p, PathStrokeType(1.5f)); };
  auto hz = [](float x) { return 20.0 * std::pow(1000.0, x); }; auto db = [](double m, double span) { return 0.5 + 20 * std::log10(jmax(1e-6, m)) / (2 * span); }; using Cx = std::complex<double>; const double tw = MathConstants<double>::twoPi, mix = k[4] / 100.0; const float now = (float)std::fmod(on ? t * lj::fxm::rate(k[0]) : 0, 1.0);
  auto foot = [&](const String &a, const String &b) { g.setColour(DIM), g.setFont(font(11)); g.drawText(a, in.withTrimmedTop(H - 12), Justification::left, false), g.drawText(b, in.withTrimmedTop(H - 12), Justification::right, false); };
  switch (ty) {
    case lj::X_CHORUS: for (int v = 0; v < 3; v++) plot([&](float x) { return 0.22 + 0.28 * v + 0.0011 * k[1] * std::sin(tw * (x + now + v / 3.0)); }); break;
    case lj::X_FLANGER: { const double u = 0.5 + 0.5 * std::sin(tw * now), d = 0.0003 + k[1] * 0.00005 * u * u, f = (k[2] - 50) * 0.019; plot([&](float x) { const Cx z = std::polar(1.0, -tw * hz(x) * d); return db(std::abs(Cx(jmin(1.0, 2 - 2 * mix)) + jmin(1.0, 2 * mix) * z / (1.0 - f * z)), 18); }); foot("20 Hz", "20 kHz"); break; }
    case lj::X_PHASER: { const double fc = 900 * std::exp2(std::sin(tw * now) * k[1] * 0.024), f = (k[2] - 50) * 0.018; plot([&](float x) { const double w = hz(x) / fc; const Cx z = std::pow((Cx(1, -w)) / Cx(1, w), 6); return db(std::abs(jmin(1.0, 2 - 2 * mix) + jmin(1.0, 2 * mix) * z / (1.0 - f * z)), 18); }); foot("20 Hz", "20 kHz"); break; }
    case lj::X_PAN: { const double sh = 1 + k[1] * k[1] * 0.004, ph = on ? std::fmod(t * pr.engine.view.bpm / 60 / lj::PAN_BEATS[lj::fxm::step(k[0], 9)], 1.0) : 0; plot([&](float x) { return 0.5 + 0.45 * k[2] / 100 * mix * std::tanh(std::sin(tw * (x + ph)) * sh) / std::tanh(sh); }); break; }
    case lj::X_DRIVE: { const double G = std::pow(10, k[0] * 0.021), b = (k[1] - 50) * 0.012; plot([&](float x) { const double y = x * 2 - 1; return 0.5 + 0.5 * (y * (1 - mix) + mix * 0.9 * (std::tanh(y * G + b) - std::tanh(b))); }); break; }
    case lj::X_CRUSH: { const double q = std::exp2(lj::fxm::bits(k[0]) - 1), n = jmax(8.0, 240.0 * lj::fxm::hold(k[1]) / 44100); plot([&](float x) { const double y = std::floor(x * n) / n; return 0.5 + 0.45 * std::round(std::sin(tw * y * 1.5) * q) / q; }); break; }
    case lj::X_FILTER: { const double fc = lj::fxm::cut(k[0]), R = 1.41421 * std::pow(0.03, k[1] / 100.0), sh = k[2] / 50.0; plot([&](float x) { const Cx s(0, hz(x) / fc), den = s * s + R * s + 1.0, lp = 1.0 / den, bp = std::sqrt(R) * s / den, hp = s * s / den; return db(std::abs(sh < 1 ? lp + (bp - lp) * sh : bp + (hp - bp) * (sh - 1)), 30); }); foot("20 Hz", "20 kHz"); break; }
    case lj::X_EQ: { const double A0 = std::pow(10, lj::fxm::eqDb(k[0]) / 40), A1 = std::pow(10, lj::fxm::eqDb(k[1]) / 40), A2 = std::pow(10, lj::fxm::eqDb(k[2]) / 40), fm = lj::fxm::midF(k[3]); plot([&](float x) { const double f = hz(x); const Cx s(0, f / 120 * std::sqrt(A0)), m(0, f / fm), h(0, f / 6000 / std::sqrt(A2)); const double R = 1.41421, rm = 1.1 / A1; return db(std::abs((s * s + R * A0 * s + A0 * A0) / (s * s + R * s + 1.0)) * std::abs((m * m + rm * A1 * A1 * m + 1.0) / (m * m + rm * m + 1.0)) * std::abs((A2 * A2 * h * h + R * A2 * h + 1.0) / (h * h + R * h + 1.0)), 20); }); foot("20 Hz", "20 kHz"); break; }
    case lj::X_COMP: { const double th = -k[0] * 0.4, mk = -th * 0.55 * k[3] / 100; plot([&](float x) { const double d = x * 60 - 60, o = d - th, red = o <= -3 ? 0 : o >= 3 ? o * 0.75 : (o + 3) * (o + 3) / 12 * 0.75; return (d - red + mk + 60) / 66; }); g.setColour(CR), g.fillRect(in.getRight() - 4, in.getY(), 4.f, H * pr.engine.view.comp[slot]); foot("-60 dB", "0 dB"); break; }
    case lj::X_DELAY: case lj::X_TAPE: { const double T = lj::TIME_BEATS[lj::fxm::step(k[0], lj::TIMES)], f = k[1] * 0.0105; double a = jmin(1.0, 2 * mix); g.setColour(c), g.fillRect(in.getX(), in.getY(), 2.f, H); for (int i = 1; i < 60 && T * i <= 4; i++, a *= f) { const float x = in.getX() + W * (float)(T * i / 4), h = H * (float)jmin(1.0, a); const bool side = ty == lj::X_DELAY && k[3] > 50; g.fillRect(x, side ? (i & 1 ? in.getCentreY() - h / 2 : in.getCentreY()) : in.getBottom() - h, 2.f, side ? h / 2 : h); } foot("", "1 bar"); break; }
    default: { const double T = lj::fxm::decay(k[0]), pre = ty == lj::X_REVERB ? k[2] * 0.0025 : 0; g.setColour(c); for (int i = 0; i < 120; i++) { const double s = i / 120.0 * 4; const float h = s < pre ? 0.f : (float)(std::pow(10.0, -3 * (s - pre) / T * 0.6) * jmin(1.0, 0.25 + 2 * mix) * (0.72 + 0.28 * std::sin(i * 12.9898) * std::cos(i * 4.1))); g.fillRect(in.getX() + W * (float)i / 120, in.getCentreY() - h * H / 2, 1.3f, h * H); } foot("", "4 s"); }
  }
}

// ---- the pin board
void Pins::at(Point<int> p, int &r, int &c) const { r = c = -1; const float y = ((float)p.y - Y0) / ch(); if (y < 0 || y >= lj::ROWS) return; for (int i = 0; i < lj::COLS; i++) if ((float)p.x >= cx(i) && (float)p.x < cx(i) + cw()) { r = (int)y, c = i; return; } }
void Pins::poll() { bool n = false; for (int r = 0; r < lj::ROWS; r++) for (int c = 0; c < lj::COLS; c++) if (const int p = pr.pin(r, c); p != seen[r][c]) seen[r][c] = p, n = true; if (n) repaint(); }
void Pins::paint(Graphics &g) {
  static const char *HEAD[lj::FACES] = {"", "FUNCTIONS, RANDOM", "SHAPE", "SEQ", "EFFECTS"}; const float w = cw(), h = ch();
  for (int f = 0; f < lj::FACES; f++) g.setColour(DIM), g.setFont(font(13)), g.drawText(HEAD[f], Rectangle<float>(cx(f * lj::FACE), 0, w * lj::FACE, 15), Justification::left, false);
  g.setColour(CA), g.drawText("INTO A", Rectangle<float>(cx(0), 0, w * 3, 15), Justification::left, false), g.setColour(CB), g.drawText("INTO B", Rectangle<float>(cx(3), 0, w * 3, 15), Justification::left, false);
  for (int c = 0; c < lj::COLS; c++) { g.setColour(c == hc ? INK : DIM), g.setFont(font(c >= lj::C_LE && c < lj::C_X1 ? 10.f : 11.5f, c == hc)); const int xs = (c - lj::C_X1) / 3, xk = (c - lj::C_X1) % 3; const String h1 = c < lj::C_X1 ? String(lj::COL_S[c]) : xk == 2 ? "MIX " + String(xs + 1) : String(lj::FX_K[jlimit(0, lj::X_COUNT - 1, roundToInt(pr.get(("fx" + String(xs + 1) + "type").toRawUTF8())))][xk]).substring(0, 5) + " " + String(xs + 1); g.drawFittedText(h1.replaceCharacter(' ', '\n'), Rectangle<float>(cx(c), 14, w, 25).toNearestInt(), Justification::centred, 2, 0.75f); }
  for (int r = 0; r < lj::ROWS; r++) {
    const float y = Y0 + (float)r * h; g.setColour(rowColour(r)), g.setFont(font(13.5f, r == hr)), g.drawText(lj::ROW_S[r], Rectangle<float>(0, y, X0 - 8, h), Justification::centredRight, false);
    for (int c = 0; c < lj::COLS; c++) {
      if (!may(r, c)) continue;
      const auto b = Rectangle<float>(cx(c), y, w, h).reduced(1); const int p = pr.pin(r, c); const bool own = r < 2 && (c < 3) == (r == 0);
      g.setColour(r == hr || c == hc ? LINE.withAlpha(0.8f) : r == lj::R_FLUX + pr.chance ? CR.withAlpha(0.13f) : TROUGH.withAlpha(own ? 0.35f : 0.8f)), g.fillRect(b); if (!p) { g.setColour(DOT), g.fillEllipse(Rectangle<float>(3, 3).withCentre(b.getCentre())); continue; }
      const float d = 4 + (jmin(h, w * 0.55f) - 5) * (float)std::abs(p) / 100.f; const auto e = Rectangle<float>(d, d).withCentre(b.withTrimmedRight(w * 0.46f).getCentre()); g.setColour(rowColour(r)); if (p > 0) g.fillEllipse(e); else g.drawEllipse(e.reduced(1), 2.f);
      g.setColour(INK), g.setFont(font(11.5f)), g.drawText(String(p), b.withTrimmedLeft(w * 0.44f), Justification::centred, false);
    }
  }
}
void Pins::mouseMove(const MouseEvent &e) { int r, c; at(e.getPosition(), r, c); if (!may(r, c)) r = c = -1; if (r != hr || c != hc) hr = r, hc = c, repaint(); }
void Pins::mouseDown(const MouseEvent &e) { at(e.getPosition(), dr, dc); if (!may(dr, dc)) { dr = -1; return; } y0 = e.y, moved = false, had = pr.pin(dr, dc) != 0; from = had ? pr.pin(dr, dc) : 50; if (!had) pr.setPin(dr, dc, from), poll(); }
void Pins::mouseDrag(const MouseEvent &e) { if (dr < 0) return; if (std::abs(e.y - y0) > 2) moved = true; if (moved) { int v = jlimit(-100, 100, from + (y0 - e.y)); pr.setPin(dr, dc, v ? v : 1), poll(); } }
void Pins::mouseUp(const MouseEvent &) { if (dr >= 0 && had && !moved) pr.setPin(dr, dc, 0), poll(); dr = -1; }
void Pins::mouseWheelMove(const MouseEvent &e, const MouseWheelDetails &w) { int r, c; at(e.getPosition(), r, c); if (!may(r, c) || !pr.pin(r, c) || w.deltaY == 0) return; const int v = jlimit(-100, 100, pr.pin(r, c) + (w.deltaY > 0 ? 1 : -1) * (e.mods.isShiftDown() ? 1 : 3)); pr.setPin(r, c, v ? v : (w.deltaY > 0 ? 1 : -1)), poll(); }

// ---- the steps
void Steps::poll() {
  const auto &v = pr.engine.view; const int n[6] = {which(), v.seqPos, v.pat, v.skip, v.missed, 0}; const auto p = pr.pattern(n[0]);
  if (!std::equal(n, n + 6, seen) || p.len != was.len || std::memcmp(p.note, was.note, sizeof p.note)) std::copy_n(n, 6, seen), was = p, repaint();
}
void Steps::paint(Graphics &g) {
  const auto p = pr.pattern(which()); const auto &v = pr.engine.view; const float w = (float)getWidth() / lj::STEPS, h = (float)getHeight() - 18; const bool here = v.pat == which() && v.seqPos >= 0;
  for (int i = 0; i < lj::STEPS; i++) {
    const auto b = Rectangle<float>((float)i * w, 0, w, h).reduced(1.5f); const bool in = i < p.len, now = here && i == v.seqPos; g.setColour(in ? Colour(GLASS) : TROUGH.withAlpha(0.35f)), g.fillRoundedRectangle(b, 3.f); if (in && i % 4 == 0) g.setColour(GRID2), g.fillRect(b.getX() + 3, b.getY() + 2, b.getWidth() - 6, 1.2f); 
    const auto lab = Rectangle<float>((float)i * w, h, w, 18); g.setFont(digits(10.5f)); const int n = p.note[i]; const bool missed = here && (v.missed >> i & 1);
    Colour c = now && !v.skip ? CR : INK; if (missed) c = c.withAlpha(0.4f); if (!in) c = c.withAlpha(0.25f);
    if (n) { const float y = b.getBottom() - 5 - (b.getHeight() - 10) * jlimit(0.f, 1.f, (float)(n - 24) / 72.f); g.setColour(c), g.fillRect(b.getX() + 3, y - 3, b.getWidth() - 6, 6.f), g.setColour(c.withMultipliedAlpha(0.22f)), g.fillRect(Rectangle<float>(b.getX() + 3, y, b.getWidth() - 6, b.getBottom() - y)); }
    g.setColour(n ? c : DIM.withAlpha(in ? 1.f : 0.3f)), g.drawText(n ? MidiMessage::getMidiNoteName(n, true, true, 4) : "-", lab, Justification::centred, false); if (now) g.setColour(CR), g.drawRoundedRectangle(b, 3.f, 1.5f);
  }
}
void Steps::edit(const MouseEvent &e, bool first) {
  auto p = pr.pattern(which()); if (first) col = jlimit(0, lj::STEPS - 1, e.x * lj::STEPS / getWidth()), y0 = e.y, from = p.note[col] ? p.note[col] : 0;
  if (first && (e.mods.isPopupMenu() || e.getNumberOfClicks() > 1)) { p.note[col] = 0, from = -1, pr.setPattern(which(), p); return; }
  if (from < 0) return;
  const float h = (float)getHeight() - 28; const int n = from ? from + (y0 - e.y) / 3 : 24 + roundToInt((h + 5 - (float)e.y) / h * 72); if (first && from) return;
  p.note[col] = (uint8_t)jlimit(24, 96, n), pr.setPattern(which(), p);
}
} // namespace ui
using namespace ui;

// ---- all together
Num Editor::param(const String &id) {
  auto *p = pr.ap.getParameter(id); jassert(p); Num v;
  v.get = [p] { return p->getValue(); }, v.set = [p](float x) { p->setValueNotifyingHost(x); }, v.start = [p] { p->beginChangeGesture(); }, v.stop = [p] { p->endChangeGesture(); }, v.text = [p] { return p->getCurrentValueAsText(); }, v.def = p->getDefaultValue(); return v;
}
Knob *Editor::knob(int t, Rectangle<int> r, const String &n, const String &id, Tone c, int col, bool two) { return add<Knob>(t, r, pr, n, param(id), c, col, two); }
Choice *Editor::choice(int t, Rectangle<int> r, const String &n, const String &id, Tone c) {
  auto *p = dynamic_cast<AudioParameterChoice *>(pr.ap.getParameter(id)); jassert(p); return add<Choice>(t, r, n, p->choices, [p] { return p->getIndex(); }, [this, id](int i) { pr.set(id, (float)i); }, c);
}
Key *Editor::flag(int t, Rectangle<int> r, const String &n, const String &id, Tone c) { auto *p = pr.ap.getParameter(id); return add<Key>(t, r, n, [this, id, p] { pr.set(id, p->getValue() > 0.5f ? 0.f : 1.f); }, [p] { return p->getValue() > 0.5f; }, c); }
Knob *Editor::patKnob(Rectangle<int> r, const String &n, int lj::Pattern::*m, int lo, int hi, int col) {
  Num v; auto w = [this] { return jlimit(0, 15, roundToInt(pr.get("pattern")) - 1); }; v.get = [=] { return (float)(pr.pattern(w()).*m - lo) / (float)(hi - lo); };
  v.set = [=](float x) { auto p = pr.pattern(w()); p.*m = lo + roundToInt(x * (float)(hi - lo)), pr.setPattern(w(), p); }; v.start = v.stop = [] {}; v.text = [=] { return String(pr.pattern(w()).*m); }; v.def = (float)(lj::Pattern().*m - lo) / (float)(hi - lo);
  return add<Knob>(2, r, pr, n, v, INK, col);
}

Editor::Editor(Processor &p) : AudioProcessorEditor(p), pr(p), piano(p.keys, MidiKeyboardComponent::horizontalKeyboard) {
  using R = Rectangle<int>; addAndMakeVisible(stage), stage.setSize(W, H);
  // the top
  add<Key>(0, R(200, 13, 28, 28), "<", [this] { pr.loadPreset((pr.preset + lj::FACTORIES - 1) % lj::FACTORIES); });
  name = add<Key>(0, R(230, 13, 190, 28), pr.presetName, [this] { menu(); });
  add<Key>(0, R(422, 13, 28, 28), ">", [this] { pr.loadPreset((pr.preset + 1) % lj::FACTORIES); });
  add<Key>(0, R(458, 13, 48, 28), "SAVE", [this] { save(); }), add<Key>(0, R(508, 13, 48, 28), "LOAD", [this] { load(); });
  choice(0, R(626, 13, 160, 28), "", "voices", INK), flag(0, R(796, 13, 58, 28), "HOLD", "hold", INK), choice(0, R(922, 13, 126, 28), "", "quality", INK);
  add<Choice>(0, R(1064, 13, 112, 28), "", StringArray{"DARK", "LIGHT"}, [] { return theme.load(); }, [this](int i) { setTheme(i), tick(); }, INK);
  knob(0, R(1184, 2, 84, 52), "", "out", INK);
  // A and B
  for (int i = 0; i < 2; i++) {
    const int x = i ? 980 : 16; const String o = i ? "b" : "a"; const Tone c = i ? CB : CA;
    auto *f = knob(0, R(x + 6, 66, 152, 180), "FREQ", o + "freq", c, i ? lj::C_BFM : lj::C_AFM); f->big = true, f->marks = {"0.5", "2", "8", "33", "131", "523", "2k", "8k"}; auto *mine = pr.ap.getParameter(o + "freq"); const char *other = i ? "afreq" : "bfreq";
    f->snap = [this, mine, other, i](float v) { const float n = mine->convertFrom0to1(v), ot = pr.get(other); for (int k = 0; k < lj::RATIOS; k++) { const float to = ot + (float)(i ? -lj::ratioNote(k) : lj::ratioNote(k)); if (std::abs(n - to) < 0.3f) return mine->convertTo0to1(to); } return v; };
    knob(0, R(x + 160, 66, 116, 180), "TIMBRE", o + "timb", c, i ? lj::C_BTI : lj::C_ATI)->big = true;
    choice(0, R(x + 12, 252, 260, 42), "WAVE", o + "wave", c), choice(0, R(x + 12, 300, 260, 42), "TIMBRE GOES TO", o + "to", c);
    knob(0, R(x + 12, 350, 80, 90), "SKEW", o + "skew", c, i ? lj::C_SB : lj::C_SA), knob(0, R(x + 102, 350, 80, 90), i ? "DRIVE" : "GLIDE", i ? "drive" : "glide", INK);
    // what this one does to the other
    const int y = i ? 852 : 308; knob(0, R(y + 2, 66, 116, 180), i ? "B > A" : "A > B", i ? "ba" : "ab", c, i ? lj::C_BA : lj::C_AB)->big = true;
    for (int k = 0; k < 3; k++) { const int col = (i ? 0 : 3) + k; auto *q = add<Key>(0, R(y + 10, 252 + k * 34, 100, 30), k == 0 ? "FM" : k == 1 ? "AM" : "TIMBRE", [this, i, col] { pr.setPin(i, col, pr.pin(i, col) ? 0 : 100); }, [this, i, col] { return pr.pin(i, col) != 0; }, c); q->drop = col, q->dots.reset(new Dots{pr}); }
  }
  add<Figure>(0, R(436, 60, 408, 350), pr, 408, 350);
  add<Choice>(0, R(436, 416, 408, 28), "", StringArray{"SCOPE", "HOME"}, [this] { return pr.screen.load(); }, [this](int i) { pr.screen = i; }, INK);
  // the movers
  for (int i = 0; i < 2; i++) {
    const int x = 16 + i * 280; const String f = i ? "f2" : "f1"; add<Curve>(0, R(x + 92, 456, 170, 32), pr, i);
    knob(0, R(x + 8, 492, 84, 82), "RISE", f + "rise", CF, i ? lj::C_R2 : lj::C_R1), knob(0, R(x + 94, 492, 84, 82), "FALL", f + "fall", CF, i ? lj::C_F2 : lj::C_F1), knob(0, R(x + 180, 492, 84, 82), "CURVE", f + "curve", CF, i ? lj::C_V2 : lj::C_V1, true);
    choice(0, R(x + 10, 578, 252, 26), "", f + "mode", CF);
  }
  knob(0, R(580, 492, 72, 82), "FN1 x", "amt1", CF, -1, true), knob(0, R(652, 492, 72, 82), "FN2 x", "amt2", CF, -1, true), choice(0, R(584, 578, 136, 26), "", "trig2", CF);
  // three kinds of chance: FLUX flows, STEP jumps between steps, BELL lands mostly near the middle
  add<Choice>(0, R(828, 458, 152, 26), "", StringArray{"FLUX", "STEP", "BELL"}, [this] { return pr.chance.load(); }, [this](int i) { pr.chance = i; }, CR);
  // every slow source, to take hold of
  port(R(24, 457, 74, 28), "FUNC 1", [] { return (int)lj::R_FN1; }), port(R(304, 457, 74, 28), "FUNC 2", [] { return (int)lj::R_FN2; }); port(R(632, 458, 46, 26), "SUM", [] { return (int)lj::R_SUM; })->size = 13.5f, port(R(680, 458, 46, 26), "MAX", [] { return (int)lj::R_OR; })->size = 13.5f;
  port(R(744, 457, 80, 28), "RANDOM", [this] { return lj::R_FLUX + pr.chance; }); port(R(1062, 458, 52, 26), "VELO", [] { return (int)lj::R_VELO; })->size = 13.5f, port(R(1122, 458, 62, 26), "WHEEL", [] { return (int)lj::R_WHEEL; })->size = 13.5f, port(R(1192, 458, 62, 26), "AFTER", [] { return (int)lj::R_AFTER; })->size = 13.5f;
  add<Curve>(0, R(744, 492, 108, 80), pr, 2), knob(0, R(854, 492, 62, 82), "RATE", "rate", CR, lj::C_RT), rndK[0] = knob(0, R(918, 492, 62, 82), "STEPS", "steps", CR, lj::C_ST), rndK[1] = knob(0, R(918, 492, 62, 82), "SPREAD", "spread", CR, lj::C_SP), choice(0, R(742, 578, 238, 26), "", "clock", CR);
  knob(0, R(1010, 492, 110, 82), "OPEN", "open", INK, lj::C_GT), knob(0, R(1140, 492, 110, 82), "RING", "ring", INK, lj::C_RG), choice(0, R(1006, 578, 248, 26), "", "gmode", INK);
  // the tabs
  static const char *TAB[4] = {"PINS", "SEQ / ARP", "EFFECTS", "RANDOMIZE"}; for (int i = 0; i < 4; i++) { auto *k = add<Key>(0, R(16 + i * 312, 616, 310, 28), TAB[i], [this, i] { showTab(i + 1); }, [this, i] { return tab == i + 1; }); k->tab = true; if (i == 1) k->lampN = 2, k->lamps = [this] { return (pr.get("seq") > 0.5f) | (pr.get("arp") > 0.5f) << 1; }; if (i == 2) k->lampN = 3, k->lamps = [this] { return (pr.get("fx1on") > 0.5f) | (pr.get("fx2on") > 0.5f) << 1 | (pr.get("fx3on") > 0.5f) << 2; }; }
  add<Pins>(1, R(16, 650, 1248, 200), pr);
  // SEQ
  auto pat = [this] { return jlimit(0, 15, roundToInt(pr.get("pattern")) - 1); };
  { StringArray n; for (int i = 1; i <= 16; i++) n.add(String(i)); flag(2, R(24, 654, 62, 26), "SEQ", "seq", CR), add<Choice>(2, R(94, 654, 372, 26), "", n, pat, [this](int i) { pr.set("pattern", (float)(i + 1)); }, INK); }
  recB = add<Key>(2, R(472, 654, 60, 26), "REC", [this] { pr.rec = !pr.rec.load(), recPos = 0; }, [this] { return pr.rec.load(); }, REC); add<Key>(2, R(534, 654, 60, 26), "REST", [this] { if (pr.rec) recNote(0); });
  add<Steps>(2, R(24, 684, 570, 80), pr)->which = pat;
  { const int y = 766, w = 70, h = 82; patKnob(R(24, y, w, h), "LENGTH", &lj::Pattern::len, 1, 16, lj::C_LE), patKnob(R(24 + w, y, w, h), "ROTATE", &lj::Pattern::rotate, 0, 15, lj::C_RO), patKnob(R(24 + w * 2, y, w, h), "RAND", &lj::Pattern::rand, 0, 100, lj::C_RA), patKnob(R(24 + w * 3, y, w, h), "CHANCE", &lj::Pattern::chance, 0, 100, lj::C_CH);
    patKnob(R(24 + w * 4, y, w, h), "RATCHET", &lj::Pattern::ratchet, 0, 100, lj::C_RC), patKnob(R(24 + w * 5, y, w, h), "OCTAVE", &lj::Pattern::octave, 0, 100, lj::C_OC), knob(2, R(24 + w * 6, y, w, h), "GATE", "seqgate", INK, lj::C_SG); }
  add<Choice>(2, R(522, 768, 72, 78), "", StringArray{"FWD", "REV", "PING", "WALK"}, [this, pat] { return pr.pattern(pat()).dir; }, [this, pat](int i) { auto q = pr.pattern(pat()); q.dir = i, pr.setPattern(pat(), q); }, INK)->perRow = 1;
  flag(2, R(624, 669, 62, 27), "ARP", "arp", CR), choice(2, R(694, 654, 230, 42), "ORDER", "arpmode", INK), choice(2, R(624, 702, 300, 42), "RATE (SEQ, ARP)", "arprate", INK), choice(2, R(624, 750, 150, 42), "OCTAVES", "arpoct", INK), flag(2, R(784, 764, 140, 28), "LATCH", "latch", INK), (void)0;
  { auto k = param("arpgate"); add<Choice>(2, R(624, 806, 300, 42), "ARP GATE", StringArray{"5%", "25%", "50%", "65%", "80%", "100%"}, [k] { static const float V[6] = {5, 25, 50, 65, 80, 100}; const float v = 5 + 95 * k.get(); int b = 0; for (int i = 1; i < 6; i++) if (std::abs(V[i] - v) < std::abs(V[b] - v)) b = i; return b; }, [this](int i) { static const float V[6] = {5, 25, 50, 65, 80, 100}; pr.set("arpgate", V[i]); }, INK); }
  choice(2, R(954, 654, 146, 42), "TEMPO", "sync", INK), flag(2, R(1116, 668, 140, 28), "WALK", "walk", CR), knob(2, R(954, 702, 96, 92), "BPM", "tempo", INK), knob(2, R(1058, 702, 96, 92), "LOW", "low", CR), knob(2, R(1162, 702, 94, 92), "HIGH", "high", CR), choice(2, R(954, 806, 302, 42), "WALK EVERY", "every", INK);
  // the effects
  for (int s = 0; s < lj::FXS; s++) {
    const int x = 16 + s * 420; const String id = "fx" + String(s + 1); flag(3, R(x + 8, 656, 52, 28), "ON", id + "on", INK);
    auto step = [this, id, s](int by) { pr.setFxType(s, (roundToInt(pr.get((id + "type").toRawUTF8())) + by + lj::X_COUNT) % lj::X_COUNT); };
    add<Key>(3, R(x + 66, 656, 28, 28), "<", [step] { step(-1); }), fxName[s] = add<Key>(3, R(x + 96, 656, 160, 28), "", [this, s] { fxMenu(s); }), add<Key>(3, R(x + 258, 656, 28, 28), ">", [step] { step(1); });
    add<FxView>(3, R(x + 8, 690, 392, 62), pr, s); int k = 0;
    for (auto *e : {"a", "b", "c", "d", "mix", "e"}) { const int kk = k; auto v = param(id + e); auto *q = pr.ap.getParameter(id + e); v.text = [this, id, kk, q] { const int t = roundToInt(pr.get((id + "type").toRawUTF8())); if (kk < 4 && !*lj::FX_K[t][kk]) return String("-"); char b[24]; lj::fxText(t, kk, q->convertFrom0to1(q->getValue()), b, sizeof b); return String(b); };
      fxK[s][k] = add<Knob>(3, R(x + 6 + k * 79, 756, 78, 90), pr, "", v, INK, k < 2 ? lj::C_X1 + s * 3 + k : k == 4 ? lj::C_X1 + s * 3 + 2 : -1), k++; }
  }
  // RANDOMIZE
  static const char *WHAT[6] = {"ALL", "CROSS", "WAVE", "FUNC", "RND", "DEPTH"}, *FC[lj::FACES + 1] = {"ALL", "SOUND", "FN, RND", "SHAPE", "SEQ", "EFFECTS"};
  auto dieKeys = [this](int x, int w, std::function<void(int)> go, std::function<bool()> on, std::function<void()> clear) {
    add<Key>(4, Rectangle<int>(x, 774, w, 38), "ROLL", [go] { go(1); }, on, CR); const int n = clear ? 3 : 2, q = w / n; add<Key>(4, Rectangle<int>(x, 818, q, 28), "<", [go] { go(-1); }), add<Key>(4, Rectangle<int>(x + q, 818, q, 28), "0", [go] { go(0); }); if (clear) add<Key>(4, Rectangle<int>(x + q * 2, 818, w - q * 2, 28), "CLR", clear); };
  for (int i = 0; i < lj::D_COUNT; i++) {
    Num v; v.get = [this, i] { return (float)pr.dice.amount[i] / 100.f; }, v.set = [this, i](float f) { pr.dice.amount[i] = roundToInt(f * 100); }, v.start = [] {}, v.stop = [this, i] { if (pr.dice.n[i]) pr.rethrow(); }, v.text = [this, i] { return String(pr.dice.amount[i]); }, v.def = 0.4f;
    const int x = 28 + i * 98; add<Knob>(4, R(x, 674, 88, 96), pr, WHAT[i], v, CR); dieKeys(x, 88, [this, i](int by) { pr.throwDice(i, by); }, [this, i] { return pr.dice.n[i] > 0; }, {});
  }
  for (int f = 0; f <= lj::FACES; f++) {
    Num v; v.get = [this, f] { return (float)pr.dice.pins[f] / 16.f; }, v.set = [this, f](float a) { pr.dice.pins[f] = roundToInt(a * 16); }, v.start = [] {}, v.stop = [this, f] { if (pr.dice.pn[f]) pr.rethrow(); }, v.text = [this, f] { return String(pr.dice.pins[f]); }, v.def = 0.25f;
    const int x = 652 + f * 102; add<Knob>(4, R(x, 674, 94, 96), pr, FC[f], v, CR); dieKeys(x, 94, [this, f](int by) { pr.throwPins(f, by); }, [this, f] { return pr.dice.pn[f] > 0; }, [this, f] { pr.clearPins(f); });
  }
  piano.setOctaveForMiddleC(4), piano.setKeyWidth(1280.f / 50), piano.setAvailableRange(24, 108), piano.setLowestVisibleKey(24), piano.setScrollButtonsVisible(false), piano.setBounds(0, 857, 1280, 55), stage.addAndMakeVisible(piano);
  stage.addChildComponent(cable), cable.setBounds(0, 0, W, H);
  { static bool once = false; if (!once) once = true, theme = kept().loadFileAsString().trim() == "light" ? 1 : 0; } tips.setLookAndFeel(&look), dress();
  for (auto &i : widgets) if (!dynamic_cast<Figure *>(i.w.get()) && !dynamic_cast<Curve *>(i.w.get()) && !dynamic_cast<Steps *>(i.w.get())) i.w->setBufferedToImage(true);
  piano.setBufferedToImage(true); setOpaque(true); showTab(1); setResizable(true, true), getConstrainer()->setFixedAspectRatio((double)W / H), setResizeLimits(W * 6 / 10, H * 6 / 10, W * 2, H * 2);
  float s = 1; if (auto *d = Desktop::getInstance().getDisplays().getPrimaryDisplay()) s = jlimit(0.65f, 1.f, (float)d->userBounds.getHeight() * 0.88f / H);
  setSize(roundToInt(W * s), roundToInt(H * s)), startTimerHz(30);
}
void Editor::resized() { stage.setTransform(AffineTransform::scale((float)getWidth() / W)); }
void Editor::showTab(int t) { tab = t; for (auto &i : widgets) if (i.tab) i.w->setVisible(i.tab == t); for (auto &s : fxSeen) s = -1; stage.repaint(); }
void Editor::dress() { // everything in the colours of the theme
  themeSeen = theme; look.dress(); using M = MidiKeyboardComponent; const bool l = themeSeen; auto set = [this](int id, Colour c) { piano.setColour(id, c); };
  set(M::whiteNoteColourId, Colour(l ? 0xfffbfcfc : 0xff343a3f)), set(M::blackNoteColourId, Colour(l ? 0xff4a5156 : 0xff0f1113)), set(M::keySeparatorLineColourId, Colour(l ? 0xffc6cacc : 0xff0f1113)), set(M::textLabelColourId, DIM), set(M::keyDownOverlayColourId, CA.withAlpha(0.8f)), set(M::mouseOverKeyOverlayColourId, CA.withAlpha(0.25f)), set(M::shadowColourId, Colours::transparentBlack);
  plates = Image(); for (auto &i : widgets) { if (auto *k = dynamic_cast<Knob *>(i.w.get())) k->face = Image(); i.w->repaint(); } piano.repaint(), stage.repaint();
}
void Editor::timerCallback() {
  if (themeSeen != theme) dress();
  const bool same = [&] { return pr.presetName == name->text; }(); if (!same) name->setText(pr.presetName);
  static const char *TY[lj::FXS] = {"fx1type", "fx2type", "fx3type"};
  for (int s = 0; s < lj::FXS; s++) if (const int t = jlimit(0, lj::X_COUNT - 1, roundToInt(pr.get(TY[s]))); t != fxSeen[s]) { fxSeen[s] = t, fxName[s]->setText(lj::FX_S[t]); { const bool sh = t == lj::X_SHIMMER; static const int ROOM[lj::FXK] = {0, 1, 2, 4, 5, 3}; for (int k = 0; k < lj::FXK; k++) { auto *q = fxK[s][k]; q->setLabel(k == 5 ? "AMOUNT" : k == 4 ? "MIX" : lj::FX_K[t][k]), q->setAlpha(k < 4 && !*lj::FX_K[t][k] ? 0.25f : 1.f), q->setBounds(sh ? Rectangle<int>(20 + s * 420 + ROOM[k] * 66, 756, 66, 90) : Rectangle<int>(22 + s * 420 + k * 79, 756, 78, 90)); if (k == 5) q->setVisible(sh && tab == 3); } } for (auto &i : widgets) if (dynamic_cast<Pins *>(i.w.get())) i.w->repaint(); }
  if (const int k = pr.chance; rndK[0]->isVisible() != (k == 1) || rndK[1]->isVisible() != (k == 2)) { rndK[0]->setVisible(k == 1), rndK[1]->setVisible(k == 2); for (auto &i : widgets) if (dynamic_cast<Pins *>(i.w.get())) i.w->repaint(); }
  for (int n; pr.recPop(n);) if (pr.rec) recNote(n);
  for (auto &i : widgets) if (i.w->isVisible()) i.w->poll();
}
void Editor::recNote(int note) {
  const int w = jlimit(0, 15, roundToInt(pr.get("pattern")) - 1); auto p = pr.pattern(w); if (!recPos) p.rotate = 0;
  p.note[recPos++] = (uint8_t)note, p.len = recPos, pr.setPattern(w, p); if (recPos >= lj::STEPS) pr.rec = false, recPos = 0;
}
void Editor::paintStage(Graphics &g) {
  g.fillAll(BG);
  auto plate = [&](Rectangle<int> q) { auto r = q.toFloat().expanded(3); if (q.getX() <= 16) r.setLeft(0); if (q.getRight() >= W - 16) r.setRight((float)W); g.setColour(PANEL), g.fillRoundedRectangle(r, 3.f); }; // planes with a fine seam between
  auto text = [&](const String &t, int x, int y, int w, Colour c = DIM, float h = 13, bool b = false) { g.setColour(c), g.setFont(font(h, b)), g.drawText(t, x, y, w, 18, Justification::left); };
  plate({0, 0, W, 54}), plate({436, 60, 408, 384}); if (tab == 1) plate({16, 648, 1248, 204});
  g.setColour(INK), g.setFont(font(27, true).withExtraKerningFactor(0.05f)), g.drawText("LISSAJOUS", 18, 8, 200, 28, Justification::left); text("oasi instruments", 19, 33, 180, DIM, 12.5f);
  text("VOICES", 580, 18, 48), text("QUALITY", 872, 18, 50);
  plate({16, 60, 284, 384}), plate({980, 60, 284, 384}), plate({308, 60, 120, 384}), plate({852, 60, 120, 384});
  text("A", 26, 64, 30, CA, 20, true), text("B", 990, 64, 30, CB, 20, true);
  auto route = [&](int x, bool right, Colour c) { Path p; const float y = 380, l = (float)x + 24, r = (float)x + 96; p.startNewSubPath(right ? l : r, y), p.lineTo(right ? r : l, y); p.startNewSubPath(right ? r - 8 : l + 8, y - 5), p.lineTo(right ? r : l, y), p.lineTo(right ? r - 8 : l + 8, y + 5); g.setColour(c), g.strokePath(p, PathStrokeType(1.6f)); g.setFont(font(13)), g.setColour(DIM), g.drawText(right ? "A bends B" : "B bends A", x + 10, 388, 100, 18, Justification::centred); };
  route(308, true, CA), route(852, false, CB);
  plate({16, 452, 272, 158}), plate({296, 452, 272, 158}), plate({576, 452, 152, 158}), plate({736, 452, 252, 158}), plate({996, 452, 268, 158});
  text("LOGIC", 588, 462, 60, CF, 16, true), text("GATE", 1008, 462, 60, INK, 16, true);
  if (tab == 2) plate({16, 648, 586, 204}), plate({610, 648, 328, 204}), plate({946, 648, 318, 204});
  if (tab == 3) { for (int i = 0; i < 3; i++) plate({16 + i * 420, 648, 408, 204}), text(String(i + 1), 16 + i * 420 + 384, 660, 20, DIM, 18, true); }
  if (tab == 4) plate({16, 648, 616, 204}), plate({640, 648, 624, 204}), text("How far a throw may move the knobs", 28, 652, 400), text("How many pins a throw puts in. The gate stays as it is", 652, 652, 500);
}
void Editor::fxMenu(int s) { PopupMenu m; static const int KINDS[4] = {lj::X_CHORUS, lj::X_DRIVE, lj::X_DELAY, lj::X_COUNT}; static const char *H[3] = {"MOVE", "SHAPE", "SPACE"}; const int now = roundToInt(pr.get(("fx" + String(s + 1) + "type").toRawUTF8())); for (int k = 0; k < 3; k++) { m.addSectionHeader(H[k]); for (int i = KINDS[k]; i < KINDS[k + 1]; i++) m.addItem(i + 1, lj::FX_S[i], true, i == now); }
  m.setLookAndFeel(&look), m.showMenuAsync(PopupMenu::Options().withTargetComponent(fxName[s]), [this, s, e = Component::SafePointer<Editor>(this)](int r) { if (e && r) pr.setFxType(s, r - 1), pr.set("fx" + String(s + 1) + "on", 1); }); }
void Editor::cached(Graphics &g) { // the plates and the engraving: once for each tab and size
  const float z = jlimit(1.f, 4.f, g.getInternalContext().getPhysicalPixelScaleFactor()); if (!plates.isValid() || platesTab != tab || platesAt != z) { plates = Image(Image::RGB, roundToInt(W * z), roundToInt(H * z), false), platesTab = tab, platesAt = z; Graphics q(plates); q.addTransform(AffineTransform::scale(z)); paintStage(q); }
  g.drawImage(plates, Rectangle<float>(0, 0, (float)W, (float)H));
}
Port *Editor::port(Rectangle<int> r, const String &n, std::function<int()> row) { auto *p = add<Port>(0, r, n, std::move(row)); p->move = [this, p](const MouseEvent &e, int w) { pull(p, e, w); }; return p; }
void Editor::pull(Port *p, const MouseEvent &e, int what) { // 0 taken, 1 on its way, 2 let go
  const auto at = stage.getLocalPoint(p, e.position); const int r = p->row();
  if (what == 0) { cable.row = r, cable.a = stage.getLocalPoint(p, p->plug()), cable.b = at, cable.over = nullptr, cable.setVisible(true), cable.toFront(false), cable.repaint(); return; }
  if (cable.row < 0) return;
  const auto was = Rectangle<float>(cable.a, cable.b).expanded(170); Widget *w = nullptr;
  for (auto &i : widgets) if (i.w->isVisible() && i.w->getBounds().toFloat().contains(at)) { if (i.w->drop >= 0) w = i.w.get(); if (auto *k = dynamic_cast<Key *>(i.w.get()); k && k->tab) for (int t = 0; t < 3; t++) if (at.x < (float)(16 + (t + 1) * 312)) { if (tab != t + 1) showTab(t + 1); break; } } // over a tab: it opens
  cable.b = at; if (w != cable.over) cable.over = w, cable.repaint(); else cable.repaint(was.getUnion(Rectangle<float>(cable.a, cable.b).expanded(170)).toNearestInt());
  if (what == 2) { if (w && !pr.pin(r, w->drop)) pr.setPin(r, w->drop, 50); cable.row = -1, cable.over = nullptr, cable.setVisible(false); tick(); }
}
void Editor::Cable::paint(Graphics &g) {
  if (row < 0) return;
  const auto c = rowColour(row); for (auto &i : e.widgets) if (i.w->isVisible() && i.w->drop >= 0) { const bool on = i.w.get() == over; const auto r = i.w->getBounds().toFloat().reduced(1); g.setColour(c.withAlpha(on ? 0.22f : 0.07f)), g.fillRoundedRectangle(r, 6.f), g.setColour(c.withAlpha(on ? 1.f : 0.35f)), g.drawRoundedRectangle(r, 6.f, on ? 1.8f : 1.f); }
  Path p; p.startNewSubPath(a), p.quadraticTo((a.x + b.x) / 2, jmax(a.y, b.y) + 30, b.x, b.y); g.setColour(SHADE), g.strokePath(p, PathStrokeType(5.f), AffineTransform::translation(0, 2)), g.setColour(c), g.strokePath(p, PathStrokeType(3.f)); g.fillEllipse(Rectangle<float>(11, 11).withCentre(b));
  if (over) { const int now = e.pr.pin(row, over->drop); const String t = String(lj::ROW_S[row]) + " > " + over->getTitle() + "  " + String(now ? now : 50); const auto f = font(15, true); const float w = GlyphArrangement::getStringWidth(f, t) + 18; const auto r = Rectangle<float>(w, 24).withCentre({jlimit(w / 2 + 4, (float)W - w / 2 - 4, b.x), jmax(16.f, b.y - 24)}); g.setColour(c), g.fillRoundedRectangle(r, 5.f), g.setColour(ONINK), g.setFont(f), g.drawText(t, r, Justification::centred, false); }
}
void Editor::test(int row, Point<int> from, Point<int> to, bool let) { for (auto &i : widgets) if (auto *p = dynamic_cast<Port *>(i.w.get()); p && p->row() == row) { const auto now = Time::getCurrentTime(); auto ev = [&](Point<int> q) { const auto o = p->getLocalPoint(&stage, q).toFloat(); return MouseEvent(Desktop::getInstance().getMainMouseSource(), o, ModifierKeys::leftButtonModifier, 0, 0, 0, 0, 0, p, p, now, o, now, 1, true); }; pull(p, ev(from), 0), pull(p, ev(to), 1); if (let) pull(p, ev(to), 2); return; } }
void Editor::menu() { PopupMenu m; for (int i = 0; i < lj::FACTORIES; i++) m.addItem(i + 1, lj::FACTORY[i].name, true, pr.presetName == lj::FACTORY[i].name); m.setLookAndFeel(&look), m.showMenuAsync(PopupMenu::Options().withTargetComponent(name), [this, s = Component::SafePointer<Editor>(this)](int r) { if (s && r) pr.loadPreset(r - 1); }); }
static File folder() { auto f = File::getSpecialLocation(File::userDocumentsDirectory).getChildFile("LISSAJOUS"); f.createDirectory(); return f; }
void Editor::save() {
  chooser = std::make_unique<FileChooser>("Save the sound", folder().getChildFile(File::createLegalFileName(pr.presetName) + ".lissajous"), "*.lissajous");
  chooser->launchAsync(FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting, [this](const FileChooser &c) { const auto f = c.getResult(); if (f == File()) return; pr.presetName = f.getFileNameWithoutExtension(); if (!pr.toXml()->writeTo(f)) AlertWindow::showMessageBoxAsync(MessageBoxIconType::WarningIcon, "LISSAJOUS", "Not saved: " + f.getFullPathName()); });
}
void Editor::load() {
  chooser = std::make_unique<FileChooser>("Load a sound", folder(), "*.lissajous");
  chooser->launchAsync(FileBrowserComponent::openMode | FileBrowserComponent::canSelectFiles, [this](const FileChooser &c) { const auto f = c.getResult(); if (f == File()) return; if (auto x = XmlDocument::parse(f)) pr.fromXml(*x), pr.presetName = f.getFileNameWithoutExtension(); });
}
