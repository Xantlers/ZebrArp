#!/bin/bash
# Builds ZebrArp for Windows. Run it from this folder in Git Bash, which comes with Git for Windows: ./build-windows.sh
# It needs Visual Studio 2022 with "Desktop development with C++". Everything it downloads stays in this folder's build folder.
# The plugin is then build/windows/out/ZebrArp.vst3. Copying it to C:\Program Files\Common Files\VST3 needs an administrator.
set -euo pipefail
cd "$(dirname "$0")"; WORK=build; mkdir -p "$WORK"
IPLUG2=04619fa22e87946e4a01a95dff5b0c7fb4d91f2b VST3=v3.8.1_build_84 # The same as in build-mac.sh.

if [ ! -d "$WORK/iPlug2" ]; then
  git clone --quiet --filter=blob:none -c core.autocrlf=false https://github.com/iPlug2/iPlug2.git "$WORK/iPlug2.part"
  git -C "$WORK/iPlug2.part" checkout --quiet "$IPLUG2"
  git -C "$WORK/iPlug2.part" apply "$(pwd -W)/tools/windows.patch"
  mv "$WORK/iPlug2.part" "$WORK/iPlug2"
fi
[ -f "$WORK/iPlug2/Dependencies/IPlug/VST3_SDK/public.sdk/source/main/dllmain.cpp" ] || (cd "$WORK/iPlug2/Dependencies/IPlug" && ./download-vst3-sdk.sh "$VST3")

cmake -S . -B "$WORK/windows" -G "Visual Studio 17 2022" -A x64 "-DIPLUG2_DIR=$(pwd -W)/$WORK/iPlug2" -DIPLUG_DEPLOY_PLUGINS=OFF
cmake --build "$WORK/windows" --config Release --target ZebrArp-vst3 --parallel

PLUG=$WORK/windows/out/ZebrArp.vst3
for file in Contents/x86_64-win/ZebrArp.vst3 Contents/Resources/web/index.html; do [ -f "$PLUG/$file" ] || { echo "Missing: $PLUG/$file"; exit 1; }; done
echo "Built $PLUG"

# ./build-windows.sh check also runs Steinberg's own plugin tests, and opens the panel in a small pretend DAW.
if [ "${1:-}" = check ]; then
  # iPlug2's copy of the SDK leaves out the folders that the validator is made from, so this gets a whole one.
  if [ ! -d "$WORK/vst3sdk" ]; then
    rm -rf "$WORK/vst3sdk.part"
    git clone --quiet --depth=1 --branch "$VST3" https://github.com/steinbergmedia/vst3sdk.git "$WORK/vst3sdk.part"
    git -C "$WORK/vst3sdk.part" submodule --quiet update --init --depth=1 base cmake pluginterfaces public.sdk
    mv "$WORK/vst3sdk.part" "$WORK/vst3sdk"
  fi
  cmake -S tests/windows -B "$WORK/tests" -G "Visual Studio 17 2022" -A x64 "-DVST3_SDK=$(pwd -W)/$WORK/vst3sdk" >/dev/null
  cmake --build "$WORK/tests" --config Release --target validator window --parallel > "$WORK/tests.txt" || { grep -a "error" "$WORK/tests.txt"; exit 1; }
  "$(find "$WORK/tests" -name validator.exe | head -1)" "$PLUG" > "$WORK/validator.txt" || { tail -40 "$WORK/validator.txt"; exit 1; }
  tail -3 "$WORK/validator.txt"
  mkdir -p "$WORK/shots"; "$(find "$WORK/tests" -name window.exe | head -1)" "$PLUG" "$WORK/shots"
fi
