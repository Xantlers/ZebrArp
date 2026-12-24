#!/bin/bash
# Packs what build-mac.sh installed into ZebrArp-mac.zip, with the install steps and the licences of what it is built from.
set -euo pipefail
cd "$(dirname "$0")"; OUT=build/ZebrArp; rm -rf "$OUT" ZebrArp-mac.zip; mkdir -p "$OUT/Licences"
cp -R "$HOME/Library/Audio/Plug-Ins/VST3/ZebrArp.vst3" "$HOME/Library/Audio/Plug-Ins/Components/ZebrArp.component" "$OUT/"
cp INSTALL.md "$OUT/INSTALL.txt"; echo "ZebrArp ${1:-}" > "$OUT/VERSION.txt"
cp build/iPlug2/LICENSE.txt "$OUT/Licences/iPlug2.txt"; cp build/iPlug2/Dependencies/IPlug/VST3_SDK/LICENSE.txt "$OUT/Licences/VST3-SDK.txt"
cat > "$OUT/Licences/nlohmann-json.txt" <<'TEXT'
MIT License

Copyright (c) 2013-2026 Niels Lohmann

Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated documentation files (the "Software"), to deal in the Software without restriction, including without limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the Software, and to permit persons to whom the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
TEXT
ditto -c -k --keepParent "$OUT" ZebrArp-mac.zip; ls -l ZebrArp-mac.zip
