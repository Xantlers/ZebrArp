#!/bin/bash
# Builds ZebrArp for the Mac and puts it where Ableton Live looks for plugins. Run it from this folder: ./build-mac.sh
# It needs Apple's command line tools (xcode-select --install). Everything it downloads stays in this folder's build folder.
set -euo pipefail
cd "$(dirname "$0")"; ROOT=$PWD; WORK=$ROOT/build; mkdir -p "$WORK"
IPLUG2=04619fa22e87946e4a01a95dff5b0c7fb4d91f2b VST3=v3.8.1_build_84

xcode-select -p >/dev/null 2>&1 || { echo "Apple's command line tools are missing. Run: xcode-select --install"; exit 1; }
if ! command -v cmake >/dev/null || ! command -v ninja >/dev/null; then
  [ -x "$WORK/tools/bin/cmake" ] || { python3 -m venv "$WORK/tools"; "$WORK/tools/bin/pip" install --quiet cmake ninja; }
  PATH=$WORK/tools/bin:$PATH
fi
if [ ! -d "$WORK/iPlug2" ]; then
  git clone --quiet --filter=blob:none https://github.com/iPlug2/iPlug2.git "$WORK/iPlug2.part"
  git -C "$WORK/iPlug2.part" checkout --quiet "$IPLUG2"; mv "$WORK/iPlug2.part" "$WORK/iPlug2"
fi
[ -f "$WORK/iPlug2/Dependencies/IPlug/VST3_SDK/public.sdk/source/main/macmain.cpp" ] || (cd "$WORK/iPlug2/Dependencies/IPlug" && ./download-vst3-sdk.sh "$VST3")

# Unzipped files can be dated in the future (a zip has no time zone), and ninja then never finishes setting up.
touch "$WORK/now"; find . -path ./build -prune -o -type f -newer "$WORK/now" -exec touch {} +

# One file for both Apple and Intel Macs.
cmake -S . -B "$WORK/mac" -G Ninja -DCMAKE_BUILD_TYPE=Release -DIPLUG2_DIR="$WORK/iPlug2" -DIPLUG_DEPLOY_PLUGINS=OFF -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0 "-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64"
cmake --build "$WORK/mac"

for kind in vst3:VST3 component:Components; do
  from=$WORK/mac/out/ZebrArp.${kind%%:*}; to=$HOME/Library/Audio/Plug-Ins/${kind##*:}
  [ -d "$from" ] || { echo "Not built: $from"; exit 1; }
  [ -f "$from/Contents/Resources/web/index.html" ] || { echo "The page is missing from $from"; exit 1; }
  mkdir -p "$to"; rm -rf "$to/ZebrArp.${kind%%:*}"; cp -R "$from" "$to/"
  xattr -cr "$to/ZebrArp.${kind%%:*}" # Finder can tag files in Documents, and codesign refuses those.
  codesign --force --deep --sign - "$to/ZebrArp.${kind%%:*}"; codesign --verify --deep --strict "$to/ZebrArp.${kind%%:*}"
  echo "Installed $to/ZebrArp.${kind%%:*}"
done
lipo -archs "$HOME/Library/Audio/Plug-Ins/VST3/ZebrArp.vst3/Contents/MacOS/ZebrArp"

# ./build-mac.sh check also runs Steinberg's and Apple's own plugin tests on the result.
if [ "${1:-}" = check ]; then
  # iPlug2's copy of the SDK leaves out the folders that the validator is made from, so this gets a whole one.
  if [ ! -d "$WORK/vst3sdk" ]; then
    rm -rf "$WORK/vst3sdk.part"
    git clone --quiet --depth=1 --branch "$VST3" https://github.com/steinbergmedia/vst3sdk.git "$WORK/vst3sdk.part"
    git -C "$WORK/vst3sdk.part" submodule --quiet update --init --depth=1 base cmake pluginterfaces public.sdk
    mv "$WORK/vst3sdk.part" "$WORK/vst3sdk"
  fi
  cmake -S "$WORK/vst3sdk" -B "$WORK/validator" -G Ninja -DCMAKE_BUILD_TYPE=Release -DSMTG_ENABLE_VSTGUI_SUPPORT=OFF -DSMTG_ENABLE_VST3_PLUGIN_EXAMPLES=OFF >/dev/null
  cmake --build "$WORK/validator" --target validator >/dev/null
  "$(find "$WORK/validator/bin" -name validator -type f | head -1)" "$HOME/Library/Audio/Plug-Ins/VST3/ZebrArp.vst3" | tail -3
  auval -v aumu ZbAr Toth | tail -5
fi
