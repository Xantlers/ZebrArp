#pragma once
// Every control on the panel, in the order that songs save them. Add new ones at the end only, or old songs will load wrongly.
// The names in kIds are the ids of the same controls on the page, and tools/make-page.py copies this list into it.
#include "Synth.h"

namespace zebra {

enum Id
{
  kTune, kGlide, kMix, kToneMod, kLfoMod, kOscMod, kThird, kRange1, kTune1, kWave1, kRange2, kTune2, kWave2, kRange3, kTune3, kWave3,
  kVol1, kVol2, kVol3, kOn1, kOnExt, kOn2, kOnNoise, kOn3, kVolExt, kVolNoise, kPink,
  kFilterMod, kFollow1, kFollow2, kCutoff, kEmphasis, kContour, kToneAttack, kToneDecay, kToneSustain, kLoudAttack, kLoudDecay, kLoudSustain,
  kArp, kArpRate, kArpShape, kArpOctaves, kArpGate, kArpSync, kArpStep, kChorus, kChorusRate, kChorusDepth, kChorusWidth,
  kVolume, kMain, kA440, kPower, kPhones, kJack, kLfo, kGlideOn, kDecayOn, kOctave, kBend, kMod, kLatch,
  kCount
};

constexpr const char* kIds[kCount] = {
  "tune", "glide", "mix", "toneMod", "lfoMod", "oscMod", "third", "range1", "tune1", "wave1", "range2", "tune2", "wave2", "range3", "tune3", "wave3",
  "vol1", "vol2", "vol3", "on1", "onExt", "on2", "onNoise", "on3", "volExt", "volNoise", "pink",
  "filterMod", "follow1", "follow2", "cutoff", "emphasis", "contour", "toneAttack", "toneDecay", "toneSustain", "loudAttack", "loudDecay", "loudSustain",
  "arp", "arpRate", "arpShape", "arpOctaves", "arpGate", "arpSync", "arpStep", "chorus", "chorusRate", "chorusDepth", "chorusWidth",
  "volume", "main", "a440", "power", "phones", "jack", "lfo", "glideOn", "decayOn", "octave", "bend", "mod", "latch",
};

// Times grow the way they do on the original's dials: 10 ms, 200 ms, 600 ms, 1 s, 5 s, 10 s.
inline double seconds(double v)
{
  static constexpr double times[] = {.01, .2, .6, 1, 5, 10};
  const int i = std::min(4, int(v / 2)); const double t = v / 2 - i;
  return times[i] * std::pow(times[i + 1] / times[i], t);
}
inline double loudness(double v) { return (v / 10) * (v / 10); }
inline double gateOf(double v) { return .1 + v * .085; }
inline double swayOf(double v) { return .05 * std::pow(120, v / 10); }
inline double rateOf(double v) { return .05 * std::pow(2000, v / 10); }
// Quarter notes in each arpeggio step: 1/2, 1/4, 1/8, 1/8 triplet, 1/16, 1/16 triplet, 1/32.
constexpr double kSteps[] = {2, 1, .5, 1 / 3., .25, 1 / 6., .125};

// Turns knob positions into real units, as panel() does on the page. get(id) gives a control's value.
// wheel and lever are a MIDI keyboard's modulation wheel, 0 to 1, and pitch bend, -1 to 1, which add to the ones on screen.
template <class Get> Panel panelFrom(Get get, double wheel = 0, double lever = 0)
{
  const auto on = [&](Id id) { return get(id) > .5; };
  const auto at = [&](Id id) { return int(std::lround(get(id))); };
  const auto vol = [&](Id sw, Id knob) { return on(sw) ? loudness(get(knob)) : 0.; };
  static constexpr double octaves[] = {-72, -24, -12, 0, 12, 24};
  Panel p;
  p.tune = get(kTune); p.glide = on(kGlideOn) && get(kGlide) > 0 ? seconds(get(kGlide) * .8) / 3 : 0; p.mix = get(kMix) / 10; p.toneMod = on(kToneMod); p.noiseMod = !on(kLfoMod);
  p.oscMod = on(kOscMod); p.third = on(kThird); p.range1 = octaves[at(kRange1)]; p.range2 = octaves[at(kRange2)]; p.range3 = octaves[at(kRange3)];
  p.tune1 = get(kTune1); p.tune2 = get(kTune2); p.tune3 = get(kTune3); p.wave1 = at(kWave1); p.wave2 = at(kWave2); p.wave3 = at(kWave3) == 1 ? 6 : at(kWave3);
  p.vol1 = vol(kOn1, kVol1); p.vol2 = vol(kOn2, kVol2); p.vol3 = vol(kOn3, kVol3); p.volExt = vol(kOnExt, kVolExt); p.volNoise = vol(kOnNoise, kVolNoise); p.pink = on(kPink);
  p.filterMod = on(kFilterMod); p.follow = (on(kFollow1) ? 1 / 3. : 0) + (on(kFollow2) ? 2 / 3. : 0); p.cutoff = std::log2(640.) + get(kCutoff); p.emphasis = get(kEmphasis) * .43; p.contour = get(kContour) * .5;
  p.toneAttack = seconds(get(kToneAttack)); p.toneDecay = seconds(get(kToneDecay)); p.toneSustain = get(kToneSustain) / 10; p.loudAttack = seconds(get(kLoudAttack)); p.loudDecay = seconds(get(kLoudDecay)); p.loudSustain = get(kLoudSustain) / 10;
  p.level = !on(kPower) ? 0 : on(kJack) ? loudness(get(kPhones)) * 2 : on(kMain) ? loudness(get(kVolume)) * 2 : 0;
  p.a440 = on(kA440) && on(kPower); p.lfo = rateOf(get(kLfo)); p.decaySwitch = on(kDecayOn); p.octave = at(kOctave);
  p.arp = on(kArp); p.arpRate = get(kArpRate) / 30; p.arpShape = at(kArpShape); p.arpOctaves = at(kArpOctaves); p.arpGate = gateOf(get(kArpGate)); p.arpSync = on(kArpSync); p.arpStep = kSteps[at(kArpStep)];
  p.chorus = on(kChorus) ? 1 : 0; p.chorusRate = swayOf(get(kChorusRate)); p.chorusDepth = get(kChorusDepth) / 10; p.width = get(kChorusWidth) / 5;
  p.bend = get(kBend) + lever * 2; p.mod = loudness(std::min(10., get(kMod) + wheel * 10));
  return p;
}

}
