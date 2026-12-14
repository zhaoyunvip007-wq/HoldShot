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
swiftc Language.swift MovieFile.swift LiveAudio.swift MovieTests.swift -o "$tmp/movie"
"$tmp/movie"
swiftc Language.swift Gesture.swift Transfer.swift Capture.swift FreezeTests.swift -o "$tmp/freeze"
"$tmp/freeze"
swiftc Language.swift Gesture.swift Transfer.swift Capture.swift PreviewTests.swift -o "$tmp/preview"
"$tmp/preview"
swiftc Language.swift Gesture.swift Transfer.swift Capture.swift MovieFile.swift LiveAudio.swift Recorder.swift HUDTests.swift -o "$tmp/hud"
"$tmp/hud"
```

### Audio timing regression test

The following test needs FFmpeg and runs inside the macos directory. It creates disposable media in a temporary directory. The result should contain two tones from 1 to 2 seconds, only 880 Hz from 4 to 5 seconds, and silence elsewhere. The video should last six seconds.

```sh
tmp=$(mktemp -d)
swiftc MovieFile.swift LiveAudio.swift AudioTests.swift -o "$tmp/check"
ffmpeg -v error -f lavfi -i testsrc2=size=640x360:rate=30 -t 6 -c:v libx264 "$tmp/clip.mp4"
for hz in 440 880; do
  ffmpeg -v error -f lavfi -i "sine=frequency=$hz:sample_rate=48000" -t 1 -c:a aac "$tmp/$hz.m4a"
done
"$tmp/check" "$tmp/clip.mp4" "$tmp/440.m4a" "$tmp/880.m4a"
```

## Windows x64

Use a UCRT [LLVM-MinGW](https://github.com/mstorsjo/llvm-mingw/releases) toolchain with Bash. The published executable uses the 20261202 toolchain. Set TOOLCHAIN to its unpacked root, or put its bin directory on PATH.

```sh
TOOLCHAIN=/path/to/llvm-mingw bash windows/build.sh
```

Run platform-independent checks with a host C++17 compiler.

```sh
tmp=$(mktemp -d)
for test in test layout_test muted_test; do
  c++ -std=c++17 "windows/$test.cpp" -o "$tmp/$test"
  "$tmp/$test"
done
```

The optional windows/preview.mm uses AppKit on a Mac to render the same layout as the Windows drawing code. It does not emulate Windows input or capture APIs.

## Manual checks

On Windows, compare the pasted screenshot with the PNG while the clock changes, then click each save banner to check Explorer selects the correct file. Cover a target window during recording and compare Window and Region mode. Switch audio on and off midway and check silent intervals. A fully muted recording should have video only. The encoder reserves an AAC track to allow mid-recording changes. If the MP4 layout is unsupported, an unused track remains silent.

Use Practice.html to check text selection, screenshot paste, countdown cancellation, a muted MP4, and both languages after reopening. For an audio test, use a consenting speaker and a local audio source. Confirm both sources during playback. Test display scaling and moving the window between screens on each target computer.

### Windows input regression checks

Use a normal non-elevated browser with Practice.html. Check that dragging immediately selects text, a brief hold with a small amount of pointer drift freezes the page, and a longer hold without movement reaches video mode. Confirm that dragging after the green crosshair keeps screenshot mode even past 1.2 s. Hide the panel, sleep and resume, and repeat.

Repeat the hold on a local image in Photos, File Explorer, Notepad, the desktop, a popup menu and a window border. Test both drag directions, a negative-origin display, a tiny selection followed by a valid selection, and a selection spanning windows on one monitor. Check that pausing gestures disables the hold everywhere and resuming restores it. Check the clipboard and the saved PNG for the same region. Run a second copy while an older build is open to check the version warning.


### Windows shell gesture check

In an interactive Windows session, compile windows/list_test.cpp in place of app.cpp using the same libraries and a console entry point (omit -mwindows and -municode). It briefly creates a non-activating test list. Expect exit 0 with a native list item and a recognized blank background. This checks the control types independently of Explorer.

For manual verification, use disposable files on the desktop and in Explorer. Double-click and drag a file, then start a screenshot and recording in empty space. Repeat after scrolling, changing views and resuming from sleep. Confirm that the tray option restores the 3.0.1 behavior. Check clipboard, PNG and MP4 transfer in each direction with the Mac preview before promoting a release.
