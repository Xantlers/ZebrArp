// A small pretend DAW: opens the plugin's real window, clicks on it and listens. window <ZebrArp.vst3> <folder for screenshots>
#include "public.sdk/source/vst/hosting/hostclasses.h"
#include "public.sdk/source/vst/hosting/module.h"
#include "public.sdk/source/vst/hosting/plugprovider.h"
#include "public.sdk/source/vst/hosting/eventlist.h"
#include "public.sdk/source/vst/hosting/parameterchanges.h"
#include "pluginterfaces/gui/iplugview.h"
#include "pluginterfaces/gui/iplugviewcontentscalesupport.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
#include "pluginterfaces/vst/ivstprocesscontext.h"
#include <windows.h>
#include <dbghelp.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <objidl.h>
using std::max; using std::min;
#include <gdiplus.h>
#include <string>
#include <vector>
using namespace Steinberg; using namespace Steinberg::Vst;

int bad = 0; void check(bool ok, const std::string& what) { printf("%s  %s\n", ok ? "pass" : "FAIL", what.c_str()); fflush(stdout); bad += !ok; }

// Says where a crash was.
LONG WINAPI crashed(EXCEPTION_POINTERS* e)
{
  printf("FAIL  crashed with %08lx\n", e->ExceptionRecord->ExceptionCode); const HANDLE me = GetCurrentProcess(); SymInitialize(me, nullptr, TRUE);
  CONTEXT c = *e->ContextRecord; STACKFRAME64 f = {}; f.AddrPC.Offset = c.Rip; f.AddrFrame.Offset = c.Rbp; f.AddrStack.Offset = c.Rsp; f.AddrPC.Mode = f.AddrFrame.Mode = f.AddrStack.Mode = AddrModeFlat;
  for (int i = 0; i < 24 && StackWalk64(IMAGE_FILE_MACHINE_AMD64, me, GetCurrentThread(), &f, &c, nullptr, SymFunctionTableAccess64, SymGetModuleBase64, nullptr) && f.AddrPC.Offset; i++)
  {
    char room[sizeof(SYMBOL_INFO) + 256] = {}, file[MAX_PATH] = "?"; auto* name = reinterpret_cast<SYMBOL_INFO*>(room); name->SizeOfStruct = sizeof(SYMBOL_INFO); name->MaxNameLen = 255; DWORD64 past = 0;
    const DWORD64 base = SymGetModuleBase64(me, f.AddrPC.Offset); if (base) GetModuleFileNameA(HMODULE(base), file, MAX_PATH); SymFromAddr(me, f.AddrPC.Offset, &past, name);
    printf("  %s + %llx  %s\n", strrchr(file, '\\') ? strrchr(file, '\\') + 1 : file, f.AddrPC.Offset - base, name->Name);
  }
  fflush(stdout); TerminateProcess(me, 1); return EXCEPTION_EXECUTE_HANDLER;
}

struct Handler : IComponentHandler
{
  int edits = 0;
  tresult PLUGIN_API beginEdit(ParamID) override { return kResultOk; }
  tresult PLUGIN_API performEdit(ParamID, ParamValue) override { edits++; return kResultOk; }
  tresult PLUGIN_API endEdit(ParamID) override { return kResultOk; }
  tresult PLUGIN_API restartComponent(int32) override { return kResultOk; }
  tresult PLUGIN_API queryInterface(const TUID, void** o) override { *o = nullptr; return kNoInterface; }
  uint32 PLUGIN_API addRef() override { return 1; } uint32 PLUGIN_API release() override { return 1; }
};

HWND top, inside;
struct Frame : IPlugFrame
{
  tresult PLUGIN_API resizeView(IPlugView* view, ViewRect* r) override { size(r->getWidth(), r->getHeight()); return view->onSize(r); }
  static void size(int w, int h)
  {
    RECT r = {0, 0, w, h}; AdjustWindowRectExForDpi(&r, WS_OVERLAPPEDWINDOW, FALSE, 0, GetDpiForWindow(top));
    SetWindowPos(top, HWND_TOPMOST, 0, 0, r.right - r.left, r.bottom - r.top, SWP_SHOWWINDOW); SetWindowPos(inside, nullptr, 0, 0, w, h, SWP_NOZORDER);
  }
  tresult PLUGIN_API queryInterface(const TUID, void** o) override { *o = nullptr; return kNoInterface; }
  uint32 PLUGIN_API addRef() override { return 1; } uint32 PLUGIN_API release() override { return 1; }
};

IPtr<IAudioProcessor> sound;
EventList events; ParameterChanges changes, changed;
// Lets the window live for a while, with the sound running at about its real speed. Answers with the loudest sample.
double wait(int ms)
{
  static float l[512], r[512]; double peak = 0; const DWORD end = GetTickCount() + ms;
  while (GetTickCount() < end)
  {
    MSG m; while (PeekMessage(&m, nullptr, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessage(&m); }
    float* out[] = {l, r}; AudioBusBuffers bus; bus.numChannels = 2; bus.channelBuffers32 = out; ProcessContext time = {}; time.sampleRate = 48000; time.tempo = 120; time.state = ProcessContext::kTempoValid;
    ProcessData d; d.processMode = kRealtime; d.symbolicSampleSize = kSample32; d.numSamples = 512; d.numOutputs = 1; d.outputs = &bus; d.inputEvents = &events; d.inputParameterChanges = &changes; d.outputParameterChanges = &changed; d.processContext = &time;
    sound->process(d); events.clear(); changes.clearQueue(); changed.clearQueue();
    for (int i = 0; i < 512; i++) peak = max(peak, double(max(std::abs(l[i]), std::abs(r[i]))));
    Sleep(8);
  }
  return peak;
}

void shoot(const std::string& file)
{
  RECT r; GetClientRect(inside, &r); POINT p = {}; ClientToScreen(inside, &p);
  HDC screen = GetDC(nullptr), copy = CreateCompatibleDC(screen); HBITMAP map = CreateCompatibleBitmap(screen, r.right, r.bottom); SelectObject(copy, map);
  BitBlt(copy, 0, 0, r.right, r.bottom, screen, p.x, p.y, SRCCOPY);
  Gdiplus::Bitmap picture(map, nullptr); const CLSID png = {0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e}};
  picture.Save(std::wstring(file.begin(), file.end()).c_str(), &png, nullptr); DeleteDC(copy); DeleteObject(map); ReleaseDC(nullptr, screen);
}

// Clicks at a place on the panel, given in the page's own 1200 by 790.
void click(double x, double y)
{
  RECT r; GetClientRect(inside, &r); POINT p = {LONG(x / 1200 * r.right), LONG(y / 790 * r.bottom)}; ClientToScreen(inside, &p); SetCursorPos(p.x, p.y); wait(100);
  for (DWORD flag : {MOUSEEVENTF_LEFTDOWN, MOUSEEVENTF_LEFTUP}) { INPUT in = {}; in.type = INPUT_MOUSE; in.mi.dwFlags = flag; SendInput(1, &in, sizeof in); wait(80); }
}

int main(int, char** argv)
{
  setvbuf(stdout, nullptr, _IONBF, 0); SetUnhandledExceptionFilter(crashed);
  SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2); OleInitialize(nullptr);
  ULONG_PTR gdi; Gdiplus::GdiplusStartupInput start; Gdiplus::GdiplusStartup(&gdi, &start, nullptr);
  const std::string shots = std::string(argv[2]) + "/";
  std::string error; auto module = VST3::Hosting::Module::create(argv[1], error); if (!module) { printf("FAIL  loading: %s\n", error.c_str()); return 1; }
  HostApplication host; PluginContextFactory::instance().setPluginContext(&host);
  std::unique_ptr<PlugProvider> plug; IEditController* controller = nullptr; Handler handler; Frame frame;
  const auto make = [&] {
    for (auto& info : module->getFactory().classInfos()) if (info.category() == kVstAudioEffectClass) { plug = std::make_unique<PlugProvider>(module->getFactory(), info, false); break; }
    plug->initialize(); controller = plug->getControllerPtr(); controller->setComponentHandler(&handler);
    auto part = plug->getComponentPtr(); sound = FUnknownPtr<IAudioProcessor>(part);
    ProcessSetup setup = {kRealtime, kSample32, 512, 48000}; sound->setupProcessing(setup); part->activateBus(kAudio, kOutput, 0, true); part->activateBus(kEvent, kInput, 0, true); part->setActive(true); sound->setProcessing(true);
  };
  make();

  WNDCLASSW type = {}; type.lpfnWndProc = DefWindowProcW; type.hInstance = GetModuleHandle(nullptr); type.lpszClassName = L"PretendDaw"; type.hCursor = LoadCursor(nullptr, IDC_ARROW); RegisterClassW(&type);
  top = CreateWindowW(L"PretendDaw", L"Pretend DAW", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, 0, 0, 800, 600, nullptr, nullptr, type.hInstance, nullptr);
  inside = CreateWindowW(L"PretendDaw", L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 0, 0, 800, 600, top, nullptr, type.hInstance, nullptr);
  IPtr<IPlugView> view;
  const auto open = [&](bool sayScale) {
    view = owned(controller->createView(ViewType::kEditor)); view->setFrame(&frame);
    if (sayScale) if (FUnknownPtr<IPlugViewContentScaleSupport> s{view.get()}) s->setContentScaleFactor(GetDpiForWindow(top) / 96.f);
    ViewRect r; view->getSize(&r); Frame::size(r.getWidth(), r.getHeight()); return view->attached(inside, kPlatformTypeHWND) == kResultTrue;
  };
  const auto close = [&] { view->setFrame(nullptr); view->removed(); view = nullptr; };

  printf("screen %d x %d at %u dpi\n", GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN), GetDpiForWindow(top));
  check(open(true), "the window opens"); wait(8000); ViewRect r; view->getSize(&r); printf("window %d x %d\n", r.getWidth(), r.getHeight());
  check(FindWindowExW(inside, nullptr, nullptr, nullptr) != nullptr, "the browser part is in it"); shoot(shots + "open.png");
  check(!handler.edits, "opening it changes no settings"); check(wait(300) < .001, "silent at first");
  click(288, 640); check(wait(1500) > .02, "a clicked key sounds"); shoot(shots + "key.png");
  click(631, 399); wait(300); check(handler.edits > 0, "a clicked switch reaches the DAW"); click(631, 399);
  click(288, 640); wait(4000); wait(6000); check(wait(300) < .01, "clicking the key again stops it");
  Event note = {}; note.type = Event::kNoteOnEvent; note.noteOn.pitch = 52; note.noteOn.velocity = .8f; note.noteOn.noteId = -1; events.addEvent(note);
  check(wait(1500) > .02, "a note from the DAW sounds"); shoot(shots + "midi.png");
  ViewRect thin(0, 0, r.getWidth() / 2, r.getHeight()); Frame::size(thin.getWidth(), thin.getHeight()); view->onSize(&thin); wait(1000); shoot(shots + "narrow.png");
  close(); wait(300); check(true, "it closes");
  check(open(false), "it opens again, from a DAW that doesn't say the scale"); wait(3000); shoot(shots + "again.png"); close();
  open(true); close(); open(true); wait(30); close(); wait(3000); check(true, "closing before the browser has started is safe");
  open(true); close(); sound->setProcessing(false); sound = nullptr; plug.reset(); { make(); wait(3000); } check(true, "so is deleting the plugin then");
  sound->setProcessing(false); sound = nullptr; plug.reset(); module.reset(); DestroyWindow(top);
  printf(bad ? "%d failed\n" : "all passed\n", bad); fflush(stdout); TerminateProcess(GetCurrentProcess(), bad ? 1 : 0);
}
