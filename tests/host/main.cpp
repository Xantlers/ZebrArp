// Reads one command per line and answers with what the plugin sends out, then "done".
#include "ZebrArp.h"
#include <iostream>
#include <sstream>
namespace iplug {
class IWebViewImpl
{
public:
  IWebViewImpl(IWebView*) {}
  void* OpenWebView(void*, float, float, float, float, float) { return nullptr; }
  void CloseWebView() {} void HideWebView(bool) {} void LoadHTML(const char*) {} void LoadURL(const char*) {} void LoadFile(const char*, const char*) {} void ReloadPageContent() {}
  void EvaluateJavaScript(const char* s, IWebView::completionHandlerFunc) { printf("js %s\n", s); }
  void EnableScroll(bool) {} void EnableInteraction(bool) {} void SetWebViewBounds(float, float, float, float, float) {}
  void GetLocalDownloadPathForFile(const char*, WDL_String&) {} void GetWebRoot(WDL_String&) const {}
};
}
#include "IPlugWebView.cpp"
int main()
{
  InstanceInfo info; std::unique_ptr<IPlugAPP> plug(MakePlug(info));
  IByteChunk saved; std::string line; double quarter = 0;
  while (std::getline(std::cin, line))
  {
    std::istringstream in(line); std::string op; in >> op;
    if (op == "ui") plug->OnMessageFromWebView(line.c_str() + 3);
    if (op == "load") plug->OnWebContentLoaded();
    if (op == "midi") { int s, a, b, at = 0; in >> s >> a >> b >> at; plug->ProcessMidiMsg(IMidiMsg(at, uint8_t(s), uint8_t(a), uint8_t(b))); }
    if (op == "auto") { int i; double v; in >> i >> v; plug->Automate(i, v); }
    if (op == "text") { int i; double v; in >> i >> v; WDL_String s; plug->GetParam(i)->GetDisplay(v, true, s); printf("text %s\n", s.Get()); }
    if (op == "save") { saved.Clear(); plug->SerializeState(saved); }
    if (op == "restore") { plug.reset(MakePlug(info)); plug->UnserializeState(saved, 0); plug->OnRestoreState(); }
    if (op == "run")
    {
      int blocks; double bpm = 120; bool playing = false; in >> blocks >> playing >> bpm; double l[512], r[512], *out[] = {l, r}, peak = 0;
      for (int b = 0; b < blocks; b++)
      {
        ITimeInfo t; t.mTempo = bpm; t.mTransportIsRunning = playing; t.mPPQPos = quarter; plug->Block(out, 512, t); if (playing) quarter += 512 / 48000. * bpm / 60;
        for (int i = 0; i < 512; i++) peak = std::max({peak, std::abs(l[i]), std::abs(r[i])});
        if (b % 5 == 4) plug->Tick();
      }
      plug->Tick(); printf("peak %f\n", peak);
    }
    puts("done"); fflush(stdout);
  }
}
