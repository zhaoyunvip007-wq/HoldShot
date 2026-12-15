## HoldShot 3.1.0 · Wire 双端预览版

请从本页 Assets 下载同一组 **HoldShot-Windows11-x64.zip** 和 **HoldShot-macOS-universal.zip**。可用 SHA256SUMS.txt 核对文件。两个包均为测试版，Windows 未做发布者签名，Mac 为临时签名、未公证。

- Windows 11 x64 可原位升级。先从托盘退出旧版，备份原程序，解压新包并替换原目录内的 HoldShot.exe 和配套文件。保留原路径，快捷方式可继续使用。旧版“检查更新”只打开下载页。
- Mac 支持 Apple 芯片与 Intel，需 macOS 15 或更高。退出旧版后，将解压的 HoldShot.app 放入“应用程序”。若录屏权限没有生效，在应用设置中点“重新检测”。
- 新版取消了 SMB 队列。两端均须升级为本版，旧共享文件不会自动搬迁。先在 Windows 开启 Wire，再在 Mac 开启并点“配对”。只在两端六位码一致时确认。配对允许对方写入剪贴板和发送录屏，请使用可信网络。
- Mac 按 ⌃⌥S，Windows 按 Ctrl+Alt+S 发送。连接后可测 100 次往返。Windows 按 Alt+Q 拖动截图，也保留了空白处长按和托盘入口。截图后可拖动缩略图、钉屏、识别文字、标注矩形或定位文件。

Windows 接收截图后同时提供 DIB、PNG 和位图，右键托盘可重新复制收到的截图。

本版仍需真实双机测试。回退时退出两端预览版，恢复原来的配套程序。
