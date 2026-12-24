#pragma once
// A pretend DAW for tests: the plugin and iPlug2's own core run for real, and only the DAW and the browser view are stand-ins.
#include "IPlugPlatform.h"
#include "IPlugAPIBase.h"
#include "IPlugProcessor.h"
BEGIN_IPLUG_NAMESPACE
struct InstanceInfo { void* pAppHost = nullptr; };
class IPlugAPP : public IPlugAPIBase, public IPlugProcessor
{
public:
  IPlugAPP(const InstanceInfo&, const Config& c) : IPlugAPIBase(c, kAPIAPP), IPlugProcessor(c, kAPIAPP)
  {
    SetChannelConnections(ERoute::kOutput, 0, 2, true); SetBlockSize(512); SetSampleRate(48000);
  }
  void BeginInformHostOfParamChange(int i) override { printf("begin %d\n", i); }
  void InformHostOfParamChange(int i, double v) override { printf("set %d %f\n", i, v); }
  void EndInformHostOfParamChange(int i) override { printf("end %d\n", i); }
  void InformHostOfPresetChange() override {}
  bool EditorResize(int, int) override { return false; }
  void SendSysexMsgFromUI(const ISysEx&) override {}
  bool SendMidiMsg(const IMidiMsg&) override { return false; }
  bool SendSysEx(const ISysEx&) override { return false; }
  void Block(double** out, int n, const ITimeInfo& t) { SetTimeInfo(t); AttachBuffers(ERoute::kOutput, 0, 2, out, n); ProcessBuffers(0., n); }
  void Automate(int i, double v) { GetParam(i)->SetNormalized(v); SendParameterValueFromAPI(i, v, true); OnParamChange(i, kHost); }
  void Tick() { OnTimer(); }
};
IPlugAPP* MakePlug(const InstanceInfo& info);
END_IPLUG_NAMESPACE
