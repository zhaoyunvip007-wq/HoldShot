## HoldShot 3.3.1 · Mac 与 Windows 同步更新

[下载 Windows 11 x64](https://github.com/zhaoyunvip007-wq/HoldShot/releases/download/v3.3.1/HoldShot-Windows11-x64.zip) · [下载 macOS 15+ 通用版](https://github.com/zhaoyunvip007-wq/HoldShot/releases/download/v3.3.1/HoldShot-macOS-universal.zip) · [SHA-256 校验值](https://github.com/zhaoyunvip007-wq/HoldShot/releases/download/v3.3.1/SHA256SUMS.txt)

### 悬浮球与登录启动

- 悬浮球是截图和录屏的总开关。点一次同时开启两种手势，再点一次一起关闭。开启后在目标区域按住鼠标再拖选，默认按住 0.4 秒截图，1.2 秒录屏。截图、录屏结束或取消后仍保持开启。
- 拖动悬浮球可换位置，松开后自动贴近屏幕左右边缘。右键打开菜单。隐藏后可在 Mac 菜单栏或 Windows 托盘恢复。
- 待机时不监听全局长按，也不占用截图和发送剪贴板的快捷键。Wire 接收和截图卡片仍可用。也可以从主界面右上角切换。
- 在待机首页或悬浮球右键菜单开启「登录时启动」。首次使用需手动开启。彻底退出后悬浮球也会关闭。
- Mac 升级前请退出旧版，旧副本以 ZIP 备份。把新版移到「应用程序」并替换旧版后再启动，只保留一个可运行的 HoldShot.app。本地签名更新后系统可能要求重新授权。权限检测会列出发现的其他副本，不会自动重置权限。


### 截图发送与重连

- **Mac** 唤醒时不再重复请求钥匙串密码。重新启动后若 Wire 待解锁，可在截图卡片点「解锁并发送到 Windows」。连接超时可输入 Windows 的 IPv4 地址。
- **Windows** 卡片会跟随连接状态更新。离线时点「连接 Mac…」进入 Wire 设置，连接后可从仍显示的卡片发送原图。
- **两端** 手动发送截图时，只有收到对应图片的回执才显示成功。未接收可重试，其他截图的回执不会覆盖当前结果。

### 升级

结束录制并退出旧程序。先保留旧程序备份，避免同时运行两个副本。

- **Windows 11 x64** 在托盘菜单退出，完整解压 Windows ZIP，运行 HoldShot.exe。程序未做发布者签名。
- **macOS 15+** 支持 Apple 芯片和 Intel。将解压后的 HoldShot.app 放入「应用程序」。应用采用本地签名，未公证。如果截图不可用，点主界面右上角检测权限，在「录屏与系统录音」核对当前应用的路径并重新打开。若收音关闭，请点击「收音 关」并按系统提示确认麦克风权限。
- **已使用 3.1.0 或 3.2.0 Wire** 继续使用原来的配对和设置。无需先解除配对。若未连接，在 Windows 点「Wire 配对」后开启 Wire，再在 Mac 点「Wire 配对」。仅在可信局域网内且六位码一致时确认。旧共享目录版本请两端一起升级。

如需回退，退出后恢复备份或下载 [3.2.2 正式版](https://github.com/zhaoyunvip007-wq/HoldShot/releases/tag/v3.2.2)。
