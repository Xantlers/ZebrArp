#pragma once

#include "IPlug_include_in_plug_hdr.h"
#include "IPlugMidi.h"
#include "src/Settings.h"
#include <atomic>

// Messages between the plugin and its page, besides the ones iPlug2 has for parameters.
enum EMessages
{
  kMsgScreenKeys = 1, // Both ways: which of the 24 keys on screen are on, one bit each.
  kMsgNews = 2,       // To the page: the overload lamp, the sounding note, the wheels and the MIDI notes that are held.
  kMsgStop = 3        // From the page: silence everything.
};

class ZebrArp final : public iplug::Plugin
{
public:
  ZebrArp(const iplug::InstanceInfo& info);

  void ProcessBlock(iplug::sample** inputs, iplug::sample** outputs, int nFrames) override;
  void ProcessMidiMsg(const iplug::IMidiMsg& msg) override;
  void OnReset() override;
  void OnParamChange(int paramIdx) override;
  void OnIdle() override;
  void OnUIOpen() override;
  bool OnMessage(int msgTag, int ctrlTag, int dataSize, const void* pData) override;
#ifdef OS_WIN
  void* OpenWindow(void* pParent) override;
  void CloseWindow() override;
  void OnParentWindowResize(int width, int height) override;
  void SetScreenScale(float scale) override;
#endif

private:
  static constexpr int kFirstKey = 48; // The lowest key on screen, as a MIDI note.
  struct News
  {
    uint8_t hot = 0, sounding = 0, lever = 127, wheel = 0; // sounding is the MIDI note plus one, or 0 for none.
    uint8_t notes[16] = {};
  };

#ifdef OS_WIN
  void Fit(double scale, HMONITOR screen);
  HWND mWindow = nullptr;
  double mZoom = 1;
#endif

  void SetPanel();
  void Handle(const iplug::IMidiMsg& msg);

  // These belong to the audio thread.
  zebra::Synth mSynth;
  iplug::IMidiQueue mMidi;
  double mWheel = 0, mLever = 0;
  uint32_t mKeysNow = 0;

  // These carry things between the audio thread and the page.
  std::atomic<bool> mPanelChanged{true}, mStop{false}, mHot{false};
  std::atomic<uint32_t> mKeys{0};
  std::atomic<int> mSounding{-1};
  std::atomic<float> mWheelShown{0}, mLeverShown{0};
  std::atomic<uint64_t> mNotes[2] = {};
  News mSent;
  bool mSendNews = true;
};
