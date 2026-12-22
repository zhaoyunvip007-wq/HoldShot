# HoldShot 3.3.0

Capture screenshots and video locally, or use Wire to send text, images and recordings between Mac and Windows.

[Windows 11 x64](https://github.com/zhaoyunvip007-wq/HoldShot/releases/download/v3.3.0/HoldShot-Windows11-x64.zip) · [macOS 15+ Universal](https://github.com/zhaoyunvip007-wq/HoldShot/releases/download/v3.3.0/HoldShot-macOS-universal.zip) · [Release notes and SHA-256](https://github.com/zhaoyunvip007-wq/HoldShot/releases/tag/v3.3.0) · [中文](README.md)

### Floating button and launch at login

Click the blue button, release and drag a screenshot area. Hold for 0.55 seconds until red, release and drag to record. Escape cancels selection. Use the recording bar to stop. Each action returns to standby. Drag the button to dock it on either side of the screen.

Standby releases global gestures and hotkeys, including clipboard send. Wire can still receive. Enable gestures at the top right for continuous use. Click the green button to pause again. Enable **Launch at login** on the standby page or by right-clicking the floating button. Restore a hidden button from the menu bar or tray. Quitting the app removes the button.

On Mac, quit the previous copy, keep backups as ZIP files and replace the app in Applications before launching. Keep one runnable copy. Ad hoc signing can require new permission after upgrades. The access check reports duplicate paths without resetting permissions.


| macOS | Windows |
| --- | --- |
| ![Mac dark mode preview](docs/mac-en.png) | ![Windows dark mode preview](docs/en.png) |

### Send from a screenshot card

On Mac, waking resumes Wire without requesting a keychain password. If Wire is locked after a restart, choose **Unlock & send to Windows**. On Windows, choose **Connect to Mac** to open Wire settings, then **Send to Mac** once connected. Manual screenshot sends show success only after the receiver acknowledges that image. Retry a failed send on the same card. Paste with Ctrl+V on Windows or ⌘V on Mac.

Choose Screenshot or Capture, or select Record and drag, even with gestures paused. Start inside the target window or choose Region to span windows. Click a recent capture to reveal it in Finder or Explorer. The gear opens delay and appearance settings. Change audio, recording area or Wire from the footer.

Keep your existing 3.1.0 or 3.2.0 Wire pairing. Use matching Wire builds on macOS 15+ and Windows 11 x64. Quit the old pair first and retain both original apps for rollback. The Mac build is ad hoc signed and not notarized. The Windows binary is unsigned.

On Windows, click Pair Wire and Enable Wire. Then click Pair Wire on Mac. Pair on a trusted LAN. If mDNS discovery is unavailable, enter the Windows IPv4 address on the Mac. Confirm only if both six-digit codes match. Pairing grants the other device access to write clipboard data and deliver videos. Each side stores one key in the OS credential store. Forget the pairing on both sides to reset it. No SMB polling or offline forwarding.

With gestures enabled, use Control+Option+S or Ctrl+Alt+S to send clipboard content. The Test Wire buttons measure 100 small round trips. These timings exclude clipboard rendering. Local inboxes live under ~/Exchange/HoldShot and %LOCALAPPDATA%\\HoldShot\\Exchange\\HoldShot.

With gestures enabled, hold for 0.4 s on Mac or press Alt+Q on Windows and drag. Windows tries Ctrl+Alt+A if Alt+Q is busy. Hold still for 1.2 s for recording. Drag the saved image thumbnail to a file drop target, pin it, run system OCR, mark rectangles on a copy or locate the file. Right-click a Windows pin to close.

[Build](BUILD.md) · [Licenses](WIRE-LICENSES.txt)
