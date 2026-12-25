# Steinberg's validator, and a small pretend DAW that opens the plugin's window. build-windows.sh check runs both.
cmake_minimum_required(VERSION 3.21)
project(ZebrArpTests)
set(SMTG_ENABLE_VSTGUI_SUPPORT OFF CACHE BOOL "")
set(SMTG_ENABLE_VST3_PLUGIN_EXAMPLES OFF CACHE BOOL "")
add_subdirectory(${VST3_SDK} vst3sdk)
add_executable(window window.cpp ${VST3_SDK}/public.sdk/source/vst/hosting/module_win32.cpp ${VST3_SDK}/public.sdk/source/vst/hosting/plugprovider.cpp)
target_compile_features(window PRIVATE cxx_std_17)
target_compile_definitions(window PRIVATE UNICODE _UNICODE)
target_link_libraries(window PRIVATE sdk_hosting gdiplus ole32 dbghelp)
target_compile_options(window PRIVATE /Zi) # Names for where a crash was.
target_link_options(window PRIVATE /DEBUG)
