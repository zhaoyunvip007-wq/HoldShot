# Build and test

Run commands from the repository root. Executables go to `dist/`. The two apps use the same gesture timings and share the offline practice page. Each uses native platform APIs.

## macOS

Use a Mac with Swift 6, an SDK for macOS 15 or newer, and Apple command line tools. The script runs gesture checks, builds both architectures, combines them with lipo and signs the application ad hoc. Pass an absolute output path ending in HoldShot.app to keep a previous build.

```sh
bash macos/build.sh
lipo -archs dist/HoldShot.app/Contents/MacOS/HoldShot
codesign --verify --strict dist/HoldShot.app
```

Additional tests use a logged-in graphical session. The HUD test starts and cancels the countdown. The preview uses an isolated pasteboard.

```sh
cd macos
tmp=$(mktemp -d)
swiftc Language.swift MovieFile.swift MovieTests.swift -o "$tmp/movie"
"$tmp/movie"
swiftc Language.swift Gesture.swift Capture.swift PreviewTests.swift -o "$tmp/preview"
"$tmp/preview"
swiftc Language.swift Gesture.swift Capture.swift MovieFile.swift Recorder.swift HUDTests.swift -o "$tmp/hud"
"$tmp/hud"
```

## Windows x64

Use a UCRT [LLVM-MinGW](https://github.com/mstorsjo/llvm-mingw/releases) toolchain with Bash. The published executable uses the 20261202 toolchain. Set TOOLCHAIN to its unpacked root, or put its bin directory on PATH.

```sh
TOOLCHAIN=/path/to/llvm-mingw bash windows/build.sh
```

Run platform-independent checks with a host C++17 compiler.

```sh
tmp=$(mktemp -d)
for test in test layout_test; do
  c++ -std=c++17 "windows/$test.cpp" -o "$tmp/$test"
  "$tmp/$test"
done
```

The optional windows/preview.mm uses AppKit on a Mac to render the same layout as the Windows drawing code. It does not emulate Windows input or capture APIs.

## Manual checks

Use Practice.html to check text selection, screenshot paste, countdown cancellation, a muted MP4, and both languages after reopening. For an audio test, use a consenting speaker and a local audio source. Confirm both sources during playback. Test display scaling and moving the window between screens on each target computer.
