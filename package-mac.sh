#!/bin/bash
# Packs what build-mac.sh installed into ZebrArp-mac.zip, with the install steps and the licences of what it is built from.
set -euo pipefail
cd "$(dirname "$0")"; OUT=build/ZebrArp; rm -rf "$OUT" ZebrArp-mac.zip; mkdir -p "$OUT/Licences"
cp -R "$HOME/Library/Audio/Plug-Ins/VST3/ZebrArp.vst3" "$HOME/Library/Audio/Plug-Ins/Components/ZebrArp.component" "$OUT/"
cp INSTALL.md "$OUT/INSTALL.txt"; echo "ZebrArp ${1:-}" > "$OUT/VERSION.txt"
cp build/iPlug2/LICENSE.txt "$OUT/Licences/iPlug2.txt"; cp build/iPlug2/Dependencies/IPlug/VST3_SDK/LICENSE.txt "$OUT/Licences/VST3-SDK.txt"
# The JSON reader's MIT licence is only in the notice at the top of its own file.
sed -n '1,/\*\//p' build/iPlug2/Dependencies/Extras/nlohmann/json.hpp > "$OUT/Licences/nlohmann-json.txt"
ditto -c -k --keepParent "$OUT" ZebrArp-mac.zip; ls -l ZebrArp-mac.zip
