// Checks what the plugin adds to the website's synth: following the song, all MIDI notes, the pedal and running out of voices.
#include "../src/Settings.h"
#include <chrono>
#include <cstdio>
#include <vector>
using namespace zebra;
static int bad = 0;
static void check(bool ok, const char* what) { printf("%s  %s\n", ok ? "pass" : "FAIL", what); bad += !ok; }
static const double kRate = 48000;
struct Rig
{
  Synth s; std::vector<double> l, r; double at = 0;
  Panel p; Rig() { s.reset(kRate); p.vol1 = .6; p.level = 1; p.cutoff = 12; p.arpGate = .5; }
  void go() { s.setPanel(p); }
  double run(int n) { l.resize(n); r.resize(n); s.process(l.data(), r.data(), n); double m = 0; for (double x : l) m = std::isfinite(x) ? std::max(m, std::abs(x)) : 99; return m; }
};
// Plays an arpeggio against the song and lists the quarter notes at which steps start.
static std::vector<double> steps(double bpm, double length, double from, double noteAt, int block, double quarters)
{
  Rig g; g.p.arp = g.p.arpSync = true; g.p.arpStep = length; g.go();
  std::vector<double> out; int last = -1; double pos = from; bool on = false;
  const double each = bpm / 60 / kRate;
  while (pos < from + quarters)
  {
    g.s.setSong(true, pos, bpm);
    for (int i = 0; i < block; i++, pos += each)
    {
      if (!on && pos >= noteAt - 1e-9) { on = true; g.s.noteOn(60, Synth::kMidi); g.s.noteOn(64, Synth::kMidi); }
      g.run(1); const int now = g.s.soundingNote(); if (now != last && now >= 0) out.push_back(pos); last = now;
    }
  }
  return out;
}
int main()
{
  for (double bpm : {87., 120., 174.}) for (int k = 0; k < 7; k++)
  {
    const auto v = steps(bpm, kSteps[k], 4, 4, 441, 8); bool ok = v.size() == size_t(std::lround(8 / kSteps[k])) || v.size() == size_t(std::lround(8 / kSteps[k])) + 1; double worst = 0;
    for (size_t i = 0; i < v.size(); i++) worst = std::max(worst, std::abs(v[i] - 4 - i * kSteps[k]) * 60 / bpm * 1000);
    char t[99]; snprintf(t, 99, "%g BPM, step %.3f: %zu steps, at most %.3f ms off the grid", bpm, kSteps[k], v.size(), worst); check(ok && worst < .2, t);
  }
  { const auto v = steps(120, .5, 4, 4.1, 64, 4); check(v.size() > 2 && std::abs(v[0] - 4.1) < .01 && std::abs(v[1] - 4.5) < .01, "a note between steps plays at once, then joins the grid"); }
  { const auto v = steps(120, .5, 4, 4.49, 64, 4); check(v.size() > 2 && std::abs(v[0] - 4.5) < .01 && std::abs(v[1] - 5) < .01, "a note just before a step waits for it"); }
  { Rig g; g.p.arp = g.p.arpSync = true; g.go(); g.s.setSong(false, 0, 120); g.s.noteOn(60, Synth::kMidi); int n = 0, last = -1; for (int i = 0; i < 96000; i++) { g.run(1); int k = g.s.soundingNote(); n += k != last && k >= 0; last = k; } check(n == 8 || n == 9, "with the song stopped it keeps the song's tempo"); }
  { Rig g; g.go(); g.s.noteOn(60, Synth::kMidi); g.run(9600); g.s.setPedal(true); g.s.noteOff(60, Synth::kMidi); g.run(48000); const double held = g.run(4800); g.s.setPedal(false); g.run(96000); check(held > .1 && g.run(4800) < .001 && !g.s.heldNotes(), "the pedal holds a note and lets it go"); }
  { Rig g; g.go(); g.s.noteOn(60, Synth::kScreen); g.s.noteOn(60, Synth::kMidi); g.s.noteOff(60, Synth::kMidi); g.run(96000); check(g.run(4800) > .1, "a latched note survives the same MIDI note ending"); }
  { Rig g; g.go(); double m = 0; for (int i = 0; i < 128; i++) { g.s.noteOn(i, Synth::kMidi); m = std::max(m, g.run(480)); } m = std::max(m, g.run(48000)); check(m > .01 && m <= 1, "all 128 notes at once stay in range"); g.s.release(7); g.run(480000); check(g.run(480) < .001, "and all stop"); }
  { bool ok = true; for (double rate : {44100., 88200., 96000., 192000.}) { Synth s; s.reset(rate); Panel p; p.vol1 = .6; p.level = 1; s.setPanel(p); s.noteOn(69, Synth::kMidi); std::vector<double> l(size_t(rate + .5) + 0u), r(l); s.process(l.data(), r.data(), int(l.size())); int n = 0; for (size_t i = l.size() / 2; i + 1 < l.size(); i++) n += l[i] <= 0 && l[i + 1] > 0; ok &= std::abs(n - 220) <= 1; } check(ok, "A stays at 440 Hz at every sample rate"); }
  { Rig g; g.p.vol2 = g.p.vol3 = .5; g.p.chorus = 1; g.p.chorusDepth = .5; g.go(); for (int i = 0; i < 24; i++) g.s.noteOn(48 + i, Synth::kMidi); auto t = std::chrono::steady_clock::now(); for (int i = 0; i < 1000; i++) g.run(480); const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t).count(); printf("info  24 notes use %.1f%% of one core here\n", s * 10); }
  return bad ? 1 : 0;
}
