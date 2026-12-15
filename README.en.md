# HoldShot 3.1.0 · Wire

[Download HoldShot 3.1.0](https://github.com/zhaoyunvip007-wq/HoldShot/releases/tag/v3.1.0)

Use matching Wire builds on macOS 15+ and Windows 11 x64. Quit the old pair first and retain both original apps for rollback. The Mac build is ad hoc signed and not notarized. The Windows binary is unsigned.

Enable Wire on Windows, then on the Mac. Pair on a trusted LAN. If mDNS discovery is unavailable, enter the Windows IPv4 address on the Mac. Confirm only if both six-digit codes match. Pairing grants the other device access to write clipboard data and deliver videos. Each side stores one key in the OS credential store. Forget the pairing on both sides to reset it. No SMB polling or offline forwarding.

Use Control+Option+S or Ctrl+Alt+S to send clipboard content. The Mac speed button and Windows Wire status area measure 100 small round trips. These timings exclude clipboard rendering. Local inboxes live under ~/Exchange/HoldShot and %LOCALAPPDATA%\\HoldShot\\Exchange\\HoldShot.

Hold for 0.4 s on Mac or press Alt+Q on Windows and drag. Windows tries Ctrl+Alt+A if Alt+Q is busy. Hold still for 1.2 s for recording. Drag the saved image thumbnail to a file drop target, pin it, run system OCR, mark rectangles on a copy or locate the file. Right-click a Windows pin to close.

[Build](BUILD.md) · [Licenses](WIRE-LICENSES.txt)
