# HoldShot

按下直接拖动选字，长按再拖动截图或录屏。鼠标左键和按下式触控板都可以用。

Drag to select text. Hold and drag to capture a region or record a video. [English guide](README.en.md)

**[下载 Mac 版](https://github.com/zhaoyunvip007-wq/HoldShot/releases/latest/download/HoldShot-macOS-universal.zip) · [下载 Windows 版](https://github.com/zhaoyunvip007-wq/HoldShot/releases/latest/download/HoldShot-Windows11-x64.zip) · [发行说明与校验值](https://github.com/zhaoyunvip007-wq/HoldShot/releases/latest)**

<img src="docs/zh.png" width="380" alt="中文版布局预览"> <img src="docs/en.png" width="380" alt="English layout preview">

上图为 Windows 布局预览。Mac 沿用同一分组，另有权限设置和深色外观。默认中文，点左下角 **EN** 切换，点 **中文** 切回。应用会记住选择。

## 怎么用

| 操作 | 手势 | 结果 |
| --- | --- | --- |
| 选字 | 按下立即拖动 | 像平常一样选中文字 |
| 截图 | 原地按住约 0.4 秒，出现绿色十字就拖动 | 松手复制到剪贴板，可直接粘贴。不会自动保存图片文件 |
| 录屏 | 原地按住满 1.2 秒，出现红色十字再拖动 | 松手倒计时 3 秒，录完点浮条上的「停止」保存 MP4 |

开始拖动后，截图不会变成录屏。想取消就拖回起点再松手。截图等待可改为 0.3、0.4、0.5 或 0.7 秒。框选请在同一显示器内完成。

**系统声音和麦克风** 默认关闭，关闭时只录画面。打开后会一起录入系统声音和默认麦克风，请留意其他应用播放的声音。录制前检查麦克风权限和音频设备。点「录屏文件夹」可以直接找到视频。

### Mac 录屏浮条

- 倒计时或录制时，点 **无声** 开始收音，点 **有声** 切回静音。应用会记住上次的选择。首次开启需要允许麦克风，授权期间倒计时会等待。
- 点击齿轮返回主窗口。录制中可以从主窗口、菜单栏或浮条停止。等保存完成再打开 MP4，切换只影响后面的片段。
- 录制时开启声音会写入本地临时音频，结束后将两路音频混合到同一条 AAC 音轨，再清理临时文件。混合期间需要额外的可用磁盘空间。
- Windows 2.1.0 请在录屏前决定是否收音。

## 安装

- **macOS 15 及以上**，支持 Apple 芯片和 Intel。解压，把 HoldShot.app 放到「应用程序」，再打开。点「去授权」，在「系统设置 → 隐私与安全性」允许「辅助功能」和「录屏与系统录音」。按系统提示退出并重新打开。齿轮可以切换所有应用或仅浏览器。收起或关闭窗口后，点 Dock 里的 HoldShot 或菜单栏取景框图标返回。退出后可在访达「应用程序」里双击 HoldShot。视频保存在 `~/Movies/HoldShot`。
- **Windows 11 x64**，适用于 Intel 或 AMD。全部解压到本机文件夹，双击 HoldShot.exe。收起后点任务栏通知区域的图标。视频保存在系统「视频」文件夹下的 HoldShot 子目录。需要系统媒体组件。此版本已交叉编译并测试手势、布局和混音逻辑，尚未在 Windows 真机验证。

安装包内有 **Practice.html**，可在浏览器中离线试用。Mac 也可以从菜单栏打开练习页。退出后再次打开应用即可。

Mac 版使用本地临时签名，未做 Apple 开发者公证。Windows 版没有发布者签名。系统可能提示无法验证开发者或阻止启动。请核对来源和 SHA-256，或从源码构建。升级或重新编译后，如果 Mac 系统开关已开、应用仍显示等待授权，请只移除对应的 HoldShot 授权条目，重新添加已安装的应用，再重启 HoldShot。

## 隐私与源码

应用在启用手势时处理鼠标按下、拖动与松开事件。截图写入系统剪贴板，视频保存到本机。应用不上传截图、视频或音频，不含遥测。系统剪贴板同步或云盘同步取决于你的设备设置。

[构建与测试](BUILD.md) · [MIT 许可](LICENSE)
