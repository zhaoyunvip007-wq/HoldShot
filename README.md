# HoldShot 3.2.0

截图、录屏，在 Mac 和 Windows 之间互传文字、图片和视频。无需配对也可以本地使用。

[下载 Windows 11 x64](https://github.com/zhaoyunvip007-wq/HoldShot/releases/download/v3.2.0/HoldShot-Windows11-x64.zip) · [下载 macOS 15+ 通用版](https://github.com/zhaoyunvip007-wq/HoldShot/releases/download/v3.2.0/HoldShot-macOS-universal.zip) · [升级说明与校验值](https://github.com/zhaoyunvip007-wq/HoldShot/releases/tag/v3.2.0)

[English](README.en.md) · [构建与测试](BUILD.md)

| macOS | Windows |
| --- | --- |
| ![Mac 中文浅色界面预览](docs/mac-zh.png) | ![Windows 中文浅色界面预览](docs/zh.png) |

## 用新首页开始

- 点击「立即截图」或「开始录屏」后拖选，暂停手势时仍可操作。锁定窗口时从目标窗口内开始拖动，跨窗口录制请切换到「屏幕区域」。
- 点击「最近捕获」中的文件，可在访达或资源管理器中定位。下方有截图、录屏和 Wire 收件箱的快捷入口。
- 左下角齿轮可调截图等待时间，选择跟随系统、浅色或深色。底栏可以切换收音、录屏范围和 Wire。
- 从 3.1.0 升级可沿用 Wire 配对。结束录制，退出旧程序并保留备份，再安装新版本。Mac 请避免同时打开两个同名副本，遇到权限问题时点右上角检测并核对应用路径。

## 第一次连接

1. 先结束录屏，退出两端旧程序。保留原程序用于回退。解压后分别运行 HoldShot.app 和 HoldShot.exe。Mac 需 macOS 15 或更新版本，Windows 需 Windows 11 x64。Mac 包为本地签名，未公证。Windows 包未做发布者签名。
2. 在可信局域网内，先在 Windows 点「Wire 配对」并选择「开启 Wire」，再打开 Mac 主界面的 Wire 开关。首次使用时按系统提示授予所需的本地网络权限。Windows 监听 TCP 49384，使用 mDNS 公布服务。Mac 搜索到设备后点「配对」。如果没有发现设备，可在 Mac 上点「配对」输入对端 IPv4 地址。
3. 两台设备同时显示相同的六位数字时，在两端各自确认。对方可以向本机剪贴板写入文字或图片，也可以传入录屏。陌生请求或号码不一致时点取消。每端只保留一个配对，密钥分别保存在钥匙串和 Windows 凭据管理器。更换设备或只有一端保存成功时，在两端菜单中解除配对后重新连接。
4. 已连接时在任一端点「Wire 测速」。一次测量包含 100 个往返，显示 P50 和 P95。这个数字只反映加密连接上的小消息往返。实际粘贴还会用到图像处理、剪贴板和目标软件。
5. 先用无敏感内容的文字测试。Mac 按 ⌃⌥S，Windows 按 Ctrl+Alt+S 主动发送剪贴板，在另一端粘贴。传输不依赖两台机器的时钟同步。断线不走共享目录，也不补发离线内容。

## 截图与录屏

- Mac 允许屏幕录制后，原地按住默认 0.4 秒，出现取景器后拖动。Windows 可在空白处长按，也可按 Alt+Q 后直接拖动。如果被占用，主界面显示备用键 Ctrl+Alt+A 或「托盘」。Esc 或右键取消。
- 取景器按 20 Hz 节奏合并刷新，显示 12 倍放大图、HEX 色值和构图线。原地继续按到 1.2 秒切换到录屏。
- 截图成功落盘后，右下角出现缩略卡。悬停保留，拖动图片可向支持文件拖放的软件提交 PNG。按钮支持发送、钉屏、离线 OCR、矩形标注、定位。Windows 右键关闭钉屏，标注时拖动矩形即另存副本。Mac 可撤销、保存并复制标注副本。OCR 依赖系统识别语言，结果写入剪贴板。
- 两端默认关闭 Wire 和自动发送。开启自动发送后，仅在对端在线时发送新截图。录屏在保存后可手动发送。视频按 32 KiB 分片，最大 32 GiB，接收完成后改名为 MP4。发送中断需重发。
- 「收件箱」打开本机文件夹。Mac 在 ~/Exchange/HoldShot/Mac 收件箱，Windows 在 %LOCALAPPDATA%\\HoldShot\\Exchange\\HoldShot\\Windows 收件箱。Windows 收到图片后，可直接在支持图片的聊天框里按 Ctrl+V。若剪贴板被占用或已被其他内容替换，可右键托盘图标，点「重新复制收到的截图」。图片默认只写剪贴板，可选择自动保存。录屏默认保存。手动检查更新会访问 GitHub。
- 回退时退出两端程序，再启动原版本。如退回使用共享目录的旧版，两端需一起回退。

[主程序许可](LICENSE) · [历史传输组件](RELAY-LICENSE.txt) · [Mbed TLS 与 LZ4](WIRE-LICENSES.txt)
