# HoldShot · Hold and drag to capture or record

**Windows 3.0.2 preview** includes transfers. Build this branch. Downloads below are stable builds. Quit standalone MW Relay. Put the absolute shared root path in UTF-8 share.txt beside the Windows executable. Connect the same SMB share in the Mac menu using a unique volume name. Use the tray or menu bar to send the clipboard, or click Send on capture banners. Auto-send and auto-save default off. Receiving replaces your clipboard. Only the latest text or image per direction is kept for 30 seconds. Videos persist in Exchange/06 MW Relay. Use a private trusted share since anyone with write access can replace incoming data.

No keyboard shortcuts. Drag immediately to select text, hold for 0.4 seconds to copy an image, or wait 1.2 seconds to record.

[简体中文](README.md) · [Download for Mac](https://github.com/zhaoyunvip007-wq/HoldShot/releases/latest/download/HoldShot-macOS-universal.zip) · [Download for Windows](https://github.com/zhaoyunvip007-wq/HoldShot/releases/latest/download/HoldShot-Windows11-x64.zip)

<img src="docs/en.png" width="400" alt="Windows layout preview">

Click **EN** in the lower left to switch from Simplified Chinese to English. The app remembers your choice.

- **Select text** by pressing and dragging immediately.
- **Copy a screenshot** by holding still until the green crosshair appears, then dragging and releasing. Paste the image from the clipboard. The default delay is 0.4 seconds.
- **Record a region** by holding for 1.2 seconds until the crosshair turns red. Drag within one display and release. A three-second countdown precedes recording. Click Stop on the floating bar to save an MP4.
- **Cancel** by dragging back to the starting point or cancelling during the countdown.

Audio is off by default. Enable **System audio & mic** to mix system playback with your default microphone. Check microphone access and device availability first. Playback from other apps may be included.

### Windows · Capture local images and other apps

Hold the left button still in Photos, Explorer, documents or a browser until the green crosshair appears, then drag. On the desktop or in Explorer, rest the pointer on empty list space before holding. Icons retain native clicks. If detection is unavailable, choose “Allow capture on next press” in the tray and hold within 15 seconds. Turn off “Hold on empty file areas” to restore the 3.0.1 behavior. Window locking affects recordings only.

**Hide** keeps gestures running. **Quit** exits the app. Quit the older copy from the tray before upgrading. Check for **3.0.2** and **Enabled**. HoldShot controls, modifier clicks, secure desktops and protected content are outside normal capture.

### Freeze a screenshot or lock a window

The green crosshair appears on a frozen frame. The PNG comes from that frame even if you scroll or switch apps while selecting. Find screenshots in `~/Pictures/HoldShot` on Mac or HoldShot in Pictures on Windows. Click the confirmation banner to select the exact PNG or MP4 in Finder or Explorer. The banner stays for 3.5 seconds after screenshots and 5.6 seconds after recordings.

**Window** captures the selected part of the original window even if another window covers it. Keep the window open and unminimized. Scrolling or changing tabs inside it still changes the video. **Screen** (Windows **Region**) captures everything visible in a fixed display region. System audio can include other apps in either mode. On Windows, PrintWindow can return a blank or stale frame for hardware-accelerated or protected windows. Try Region mode and keep the content unobstructed.

### Recording controls

During the countdown or while recording, click **Muted** to enable system audio and mic, or **Sound on** (Windows **Audio on**) to mute both. HoldShot remembers your choice. Changes apply from that point forward. Grant microphone access when prompted. Click the gear on Mac or Settings on Windows to reopen the main window.

Wait for saving to finish before opening the MP4. On Mac, HoldShot writes temporary local audio files, mixes the enabled intervals into a single AAC track, then removes the temporary files. Leave disk space for the final export. Windows switches to muted if either audio device cannot open.

## Installation

**macOS 15 or later, Apple silicon and Intel** — Unzip and move HoldShot.app to Applications. Click Set up and grant Accessibility and Screen & System Audio Recording under Privacy & Security. Relaunch when prompted. If a new build appears enabled but cannot capture, remove just its stale permission entry, add the installed app again and relaunch. Open settings from the viewfinder in the menu bar. Recordings go to `~/Movies/HoldShot`.

**Windows 11 x64, Intel and AMD** — Quit any older version in the tray. Extract the entire archive locally and run HoldShot.exe. Click the tray icon to reopen settings. Recordings go to HoldShot in your Videos folder. Windows media components are required. Automated tests include a Windows list control. Desktop and Explorer gestures still need manual verification.

Try the included Practice.html offline. The Mac build uses an ad hoc signature and is not notarized. The Windows executable is unsigned. The OS may warn or block launch. Verify the source and [release checksums](https://github.com/zhaoyunvip007-wq/HoldShot/releases/latest) or [build locally](BUILD.md).

HoldShot processes mouse gestures while enabled. It writes images to the system clipboard and saves PNGs and videos to disk, without telemetry. Sending writes a copy to the shared folder. Enabling auto-send transfers each new screenshot. Your own clipboard or file sync settings still apply.

[MIT License](LICENSE)
