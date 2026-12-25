#!/bin/bash
# Packs what build-windows.sh built into ZebrArp-windows.zip, with the install steps and the licences of what it is built from.
set -euo pipefail
cd "$(dirname "$0")"; OUT=build/ZebrArp; rm -rf "$OUT" ZebrArp-windows.zip; mkdir -p "$OUT"
cp -r build/windows/out/ZebrArp.vst3 "$OUT/"
rm -f "$OUT/ZebrArp.vst3/desktop.ini" "$OUT/ZebrArp.vst3/PlugIn.ico" # A folder icon, which only works with file settings that a zip loses.
find "$OUT/ZebrArp.vst3" -type f ! -name ZebrArp.vst3 ! -name index.html -delete
cp INSTALL-windows.md "$OUT/INSTALL.txt"; echo "ZebrArp ${1:-}" > "$OUT/VERSION.txt"
cp -r licences "$OUT/Licences"
cp build/iPlug2/LICENSE.txt "$OUT/Licences/iPlug2.txt"; cp build/iPlug2/Dependencies/IPlug/VST3_SDK/LICENSE.txt "$OUT/Licences/VST3-SDK.txt"
cp build/windows/_deps/wil-src/LICENSE "$OUT/Licences/WIL.txt"; cp build/windows/_deps/webview2/LICENSE.txt "$OUT/Licences/WebView2.txt"
sed -i 's/\r*$/\r/' "$OUT"/*.txt
powershell -NoProfile -Command "Compress-Archive -Path build/ZebrArp -DestinationPath ZebrArp-windows.zip"; ls -l ZebrArp-windows.zip
