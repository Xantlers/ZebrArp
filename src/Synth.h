#pragma once
// The ZebrArp sound engine. Nothing here knows about iPlug2, so it can move to another framework as it is.
// It is the same synth as on the website (makeSynth in zebrarp/index.html): three oscillators, mixer, a four-stage
// ladder filter, loudness, then an arpeggiator and a stereo chorus. tests/parity.sh checks that the two still match.
// What the plugin adds: the full range of MIDI notes, a sustain pedal, and an arpeggiator that can follow the song.
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace zebra {

constexpr double kPi = 3.14159265358979323846;

// The panel in real units: octaves, semitones, seconds and loudness from 0 to 1.
struct Panel
{
  double tune = 0, glide = 0, mix = 1, range1 = 0, range2 = 0, range3 = 0, tune1 = 0, tune2 = 0, tune3 = 0;
  double vol1 = 0, vol2 = 0, vol3 = 0, volExt = 0, volNoise = 0, follow = 0, cutoff = 9, emphasis = 0, contour = 0;
  double toneAttack = .01, toneDecay = 1, toneSustain = 1, loudAttack = .01, loudDecay = 1, loudSustain = 1, level = 0, lfo = 1;
  double arpRate = 4, arpGate = .6, chorus = 0, chorusRate = 1, chorusDepth = 0, width = 1, bend = 0, mod = 0;
  double arpStep = .5; // Quarter notes in each arpeggio step, for when it follows the song.
  int wave1 = 0, wave2 = 0, wave3 = 0, octave = 0, arpShape = 0, arpOctaves = 1;
  bool toneMod = false, noiseMod = false, oscMod = false, third = true, pink = false, filterMod = false, a440 = false, decaySwitch = true, arp = false, arpSync = false;
};

class Synth
{
public:
  // A note can be held from more than one place at once.
  enum Source : uint8_t { kScreen = 1, kMidi = 2, kPedal = 4 };
  static constexpr int kVoices = 24, kTick = 4;
  struct Held { int note; uint8_t from; };

  // Tests set fixed, which replaces every random number with a half.
  bool fixed = false;

  void reset(double sampleRate)
  {
    rate = sampleRate; dt = kTick / rate; low = 1 - std::exp(-2 * kPi * 250 / rate); ease = 1 - std::exp(-dt / .012);
    ready = false; heldCount = 0; pedal = false; octave = 0; arping = false; beat = 1; place = -1; turn = 0; playing = nullptr; sounding = -1; waiting = true; lastStep = 0;
    lfo = random(); a440 = level = 0; share = 1; hasLast = false; hot = 0;
    std::fill(line, line + 4096, 0.f); deep = sweep = reach = p0 = p1 = p2 = dcIn = dcOut = 0; head = 0; left = 0;
    for (auto& v : voices) { v = Voice(); for (auto& p : v.phase) p = random(); }
  }

  void setPanel(const Panel& p)
  {
    want = p;
    if (!ready) { now = p; ready = true; }
    // Changing the octave moves the notes that are already sounding too.
    if (want.octave != octave)
    {
      const int by = want.octave - octave, lift = std::max(0, want.octave) - std::max(0, octave); octave = want.octave;
      for (auto& v : voices) if (v.on) { v.key += 12 * by; v.lift += lift; }
      lastPitch += 12 * by;
    }
    if (want.arp != arping) { arping = want.arp; hush(); beat = 1; place = -1; waiting = true; }
    follow();
  }

  void noteOn(int note, Source from)
  {
    if (note < 0 || note > 127) return;
    const bool fresh = !heldCount;
    if (Held* h = find(note)) h->from |= from;
    else held[heldCount++] = {note, uint8_t(from)};
    if (fresh) { beat = 1; place = -1; waiting = true; }
    follow();
  }
  void noteOff(int note, Source from)
  {
    if (Held* h = find(note))
    {
      if (from == kMidi && pedal && h->from & kMidi) h->from |= kPedal;
      h->from &= ~from; prune(); follow();
    }
  }
  void setPedal(bool down) { pedal = down; if (!down) release(kPedal); }
  // Lets go of everything held from the given places.
  void release(int from) { for (int i = 0; i < heldCount; i++) held[i].from &= ~from; prune(); follow(); }

  // Where the song is, in quarter notes, at the next sample.
  void setSong(bool running, double quarter, double bpm) { songRuns = running; tempo = bpm; song = quarter + left * bpm / 60 / rate; }

  template <class T> void process(T* l, T* r, int frames)
  {
    for (int i = 0; i < frames; i++)
    {
      if (!left) { tick(); left = kTick; }
      l[i] = T(outL[kTick - left]); r[i] = T(outR[kTick - left]); left--;
    }
  }

  bool isHot() const { return hot > 1.9; }
  int soundingNote() const { return sounding; }
  int heldNotes() const { return heldCount; }
  const Held& heldAt(int i) const { return held[i]; }

private:
  struct Voice
  {
    bool on = false, live = false, loudUp = false, toneUp = false;
    int id = -1; // The held note that this voice plays, or -1 for a step of an arpeggio.
    double key = 0, lift = 0, pitch = 60, phase[3] = {}, drift[3] = {}, loud = 0, tone = 0, amp = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, out = 0, third = 0;
    uint32_t born = 0;
  };

  double random()
  {
    if (fixed) return .5;
    seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
    return seed / 4294967296.;
  }
  static double hz(double pitch) { return 440 * std::exp2((pitch - 69) / 12); }
  Held* find(int note) { for (int i = 0; i < heldCount; i++) if (held[i].note == note) return &held[i]; return nullptr; }
  void prune() { int n = 0; for (int i = 0; i < heldCount; i++) if (held[i].from) held[n++] = held[i]; heldCount = n; }
  void hush() { for (auto& v : voices) v.on = false; playing = nullptr; sounding = -1; }

  void start(Voice& v, int id, double key, double lift = 0)
  {
    v.on = v.loudUp = v.toneUp = true; v.id = id; v.key = key; v.lift = lift + std::max(0, octave); v.born = ++births;
    if (!v.live) { v.pitch = want.glide > 0 && hasLast ? lastPitch : key; v.live = true; v.loud = v.tone = v.amp = v.s1 = v.s2 = v.s3 = v.s4 = v.out = 0; }
    lastPitch = key; hasLast = true;
  }
  // The voice for a note: the one still fading from it, or a silent one, or else the quietest that was let go, or the oldest.
  Voice& pick(int note)
  {
    for (auto& v : voices) if (v.live && v.id == note) return v;
    for (int i = 0; i < kVoices; i++) { Voice& v = voices[(note + i) % kVoices]; if (!v.live) return v; }
    Voice* best = nullptr;
    for (auto& v : voices) if (!v.on && (!best || v.loud < best->loud)) best = &v;
    if (!best) { best = voices; for (auto& v : voices) if (v.born < best->born) best = &v; }
    return *best;
  }
  // Makes the voices match the held notes. A note that lost its voice to a newer one stays silent until it is played again.
  void follow()
  {
    if (arping) { if (!heldCount) hush(); return; }
    for (auto& v : voices) if (v.on && !find(v.id)) v.on = false;
    for (int i = 0; i < 128; i++) if (!find(i)) voiced[i] = false;
    for (int i = 0; i < heldCount; i++)
    {
      const int note = held[i].note;
      bool on = false; for (auto& v : voices) if (v.on && v.id == note) on = true;
      if (!on && !(voiced[note] && heldCount > kVoices)) start(pick(note), note, note + 12 * octave);
      voiced[note] = true;
    }
  }

  // The next note of the arpeggio, leaving out any too high to hear. arpShape is 0 up, 1 down, 2 up and down, 3 random, 4 in the order the notes were played.
  void advance()
  {
    int keys[128], n = 0;
    for (int i = 0; i < heldCount; i++) keys[i] = held[i].note;
    if (want.arpShape != 4) std::sort(keys, keys + heldCount);
    for (int o = 0; o < want.arpOctaves; o++) for (int i = 0; i < heldCount; i++)
    {
      const int note = keys[i] + 12 * (o + octave);
      if (note < 132) run[n++] = {keys[i], note, o};
    }
    if (playing) { playing->on = false; playing = nullptr; sounding = -1; }
    if (!n) return;
    if (want.arpShape == 1) std::reverse(run, run + n);
    if (want.arpShape == 2) for (int i = n - 2, m = n; i > 0; i--) { run[m++] = run[i]; n = m; }
    place = want.arpShape == 3 && n > 1 && place >= 0 ? (place + 1 + int(random() * (n - 1))) % n : (place + 1) % n;
    // Each step takes the next voice, so that the last note can still fade out underneath.
    turn = (turn + 1) % kVoices; playing = &voices[turn]; start(*playing, -1, run[place].note, run[place].octave); sounding = run[place].id;
  }

  // Rounds off the jump in a wave, which would otherwise ring with false high notes.
  static double blep(double t, double d)
  {
    if (t < d) { t /= d; return t + t - t * t - 1; }
    if (t > 1 - d) { t = (t - 1) / d; return t * t + t + t + 1; }
    return 0;
  }
  static double saw(double t, double d) { return 2 * t - 1 - blep(t, d); }
  static double triangle(double t) { return 1 - 4 * std::abs(t - .5); }
  static double pulse(double t, double d, double w) { return (t < w ? 1 : -1) + blep(t, d) - blep(t < w ? t + 1 - w : t - w, d) - 2 * w + 1; }
  // 0 triangle, 1 shark's fin, 2 saw, 3 square, 4 wide pulse, 5 narrow pulse, 6 backwards saw.
  static double wave(int shape, double t, double d)
  {
    switch (shape)
    {
      case 0: return triangle(t);
      case 1: return .5 * triangle(t) + .5 * saw(t, d);
      case 2: return saw(t, d);
      case 3: return pulse(t, d, .5);
      case 4: return pulse(t, d, .3);
      case 5: return pulse(t, d, .15);
      default: return -saw(t, d);
    }
  }
  // One step of an envelope. The rise is a straight line, the falls are curves, as in the original.
  static double step(double x, bool up, bool on, double rise, double fall, double sustain, double release) { return !on ? x - x * release : up ? x + rise : x + (sustain - x) * fall; }
  double late(double by) const { const double t = head - by + 4096; const int i = int(t); const double f = t - i; return line[i & 4095] * (1 - f) + line[(i + 1) & 4095] * f; }

  void arpeggiate()
  {
    const Panel& w = want;
    if (w.arpSync && songRuns)
    {
      // Steps start on the song's own grid. A first note that comes between two of them plays at once, unless the next is close.
      const double at = song / w.arpStep + 1e-7, step = std::floor(at), part = at - step;
      if (heldCount && (step != lastStep || (waiting && part < std::min(.5, w.arpGate)))) { advance(); waiting = false; }
      else if (playing && part >= w.arpGate) { playing->on = false; playing = nullptr; sounding = -1; }
      lastStep = step; beat = part;
      return;
    }
    if (!heldCount) return;
    beat += dt * stepRate();
    if (beat >= 1) { beat = std::fmod(beat, 1.); advance(); waiting = false; }
    else if (playing && beat >= w.arpGate) { playing->on = false; playing = nullptr; sounding = -1; }
  }
  double stepRate() const { return want.arpSync ? tempo / 60 / want.arpStep : want.arpRate; }

  void tick()
  {
    double out[kTick] = {};
    if (!ready) { std::fill(outL, outL + kTick, 0.); std::fill(outR, outR + kTick, 0.); return; }
    const Panel& w = want; Panel& n = now;
    int count = 0;
    for (auto& v : voices) if (v.on) count++;
    const double shareWant = 1 / std::sqrt(std::max(1, count));
    // Slow fades would swallow a quick arpeggio, so its notes rise and fall within a step at the most.
    const double span = arping ? 1 / stepRate() : 1e30, loudRise = dt / std::min(w.loudAttack, span * .3), toneRise = dt / std::min(w.toneAttack, span * .3);
    const double loudRelease = 1 - std::exp(-dt / (w.decaySwitch ? std::min(w.loudDecay / 3, span * .5) : .015)), toneRelease = 1 - std::exp(-dt / (w.decaySwitch ? std::min(w.toneDecay / 3, span * .5) : .015));
    const double loudFall = 1 - std::exp(-dt * 3 / w.loudDecay), toneFall = 1 - std::exp(-dt * 3 / w.toneDecay), slide = w.glide > 0 ? 1 - std::exp(-dt / w.glide) : 1;
    // The chorus sways the pitch by the same amount at any speed, about 20 cents at most.
    const double reachWant = w.chorusDepth * std::min(.005, .012 / (2 * kPi * w.chorusRate)) * rate;

    static constexpr double Panel::* kSmooth[] = {&Panel::tune, &Panel::mix, &Panel::vol1, &Panel::vol2, &Panel::vol3, &Panel::volExt, &Panel::volNoise, &Panel::cutoff, &Panel::emphasis, &Panel::contour, &Panel::mod, &Panel::bend, &Panel::tune1, &Panel::tune2, &Panel::tune3, &Panel::chorus, &Panel::width};
    for (auto k : kSmooth) n.*k += (w.*k - n.*k) * ease;
    lfo = std::fmod(lfo + w.lfo * dt, 1.);
    if (arping) arpeggiate();
    song += tempo / 60 * dt;

    double white[kTick], pink[kTick];
    for (int i = 0; i < kTick; i++)
    {
      const double r = random() * 2 - 1; white[i] = r;
      p0 = .99765 * p0 + r * .099046; p1 = .963 * p1 + r * .2965164; p2 = .57 * p2 + r * 1.0526913;
      pink[i] = (p0 + p1 + p2 + r * .1848) * .3;
    }
    const double* noise = w.pink ? pink : white; const double modB = w.noiseMod ? pink[0] : triangle(lfo);
    for (auto& v : voices)
    {
      if (!v.live) continue;
      v.loud = step(v.loud, v.loudUp, v.on, loudRise, loudFall, w.loudSustain, loudRelease); if (v.loud >= 1) { v.loud = 1; v.loudUp = false; }
      v.tone = step(v.tone, v.toneUp, v.on, toneRise, toneFall, w.toneSustain, toneRelease); if (v.tone >= 1) { v.tone = 1; v.toneUp = false; }
      if (!v.on && v.loud < 1e-4 && v.amp < 1e-4) { v.live = false; v.loud = 0; continue; }

      const double mod = ((w.toneMod ? v.tone : v.third) * (1 - n.mix) + modB * n.mix) * n.mod, bent = w.oscMod ? mod * 7 : 0;
      v.pitch = w.glide > 0 ? v.pitch + (v.key - v.pitch) * slide : v.key;
      // The first oscillator stays exactly where it is tuned. The other two wander by up to about a cent, which keeps a drone alive.
      for (int o = 1; o < 3; o++) v.drift[o] += (random() - .5) * .0012 - v.drift[o] * dt * .7;
      const double base = v.pitch + n.tune + n.bend, third = w.third ? base + bent : 60 + n.tune;
      const double d1 = std::min(.45, hz(base + w.range1 + n.tune1 + bent) / rate), d2 = std::min(.45, hz(base + w.range2 + n.tune2 + bent + v.drift[1]) / rate), d3 = std::min(.45, hz(third + w.range3 + n.tune3 + v.drift[2]) / rate);

      // Each octave up lifts the filter with it, or the top ones would be too dull to hear.
      const double cut = std::exp2(n.cutoff + v.lift * std::max(0., 1 - w.follow) + n.contour * v.tone + w.follow * (v.pitch - 60) / 12 + (w.filterMod ? mod * 2.5 : 0));
      const double g = std::tan(kPi * std::min(.45, std::max(14., cut) / rate)), G = g / (1 + g), G4 = G * G * G * G, k = n.emphasis, makeup = 1 + .35 * k;
      for (int i = 0; i < kTick; i++)
      {
        double &a = v.phase[0], &b = v.phase[1], &c = v.phase[2];
        a += d1; if (a >= 1) a--;
        b += d2; if (b >= 1) b--;
        c += d3; if (c >= 1) c--;
        v.third = wave(w.wave3, c, d3);
        const double x = wave(w.wave1, a, d1) * n.vol1 + wave(w.wave2, b, d2) * n.vol2 + v.third * n.vol3 + noise[i] * n.volNoise + v.out * n.volExt * 3;
        hot = std::max(hot, std::abs(x));
        // The ladder: four gentle filters in a row, with the end fed back to the start.
        const double back = (((v.s1 * G + v.s2) * G + v.s3) * G + v.s4) * (1 - G);
        double y = std::tanh((x - k * back) / (1 + k * G4)), z;
        z = (y - v.s1) * G; y = z + v.s1; v.s1 = y + z;
        z = (y - v.s2) * G; y = z + v.s2; v.s2 = y + z;
        z = (y - v.s3) * G; y = z + v.s3; v.s3 = y + z;
        z = (y - v.s4) * G; y = z + v.s4; v.s4 = y + z;
        v.amp += (v.loud - v.amp) * .1;
        v.out = y * makeup;
        out[i] += v.out * v.amp;
      }
    }
    hot *= 1 - dt / .0875;
    // More notes at once are each a little quieter, so that a chord doesn't distort and blur the tuning.
    share += (shareWant - share) * dt * 4; level += (w.level - level) * ease;
    reach += (reachWant - reach) * dt * 8; sweep = std::fmod(sweep + w.chorusRate * dt, 1.);
    // Two copies, late by a few swaying milliseconds, one for each ear. As one sways sharp the other sways flat.
    // The copies leave out the lowest notes, which would otherwise cancel against the original and come out thin.
    const double sway = std::sin(2 * kPi * sweep) * reach, middle = .008 * rate, wet = n.chorus;
    for (int i = 0; i < kTick; i++)
    {
      const double x = out[i] * share * .5;
      dcOut = x - dcIn + .9993 * dcOut; dcIn = x;
      if (std::abs(dcOut) < 1e-20) dcOut = 0;
      head = (head + 1) & 4095; deep += (dcOut - deep) * low; line[head] = float(dcOut - deep);
      double l = dcOut, r = dcOut;
      if (wet > .001) { l += (late(middle + sway) * .8 - dcOut * .15) * wet; r += (late(middle - sway) * .8 - dcOut * .15) * wet; }
      // Width pulls the two ears apart, or all the way together at zero.
      const double both = (l + r) / 2, apart = (l - r) / 2 * n.width; l = both + apart; r = both - apart;
      // The tuning tone goes around the chorus, so that it stays exact.
      a440 = std::fmod(a440 + 440 / rate, 1.);
      const double tone = w.a440 ? std::sin(2 * kPi * a440) * .25 : 0;
      outL[i] = std::tanh((l + tone) * level); outR[i] = std::tanh((r + tone) * level);
    }
  }

  // want is what the panel says. now follows it a moment later, so that turning a knob doesn't click.
  Panel want, now; bool ready = false;
  double rate = 48000, dt = 0, low = 0, ease = 0, lfo = 0, a440 = 0, level = 0, share = 1, lastPitch = 60, hot = 0;
  bool hasLast = false, arping = false, waiting = true, pedal = false, songRuns = false, voiced[128] = {};
  // The held notes, in the order they were played. beat runs from 0 to 1 over each arpeggio step.
  struct Step { int id, note, octave; } run[128 * 6 * 2];
  Held held[128]; int heldCount = 0, octave = 0, place = -1, turn = 0, sounding = -1;
  double beat = 1, song = 0, tempo = 120, lastStep = 0;
  Voice voices[kVoices]; Voice* playing = nullptr; uint32_t births = 0, seed = 2463534242u;
  float line[4096] = {}; double deep = 0, sweep = 0, reach = 0, p0 = 0, p1 = 0, p2 = 0, dcIn = 0, dcOut = 0; int head = 0;
  double outL[kTick] = {}, outR[kTick] = {}; int left = 0;
};

}
