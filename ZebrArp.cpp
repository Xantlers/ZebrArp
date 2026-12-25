#include "ZebrArp.h"
#include "IPlug_include_in_plug_src.h"
#include "IPlugPaths.h"

using namespace iplug;
using namespace zebra;

namespace {

void Hertz(double f, WDL_String& s) { s.SetFormatted(32, f < 10 ? "%.2f Hz" : f < 100 ? "%.1f Hz" : f < 1000 ? "%.0f Hz" : f < 10000 ? "%.2f kHz" : "%.1f kHz", f < 1000 ? f : f / 1000); }
void Time(double t, WDL_String& s) { if (t < 1) s.SetFormatted(32, "%.0f ms", t * 1000); else s.SetFormatted(32, "%.1f s", t); }

const std::initializer_list<const char*> kFeet = {"Lo", "32'", "16'", "8'", "4'", "2'"};
const std::initializer_list<const char*> kWaves = {"Triangle", "Shark's fin", "Saw", "Square", "Wide pulse", "Narrow pulse"};
const std::initializer_list<const char*> kWaves3 = {"Triangle", "Backwards saw", "Saw", "Square", "Wide pulse", "Narrow pulse"};

}

ZebrArp::ZebrArp(const InstanceInfo& info)
: Plugin(info, MakeConfig(kCount, 1))
{
  // The ranges and first settings are the page's own. tests/page.cjs checks that they still agree.
  const auto knob = [this](Id id, const char* name, const char* group, double first, double min = 0, double max = 10, double step = .1, IParam::DisplayFunc say = nullptr) {
    GetParam(id)->InitDouble(name, first, min, max, step, "", 0, group, IParam::ShapeLinear(), IParam::kUnitCustom, say);
  };
  const auto flip = [this](Id id, const char* name, const char* group, bool first, const char* off = "Off", const char* on = "On") { GetParam(id)->InitBool(name, first, "", 0, group, off, on); };
  const auto pick = [this](Id id, const char* name, const char* group, int first, const std::initializer_list<const char*>& items) { GetParam(id)->InitEnum(name, first, items, 0, group); };
  const auto tuning = [&](Id id, const char* name, const char* group, double first, double reach) { knob(id, name, group, first, -reach, reach, .01, [](double v, WDL_String& s) { s.SetFormatted(32, "%+.2f st", v); }); };
  const auto time = [&](Id id, const char* name, const char* group, double first) { knob(id, name, group, first, 0, 10, .1, [](double v, WDL_String& s) { Time(seconds(v), s); }); };

  tuning(kTune, "Tune", "Controllers", 0, 2.5);
  knob(kGlide, "Glide Time", "Controllers", 4, 0, 10, .1, [](double v, WDL_String& s) { if (v > 0) Time(seconds(v * .8), s); else s.Set("None"); });
  knob(kMix, "Modulation Mix", "Controllers", 10);
  flip(kToneMod, "Mod Source Left", "Controllers", false, "Osc 3", "Filter EG");
  flip(kLfoMod, "Mod Source Right", "Controllers", true, "Noise", "LFO");

  flip(kOscMod, "Osc Modulation", "Oscillators", true);
  flip(kThird, "Osc 3 Control", "Oscillators", true, "Fixed", "Keyboard");
  pick(kRange1, "Osc 1 Range", "Oscillators", 3, kFeet); tuning(kTune1, "Osc 1 Tune", "Oscillators", 0, 7); pick(kWave1, "Osc 1 Wave", "Oscillators", 2, kWaves);
  pick(kRange2, "Osc 2 Range", "Oscillators", 2, kFeet); tuning(kTune2, "Osc 2 Tune", "Oscillators", 0, 7); pick(kWave2, "Osc 2 Wave", "Oscillators", 2, kWaves);
  pick(kRange3, "Osc 3 Range", "Oscillators", 3, kFeet); tuning(kTune3, "Osc 3 Tune", "Oscillators", .04, 7); pick(kWave3, "Osc 3 Wave", "Oscillators", 0, kWaves3);

  knob(kVol1, "Osc 1 Volume", "Mixer", 8); knob(kVol2, "Osc 2 Volume", "Mixer", 7); knob(kVol3, "Osc 3 Volume", "Mixer", 6);
  flip(kOn1, "Osc 1 On", "Mixer", true); flip(kOnExt, "Ext Input On", "Mixer", false); flip(kOn2, "Osc 2 On", "Mixer", true); flip(kOnNoise, "Noise On", "Mixer", false); flip(kOn3, "Osc 3 On", "Mixer", true);
  knob(kVolExt, "Ext Input Volume", "Mixer", 5); knob(kVolNoise, "Noise Volume", "Mixer", 3); flip(kPink, "Noise Colour", "Mixer", true, "White", "Pink");

  flip(kFilterMod, "Filter Modulation", "Filter", false); flip(kFollow1, "Keyboard Control 1", "Filter", true); flip(kFollow2, "Keyboard Control 2", "Filter", false);
  knob(kCutoff, "Cutoff", "Filter", -.6, -5, 5, .1, [](double v, WDL_String& s) { Hertz(640 * std::exp2(v), s); });
  knob(kEmphasis, "Emphasis", "Filter", 2.5); knob(kContour, "Contour Amount", "Filter", 3);
  time(kToneAttack, "Filter Attack", "Filter", 7); time(kToneDecay, "Filter Decay", "Filter", 8); knob(kToneSustain, "Filter Sustain", "Filter", 5);
  time(kLoudAttack, "Loudness Attack", "Filter", 4); time(kLoudDecay, "Loudness Decay", "Filter", 7); knob(kLoudSustain, "Loudness Sustain", "Filter", 10);

  flip(kArp, "Arpeggiator", "Arpeggiator", false);
  GetParam(kArpRate)->InitDouble("Arp Tempo", 100, 20, 900, 1, "BPM", 0, "Arpeggiator", IParam::ShapeExp());
  pick(kArpShape, "Arp Pattern", "Arpeggiator", 0, {"Up", "Down", "Up and down", "Random", "As played"});
  GetParam(kArpOctaves)->InitInt("Arp Octaves", 1, 1, 6, "", 0, "Arpeggiator");
  knob(kArpGate, "Arp Gate", "Arpeggiator", 6, 0, 10, .1, [](double v, WDL_String& s) { s.SetFormatted(32, "%.0f %%", gateOf(v) * 100); });
  flip(kArpSync, "Arp Sync", "Arpeggiator", true);
  pick(kArpStep, "Arp Step", "Arpeggiator", 2, {"1/2", "1/4", "1/8", "1/8 T", "1/16", "1/16 T", "1/32"});

  flip(kChorus, "Chorus", "Chorus", false);
  knob(kChorusRate, "Chorus Rate", "Chorus", 4.5, 0, 10, .1, [](double v, WDL_String& s) { Hertz(swayOf(v), s); });
  knob(kChorusDepth, "Chorus Depth", "Chorus", 5); knob(kChorusWidth, "Stereo Width", "Chorus", 5);

  knob(kVolume, "Volume", "Output", 7); flip(kMain, "Main Output", "Output", true); flip(kA440, "A-440", "Output", false); flip(kPower, "Power", "Output", true);
  knob(kPhones, "Phones Volume", "Output", 7); flip(kJack, "Phones", "Output", false, "Unplugged", "Plugged in");

  knob(kLfo, "LFO Rate", "Wheels", 4.5, 0, 10, .1, [](double v, WDL_String& s) { Hertz(rateOf(v), s); });
  flip(kGlideOn, "Glide On", "Wheels", false); flip(kDecayOn, "Decay On", "Wheels", true);
  GetParam(kOctave)->InitInt("Octave", 0, -2, 2, "", 0, "Wheels");
  tuning(kBend, "Pitch Wheel", "Wheels", 0, 2); knob(kMod, "Mod Wheel", "Wheels", 0);
  flip(kLatch, "Latch", "Wheels", true);

  MakeDefaultPreset("ZebrArp");

  // The list of all the parameters that iPlug2 sends to the page is longer than it allows for by default.
  SetMaxJSStringLength(65536);
  mEditorInitFunc = [this]() {
#ifdef OS_WIN
    // Some DAWs keep their own window size, whatever the plugin asked for.
    RECT r;
    if (GetClientRect(mWindow, &r) && r.right > 0 && r.bottom > 0) SetWebViewBounds(0, 0, float(std::min<int>(r.right, GetEditorWidth())), float(std::min<int>(r.bottom, GetEditorHeight())), float(mZoom));
    WDL_String page; BundleResourcePath(page, gHINSTANCE); page.Append("web\\index.html");
    LoadFile(page.Get(), nullptr);
#else
    LoadIndexHtml(__FILE__, GetBundleID());
#endif
    EnableScroll(false);
  };

  // Not every DAW calls OnReset before the first sound.
  mSynth.reset(GetSampleRate());
}

#ifdef OS_WIN
// Windows counts a window's size in real pixels, so the panel has to grow with the screen's scale by itself.
// On a small screen it shrinks to fit instead, the page with it.
void ZebrArp::Fit(double scale, HMONITOR screen)
{
  MONITORINFO info = {sizeof info}; double shown = scale;
  if (GetMonitorInfoW(screen, &info)) // The 90 leaves room for the DAW's title bar.
    shown = std::max(.4, std::min({scale, double(info.rcWork.right - info.rcWork.left) / PLUG_WIDTH, (info.rcWork.bottom - info.rcWork.top - 90 * scale) / PLUG_HEIGHT}));
  mZoom = shown / scale;
  const auto px = [shown](int n) { return int(std::lround(n * shown)); };
  SetSizeConstraints(px(PLUG_MIN_WIDTH), px(PLUG_MAX_WIDTH), px(PLUG_MIN_HEIGHT), px(PLUG_MAX_HEIGHT));
  EditorResizeFromUI(px(PLUG_WIDTH), px(PLUG_HEIGHT), true);
}

// A DAW can say the scale before it opens the window, but not every DAW does.
void ZebrArp::SetScreenScale(float scale)
{
  POINT mouse = {}; GetCursorPos(&mouse);
  if (scale > 0) Fit(scale, mWindow ? MonitorFromWindow(mWindow, MONITOR_DEFAULTTONEAREST) : MonitorFromPoint(mouse, MONITOR_DEFAULTTONEAREST));
}

void* ZebrArp::OpenWindow(void* pParent)
{
  mWindow = static_cast<HWND>(pParent);
  Fit(GetScaleForHWND(mWindow), MonitorFromWindow(mWindow, MONITOR_DEFAULTTONEAREST));
  OnParentWindowResize(GetEditorWidth(), GetEditorHeight());
  return Plugin::OpenWindow(pParent);
}

void ZebrArp::CloseWindow() { Plugin::CloseWindow(); mWindow = nullptr; }

void ZebrArp::OnParentWindowResize(int width, int height) { SetWebViewBounds(0, 0, float(width), float(height), float(mZoom)); }
#endif

void ZebrArp::OnReset()
{
  mSynth.reset(GetSampleRate());
  mMidi.Clear();
  mWheel = mLever = 0; mKeysNow = 0;
  mPanelChanged = true;
}

void ZebrArp::OnParamChange(int) { mPanelChanged = true; }

void ZebrArp::SetPanel() { mSynth.setPanel(panelFrom([this](Id id) { return GetParam(id)->Value(); }, mWheel, mLever)); }

void ZebrArp::ProcessMidiMsg(const IMidiMsg& msg) { mMidi.Add(msg); }

void ZebrArp::Handle(const IMidiMsg& msg)
{
  switch (msg.StatusMsg())
  {
    case IMidiMsg::kNoteOn: if (msg.Velocity()) mSynth.noteOn(msg.NoteNumber(), Synth::kMidi); else mSynth.noteOff(msg.NoteNumber(), Synth::kMidi); break;
    case IMidiMsg::kNoteOff: mSynth.noteOff(msg.NoteNumber(), Synth::kMidi); break;
    case IMidiMsg::kPitchWheel: mLever = msg.PitchWheel(); SetPanel(); break;
    case IMidiMsg::kControlChange:
      if (msg.mData1 == 1) { mWheel = msg.mData2 / 127.; SetPanel(); }
      if (msg.mData1 == 64) mSynth.setPedal(msg.mData2 >= 64);
      if (msg.mData1 == 120 || msg.mData1 == 123) mSynth.release(Synth::kMidi | Synth::kPedal);
      break;
    default: break;
  }
}

void ZebrArp::ProcessBlock(sample**, sample** outputs, int nFrames)
{
  if (mPanelChanged.exchange(false)) SetPanel();
  if (mStop.exchange(false)) { mSynth.release(Synth::kScreen | Synth::kMidi | Synth::kPedal); mKeysNow = 0; }
  const uint32_t keys = mKeys;
  for (int i = 0; i < 24; i++) if ((keys ^ mKeysNow) >> i & 1)
  {
    if (keys >> i & 1) mSynth.noteOn(kFirstKey + i, Synth::kScreen); else mSynth.noteOff(kFirstKey + i, Synth::kScreen);
  }
  mKeysNow = keys;

  mSynth.setSong(GetTransportIsRunning(), GetPPQPos(), GetTempo() > 0 ? GetTempo() : 120);
  int at = 0;
  while (!mMidi.Empty() && mMidi.Peek().mOffset < nFrames)
  {
    const int to = std::max(at, mMidi.Peek().mOffset);
    mSynth.process(outputs[0] + at, outputs[1] + at, to - at); at = to;
    Handle(mMidi.Peek()); mMidi.Remove();
  }
  mSynth.process(outputs[0] + at, outputs[1] + at, nFrames - at);
  mMidi.Flush(nFrames);

  if (mSynth.isHot()) mHot = true;
  mSounding = mSynth.soundingNote(); mWheelShown = float(mWheel); mLeverShown = float(mLever);
  uint64_t notes[2] = {};
  for (int i = 0; i < mSynth.heldNotes(); i++) { const auto& h = mSynth.heldAt(i); if (h.from & (Synth::kMidi | Synth::kPedal)) notes[h.note >> 6] |= uint64_t(1) << (h.note & 63); }
  mNotes[0] = notes[0]; mNotes[1] = notes[1];
}

void ZebrArp::OnIdle()
{
  News news;
  news.hot = mHot.exchange(false); news.sounding = uint8_t(mSounding + 1);
  news.lever = uint8_t(std::lround(127 + mLeverShown * 127)); news.wheel = uint8_t(std::lround(mWheelShown * 127));
  for (int i = 0; i < 16; i++) news.notes[i] = uint8_t(mNotes[i >> 3].load() >> (i & 7) * 8);
  if (!mSendNews && !memcmp(&news, &mSent, sizeof news)) return;
  mSent = news; mSendNews = false;
  SendArbitraryMsgFromDelegate(kMsgNews, sizeof news, &news);
}

void ZebrArp::OnUIOpen()
{
  Plugin::OnUIOpen(); // This sends every setting. The keys go last, which tells the page that it has everything.
  const uint32_t keys = mKeys; const uint8_t bytes[] = {uint8_t(keys), uint8_t(keys >> 8), uint8_t(keys >> 16)};
  SendArbitraryMsgFromDelegate(kMsgScreenKeys, sizeof bytes, bytes);
  mSendNews = true;
}

bool ZebrArp::OnMessage(int msgTag, int, int dataSize, const void* pData)
{
  const auto* bytes = static_cast<const uint8_t*>(pData);
  if (msgTag == kMsgScreenKeys && dataSize >= 3) { mKeys = bytes[0] | bytes[1] << 8 | bytes[2] << 16; return true; }
  if (msgTag == kMsgStop) { mKeys = 0; mStop = true; return true; }
  return false;
}
