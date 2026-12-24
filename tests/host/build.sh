#!/bin/sh
# Builds the pretend DAW: build.sh <iPlug2 folder> <output>
set -e
cd "$(dirname "$0")/../.."; I=$1; P=$I/IPlug
${CXX:-clang++} -std=c++17 -O1 -g -w $SAN -DAPP_API -DNO_IGRAPHICS -DIPLUG_DSP=1 -DIPLUG_EDITOR=1 -DWEBVIEW_EDITOR_DELEGATE -DEDITOR_DELEGATE_CLASS=WebViewEditorDelegate -DNDEBUG \
  -Itests/host -I. -I$P -I$P/Extras -I$P/Extras/WebView -I$I/WDL -I$I/Dependencies/Extras/nlohmann \
  tests/host/main.cpp ZebrArp.cpp $P/IPlugAPIBase.cpp $P/IPlugParameter.cpp $P/IPlugPluginBase.cpp $P/IPlugProcessor.cpp $P/IPlugTimer.cpp $P/IPlugPaths.cpp $P/Extras/WebView/IPlugWebViewEditorDelegate.cpp -lpthread -ldl -o "$2"
