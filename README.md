# ZebrArp (alpha)

A drone synth with zebra stripes, an arpeggiator and a chorus, for Ableton Live and other music software. You can also [play it on the web](https://tooth.horse/zebrarp/).

**[Download for Windows](https://github.com/Xantlers/ZebrArp/releases/download/v0.1.1-alpha/ZebrArp-windows.zip)** (VST3). How to install it is in [INSTALL-windows.md](INSTALL-windows.md).

**[Download for Mac](https://github.com/Xantlers/ZebrArp/releases/download/v0.1.1-alpha/ZebrArp-mac.zip)** (VST3 and Audio Unit). How to install it is in [INSTALL.md](INSTALL.md).

No GitHub account needed.

![ZebrArp's panel](panel.png)

## Building it

It is made with [iPlug2](https://github.com/iPlug2/iPlug2). VST is a trademark of Steinberg Media Technologies GmbH.

- `./build-mac.sh` builds it on a Mac and installs it for the current user.
- `./build-windows.sh` builds it on Windows, in Git Bash. `tools/windows.patch` is what it changes in iPlug2 first: the panel's size, and what happens when the browser part of Windows is missing or late.
- `src/Synth.h` is the sound. `src/Settings.h` lists the controls, in the order songs save them: add new ones only at the end.
- `ZebrArp.cpp` joins the sound, the DAW and the page.
- `resources/web/index.html` is made from the website's page. Don't edit it: run `python3 tools/make-page.py <website's zebrarp/index.html>`.

Pushing a version tag, such as `v0.1.0-alpha`, or running "Release" from the Actions tab builds both downloads and puts them in a draft on the Releases page, to look over and publish. Pushing any branch other than `main` builds and tests the Windows version, and keeps its screenshots with the run.

Tests, on Linux or a Mac:

    c++ -std=c++17 -O2 tests/parity.cpp -o /tmp/parity && node tests/parity.cjs <website's zebrarp/index.html> /tmp/parity
    c++ -std=c++17 -O2 tests/extras.cpp -o /tmp/extras && /tmp/extras
    tests/host/build.sh <iPlug2 folder> /tmp/host && node tests/page.cjs /tmp/host   # needs Playwright

`./build-mac.sh check` and `./build-windows.sh check` also run Steinberg's validator. The Windows one then opens the panel in a small pretend DAW, `tests/windows/window.cpp`, clicks on it and listens.
