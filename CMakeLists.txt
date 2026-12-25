cmake_minimum_required(VERSION 3.21)
project(ZebrArp VERSION 0.1.1)

if(NOT DEFINED IPLUG2_DIR)
  set(IPLUG2_DIR "${CMAKE_CURRENT_SOURCE_DIR}/iPlug2" CACHE PATH "iPlug2 root directory")
endif()

include(${IPLUG2_DIR}/iPlug2.cmake)
find_package(iPlug2 REQUIRED)

iplug_add_plugin(${PROJECT_NAME}
  SOURCES
    ZebrArp.cpp
    ZebrArp.h
    config.h
    src/Synth.h
    src/Settings.h
    resources/resource.h
  WEB_RESOURCES
    resources/web/index.html
  UI WEBVIEW
  FORMATS VST3 AU
)

# iPlug2 puts the page into the plugin on a Mac but not on Windows.
if(WIN32)
  add_custom_command(TARGET ${PROJECT_NAME}-vst3 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory "${CMAKE_CURRENT_SOURCE_DIR}/resources/web" "${CMAKE_BINARY_DIR}/out/${PROJECT_NAME}.vst3/Contents/Resources/web")
endif()
