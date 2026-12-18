## HoldShot 3.2.2 · Mac 与 Windows 同步更新

[下载 Windows 11 x64](https://github.com/zhaoyunvip007-wq/HoldShot/releases/download/v3.2.2/HoldShot-Windows11-x64.zip) · [下载 macOS 15+ 通用版](https://github.com/zhaoyunvip007-wq/HoldShot/releases/download/v3.2.2/HoldShot-macOS-universal.zip) · [SHA-256 校验值](https://github.com/zhaoyunvip007-wq/HoldShot/releases/download/v3.2.2/SHA256SUMS.txt)

### 截图发送与重连

- **Mac** 唤醒时不再重复请求钥匙串密码。重新启动后若 Wire 待解锁，可在截图卡片点「解锁并发送到 Windows」。连接超时可输入 Windows 的 IPv4 地址。
- **Windows** 卡片会跟随连接状态更新。离线时点「连接 Mac…」进入 Wire 设置，连接后可从仍显示的卡片发送原图。
- **两端** 手动发送截图时，只有收到对应图片的回执才显示成功。未接收可重试，其他截图的回执不会覆盖当前结果。

### 升级

结束录制并退出旧程序。先保留旧程序备份，避免同时运行两个副本。

- **Windows 11 x64** 在托盘菜单退出，完整解压 Windows ZIP，运行 HoldShot.exe。程序未做发布者签名。
- **macOS 15+** 支持 Apple 芯片和 Intel。将解压后的 HoldShot.app 放入「应用程序」。应用采用本地签名，未公证。如果截图不可用，点主界面右上角检测权限，在「录屏与系统录音」核对当前应用的路径并重新打开。若收音关闭，请点击「收音 关」并按系统提示确认麦克风权限。
- **已使用 3.1.0 或 3.2.0 Wire** 继续使用原来的配对和设置。无需先解除配对。若未连接，在 Windows 点「Wire 配对」后开启 Wire，再在 Mac 点「Wire 配对」。仅在可信局域网内且六位码一致时确认。旧共享目录版本请两端一起升级。

如需回退，退出后恢复备份或下载 [3.2.0 正式版](https://github.com/zhaoyunvip007-wq/HoldShot/releases/tag/v3.2.0)。
