# LISSAJOUS (VST3 / AU / standalone), beta

![LISSAJOUS, dark](docs/dark.png)

Two oscillators that bend each other, and a screen that draws what they do. A low-pass gate, two functions of time, three kinds of chance, a board of
pins and three effects in a row. After [LISSAJOUS for the FM-1](https://github.com/shipbuilding/lissajous-fm1), inspired by Buchla's complex
oscillators; it is not a copy of any instrument, and not affiliated with Buchla. By oasi instruments. [日本語](README_ja.md)

**This is a beta (0.4.1).** Sounds and projects saved with it may not open the same way in a later version. Tested by its author on one Mac
(Apple silicon). The Windows, Linux and Intel Mac builds are made and checked by machine only: please report what you find in Issues.

## Install

Take the file for your system from [Releases](https://github.com/shipbuilding/lissajous-vst/releases).

| | VST3 | AU |
|---|---|---|
| macOS 11 or later | `~/Library/Audio/Plug-Ins/VST3` | `~/Library/Audio/Plug-Ins/Components` |
| Windows 10 or later, 64 bit | `C:\Program Files\Common Files\VST3` | |
| Linux, 64 bit | `~/.vst3` | |

The standalone app needs no install. Then let your host scan its plugins again.

The builds are not signed with a paid certificate. macOS will stop them the first time: allow LISSAJOUS under System Settings, Privacy & Security, or
build it yourself (below). Windows SmartScreen may warn about the app.

- The sound is worked out anew, in floating point, at 4, 8 or 16 times the host's rate, with a linear-phase filter down.
- MONO, 2, 4 or 8 voices; SEQ (16 patterns), ARP, RANDOMIZE; the host's tempo or its own, which can walk.
- Three effect slots, thirteen kinds: CHORUS FLANGER PHASER PAN, DRIVE CRUSH FILTER EQ COMP, DELAY TAPE REVERB SHIMMER. Pins reach them.
- `core/` is plain C++17 with no framework: it can go into other instruments.

## Build

    cmake -S . -B build -DCMAKE_BUILD_TYPE=Release     # fetches JUCE 9.0.7
    cmake --build build --config Release

On Windows add `-T ClangCL` to the first line (the sound is much lighter with Clang). On a Mac without CMake: `sh tools/build_mac.sh` (it fetches CMake into `build/`, and installs nothing in the system).

![LISSAJOUS, light: a source on its way to a knob](docs/light.png)

## On the screen

Drag a knob up or down; Shift: fine; double click: its default. FREQ comes to rest at the simple ratios (not with Shift).
A pin: click to put it in or take it out, drag for its depth, below zero turns it over. Colour says what moves a thing: A blue, B orange,
the functions green, chance yellow. A step of SEQ: drag for the note, double click for a rest. REC writes the notes you play as steps.
MIDI: bend ±2, CC1 WHEEL, pressure AFTER, CC74 B TIMBRE, CC71 A>B.

SCOPE and HOME under the big screen choose what it shows: the figure, or the FM-1's picture of the whole patch. DARK and LIGHT are at the top;
the choice is kept for every window.
Take FUNC 1, FUNC 2, SUM, MAX, RANDOM, VELO, WHEEL or AFTER by its plug and drop it on a knob, or on FM, AM, TIMBRE: a pin goes in, depth 50.
Over a tab the tab opens. The dots under a knob are what is pinned to it: drag one for its depth, double click takes it out. Outside the scale:
how far each source can take the knob, and where it is now.

## Licence

The fonts in `plugin/fonts` (B612 Mono, IBM Plex Sans Condensed) are under the SIL Open Font License 1.1.
This code: GPL-3.0-only (`LICENSE`). It is built with [JUCE](https://juce.com), used under the AGPLv3; so a built plugin is under the AGPLv3 (`LICENSE-AGPL.txt`) with
the GPLv3 parts under their own licence (section 13 of both). VST is a trademark of Steinberg Media Technologies GmbH.
