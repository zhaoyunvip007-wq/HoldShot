## HoldShot 3.1.0 正式版

Mac 和 Windows 现在可以通过 HoldShot Wire 在局域网内直接互发截图、文字和录屏。两台设备配对后，截图可以直接粘贴到对端支持图片的输入框。

[下载 Windows 11 x64](https://github.com/zhaoyunvip007-wq/HoldShot/releases/download/v3.1.0/HoldShot-Windows11-x64.zip) · [下载 macOS 15+ 通用版](https://github.com/zhaoyunvip007-wq/HoldShot/releases/download/v3.1.0/HoldShot-macOS-universal.zip) · [SHA-256 校验值](https://github.com/zhaoyunvip007-wq/HoldShot/releases/download/v3.1.0/SHA256SUMS.txt)

### 主要变化

- Wire 取代 SMB 文件夹轮询。旧共享文件保留，离线期间的内容不会自动补发。
- Windows 可按 Alt+Q 后拖动截图。取景器提供放大镜、色值和构图线，拖动选框时整帧更新，修复了明暗闪烁。
- Windows 收到截图后同时写入 DIB、PNG 和位图。若剪贴板内容被替换，右键托盘可选择「重新复制收到的截图」。
- 截图后可拖动缩略图、钉屏、离线识别文字、添加矩形标注或定位文件。

### 安装与升级

- **Windows 11 x64** 从托盘退出 HoldShot，备份原程序目录，完整解压覆盖后运行 HoldShot.exe。程序未做发布者签名。
- **macOS 15 或更高版本** 支持 Apple 芯片及 Intel。退出旧版，将解压的 HoldShot.app 放入「应用程序」。应用采用临时签名，未公证。更新后如无法截图，请检查屏幕录制权限并在应用内重新检测。
- **从旧版升级** 请两端都使用 Wire 版本。先在 Windows 开启 Wire，再在 Mac 点「配对」，仅在可信局域网内、两端六位码一致时确认。配对允许对端写入剪贴板和传入录屏。Mac 按 Control+Option+S，Windows 按 Ctrl+Alt+S 可主动发送剪贴板。
- **已使用 3.1.0 RC2** 截图、粘贴和传输逻辑保持不变，原有配对可以继续使用。RC2 与正式版共用数字版本号，检查更新可能不会提示替换。若需切换到正式包，请从本页手动下载。

### 回退

退出程序后，使用保留的 [3.1.0 RC2 安装包](https://github.com/zhaoyunvip007-wq/HoldShot/releases/tag/v3.1.0-rc.2) 替换即可。若需退回 SMB 版本，请两端一起恢复对应的旧程序。
