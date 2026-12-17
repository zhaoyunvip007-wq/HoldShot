# Building HoldShot Wire

Run from the repository root. Builds use pinned Mbed TLS 3.6.8 and LZ4 1.10.0 archives. The first build requires curl, tar, make, shasum or sha256sum and network access. wire/deps.sh checks SHA-256 before extraction and statically links the libraries. Use a fresh dist directory when changing compilers. The applications need no separate library installation.

## macOS 15+

Use Apple Command Line Tools with Swift 6 and a macOS 15+ SDK. Tests need a graphical login and FFmpeg. The local transport test listens only on loopback port 49384 and uses synthetic fixtures.

```sh
python3 tools/version.py --check
bash macos/build.sh
lipo -archs dist/HoldShot.app/Contents/MacOS/HoldShot
codesign --verify --strict dist/HoldShot.app
bash macos/test.sh
bash wire/test.sh
```

## Windows 11 x64

Use a recent UCRT MinGW-w64 toolchain with GNU make, Bash, GCC, windres, objdump and PowerShell 7. Run ./windows/build.ps1 in PowerShell. For cross-compilation on macOS set TOOLCHAIN to the unpacked LLVM-MinGW root and run the following.

```sh
TOOLCHAIN=/absolute/path/to/llvm-mingw bash windows/build.sh
for test in test layout_test muted_test; do
  c++ -std=c++17 "windows/$test.cpp" -o "dist/$test" && "dist/$test"
done
```

The Windows CI runner also tests the native panel, manual selection and cancellation with gestures paused, a locked-window MP4 of a synthetic window, recent files, transfer and paste into a local Chromium page. Run these interactive fixtures on a disposable Windows desktop only. They change HoldShot preferences and clipboard contents.

## Manual acceptance

Confirm both devices display the same code. Reject a first attempt, then pair, restart, reconnect, test sleep, disconnect, unplug mid-transfer, re-pair and verify text, a small pattern image, a 3K image and a video in both directions. Compare decoded pixels and file hashes. Check Wire RTT separately from mouse-up to completed paste. Try thumbnail drags into WeChat, Feishu and PowerPoint, system OCR languages, pinned window movement and annotation copies. Check Alt+Q conflicts, DPI changes, multiple monitors, microphone toggles and capture cancellation. Keep ad hoc preview builds separate from signed releases.
