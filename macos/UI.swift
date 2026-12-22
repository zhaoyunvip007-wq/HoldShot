import SwiftUI

private struct LaunchButton: ButtonStyle {
    let raised: Bool
    func makeBody(configuration: Configuration) -> some View {
        LaunchLabel(configuration:configuration,raised:raised)
    }
}

private struct LaunchLabel: View {
    let configuration: ButtonStyleConfiguration
    @Environment(\.colorScheme) private var scheme
    @Environment(\.isEnabled) private var enabled
    let raised: Bool
    @State private var hovered = false

    var body: some View {
        let dark = scheme == .dark
        let hover = hovered && enabled
        let ink = dark ? Color.white : .black
        let fill = dark ? Color.white.opacity(hover ? 0.09 : 0.055) : Color(white:hover ? 0.98 : 1)
        let shape = RoundedRectangle(cornerRadius:raised ? 9 : 6,style:.continuous)
        configuration.label
            .padding(.horizontal,raised ? 16 : 6)
            .frame(height:raised ? 35 : 26)
            .contentShape(shape)
            .background(raised ? fill : ink.opacity(hover ? 0.055 : 0),in:shape)
            .overlay(shape.strokeBorder(ink.opacity(raised ? (hover ? 0.14 : 0.085) : 0)))
            .opacity(enabled ? (configuration.isPressed ? 0.6 : 1) : 0.46)
            .onHover { hovered = $0 }
    }
}

private struct StandbySwitch: ToggleStyle {
    func makeBody(configuration: Configuration) -> some View {
        Button { configuration.isOn.toggle() } label: {
            HStack(spacing:7) {
                Capsule().fill(configuration.isOn ? Color.blue : Color.gray.opacity(0.65))
                    .frame(width:28,height:16)
                    .overlay(alignment:configuration.isOn ? .trailing : .leading) {
                        Circle().fill(.white).frame(width:12,height:12).padding(2)
                    }
                configuration.label
            }
        }.buttonStyle(.plain)
         .accessibilityValue(configuration.isOn ? tr("开","On") : tr("关","Off"))
    }
}

struct SettingsView: View {
    static let size = NSSize(width:560,height:450)
    @ObservedObject var wire = bridge
    @ObservedObject var model: Controller
    @Environment(\.colorScheme) private var scheme
    @State private var recent = [RecentCapture]()
    @AppStorage("appearance") private var appearance = "system"

    private var dark: Bool { scheme == .dark }
    private var canvas: Color { dark ? Color(red:0.118,green:0.125,blue:0.141) : Color(red:0.961,green:0.961,blue:0.969) }
    private var ink: Color { dark ? Color(red:0.925,green:0.933,blue:0.949) : Color(white:0.115) }
    private var muted: Color { dark ? Color(red:0.62,green:0.645,blue:0.69) : Color(white:0.425) }
    private var subtle: Color { dark ? Color(red:0.545,green:0.57,blue:0.62) : Color(white:0.46) }
    private var accent: Color { dark ? Color(red:0.43,green:0.66,blue:1) : Color(red:0,green:0.4,blue:0.8) }
    private var delay: String { String(format:"%.1f", model.delay) }
    private var movieDelay: String { String(format:"%.1f", HoldGesture.movieDelay) }
    private var wireColor: Color { wire.paused ? .gray : wire.ready ? .green : .yellow }
    private var wireDetail: String {
        [wire.device,wire.summary,wire.latency == "—" ? "" : wire.latency].filter { !$0.isEmpty }.joined(separator:" · ")
    }
    private var wireLabel: String {
        if wire.paused { return tr("Wire 已关","Wire off") }
        if wire.needsUnlock { return tr("Wire 待解锁","Wire locked") }
        if wire.ready {
            if wire.summary == "测速中…" { return tr("Wire 测速中…","Testing Wire…") }
            if wire.latency != "—" { return "Wire · " + wire.latency }
            return tr("Wire 已连接","Wire connected")
        }
        if wire.session != nil { return tr("Wire 连接中","Wire connecting") }
        return wire.trusted == nil ? tr("Wire 待配对","Wire unpaired") : tr("Wire 离线","Wire offline")
    }
    private var status: String {
        if model.active { return model.state }
        if model.checkingScreen { return tr("正在检测…","Checking…") }
        if !model.screen { return tr("检测录屏权限","Check access") }
        if model.paused { return tr("手势已暂停","Gestures paused") }
        return model.running ? tr("手势已就绪","Gestures ready") : tr("重启应用","Relaunch")
    }
    private var guidance: String {
        if model.active { return model.state }
        if !model.screen { return tr("截图和录屏需要屏幕录制权限，点击右上角检测。","Check screen recording access at the top right to start capturing.") }
        if model.paused && !model.floating { return tr("全局手势与快捷键已暂停，可使用下方按钮。","Hotkeys are off. Use the buttons below.") }
        if model.paused { return tr("点击悬浮球截图，长按松开录屏。全局快捷键已释放。","Click the bubble to capture, hold for video. Hotkeys off.") }
        if !model.running { return tr("手势未启动，请重新打开 HoldShot。","Relaunch HoldShot to enable gestures.") }
        let whereToHold = model.everywhere ? tr("空白处","In an empty area,") : tr("浏览器空白处","In a browser,")
        return tr("\(whereToHold)按住 \(delay) 秒截图，按住 \(movieDelay) 秒录屏。",
                  "\(whereToHold) hold \(delay) s for a screenshot or \(movieDelay) s to record.")
    }

    private func dot(_ color:Color) -> some View {
        Circle().fill(color).frame(width:6,height:6).accessibilityHidden(true)
    }
    private var header: some View {
        HStack {
            Spacer()
            Button {
                if !model.screen { model.checkScreen() }
                else if model.running || model.paused { model.toggle() }
                else { model.restart() }
            } label: {
                HStack(spacing:6) {
                    dot(model.active ? .red : !model.screen ? .orange : model.running ? .green : .gray)
                    Text(status)
                }
            }
            .help(model.active ? status : model.running ? tr("暂停手势","Pause gestures") : model.paused && model.screen ? tr("恢复手势","Resume gestures") : status)
            .disabled(model.active || model.checkingScreen || model.selecting)
        }.foregroundStyle(muted).padding(.horizontal,18).frame(height:44)
    }

    private var actions: some View {
        HStack(spacing:10) {
            Button(action:model.selectShot) {
                HStack(spacing:8) {
                    Image(systemName:"viewfinder").foregroundStyle(accent)
                    Text(tr("立即截图","Screenshot"))
                }
            }.disabled(model.active || model.selecting || model.checkingScreen)
            Button {
                if model.active { model.stopMovie() } else { model.selectMovie() }
            } label: {
                HStack(spacing:8) {
                    Image(systemName:model.active ? "stop.circle.fill" : "record.circle")
                        .foregroundStyle(model.active ? Color.red : accent)
                    Text(model.active ? model.stopLabel : tr("开始录屏","Record"))
                }
            }
            .disabled(model.active ? !model.canStop : model.selecting || model.checkingScreen || !model.canChangeAudio)
            .help(model.active ? model.stopLabel : model.lockWindow
                  ? tr("从目标窗口内拖动选区","Drag inside the target window")
                  : tr("拖动选择屏幕区域","Drag to select an area"))
            Button(action:wire.configure) {
                HStack(spacing:8) {
                    dot(wireColor)
                    Text(wire.needsUnlock ? tr("解锁 Wire…","Unlock Wire…") : wire.ready ? tr("Wire 测速","Test Wire") : tr("Wire 配对…","Pair Wire…"))
                }
            }
            .help(wire.paused ? tr("开启 Wire 并配对 Windows","Enable Wire and pair with Windows") : wireDetail)
        }
        .font(.system(size:12,weight:.medium))
        .buttonStyle(LaunchButton(raised:true))
    }

    private func shortcut(_ key:String, _ title:String) -> some View {
        HStack(spacing:6) {
            Text(key).font(.system(size:11,design:.monospaced)).foregroundStyle(muted)
                .padding(.horizontal,6).frame(height:20)
                .background(ink.opacity(0.06),in:RoundedRectangle(cornerRadius:4))
                .overlay(RoundedRectangle(cornerRadius:4).strokeBorder(ink.opacity(0.1)))
            Text(title).foregroundStyle(subtle)
        }
    }
    private var hero: some View {
        VStack(spacing:0) {
            Text("HoldShot").font(.system(size:24,weight:.semibold)).tracking(-0.6)
            Text(guidance).foregroundStyle(muted).padding(.top,9)
            actions.padding(.top,24)
            HStack(spacing:16) {
                if model.paused {
                    Toggle(tr("悬浮球","Floating button"),isOn:$model.floating)
                    Toggle(tr("登录时启动","Launch at login"),isOn:Binding(get:{model.login},set:{_ in model.toggleLogin()}))
                } else {
                shortcut(tr("按住 ","Hold ") + delay + "s",tr("截图","Screenshot"))
                shortcut(tr("按住 ","Hold ") + movieDelay + "s",tr("录屏","Record"))
                shortcut("⌃⌥S",tr("发送剪贴板","Send clipboard"))
                    .help(wire.ready ? wireDetail : tr("需先连接 Wire","Requires a Wire connection"))
                }
            }.toggleStyle(StandbySwitch()).padding(.top,16)
        }.padding(.top,26)
    }

    private func recentRow(_ item:RecentCapture, now:Date) -> some View {
        let video = item.url.pathExtension.lowercased() == "mp4"
        let formatter = RelativeDateTimeFormatter()
        formatter.locale = Locale(identifier:model.english ? "en_US" : "zh_CN")
        formatter.dateTimeStyle = .named
        return Button {
            if FileManager.default.fileExists(atPath:item.url.path) {
                NSWorkspace.shared.activateFileViewerSelecting([item.url])
            } else { model.recentRevision += 1 }
        } label: {
            HStack(spacing:8) {
                Image(systemName:video ? "record.circle" : "viewfinder").foregroundStyle(muted).frame(width:14)
                Text(item.url.lastPathComponent).truncationMode(.middle).layoutPriority(1)
                Text((item.url.deletingLastPathComponent().path as NSString).abbreviatingWithTildeInPath)
                    .foregroundStyle(subtle).truncationMode(.head)
                Spacer(minLength:4)
                Text(formatter.localizedString(for:item.date,relativeTo:now)).foregroundStyle(subtle).fixedSize()
            }.lineLimit(1).frame(maxWidth:.infinity,alignment:.leading)
        }.help(item.url.path)
    }
    private var files: some View {
        VStack(alignment:.leading,spacing:0) {
            Text(tr("最近捕获","Recent captures")).foregroundStyle(subtle).fontWeight(.medium).padding(.leading,6)
            TimelineView(.periodic(from:.now,by:60)) { time in
                VStack(alignment:.leading,spacing:2) {
                    if recent.isEmpty {
                        Text(tr("截图和录屏保存后会显示在这里。","Saved screenshots and recordings will appear here."))
                            .foregroundStyle(muted).padding(.leading,6).frame(height:26)
                    }
                    ForEach(recent) { item in recentRow(item,now:time.date) }
                }
            }.frame(height:54,alignment:.topLeading).padding(.top,6)
            Text(tr("快捷位置","Quick access")).foregroundStyle(subtle).fontWeight(.medium).padding(.leading,6).padding(.top,17)
            HStack(spacing:10) {
                Button(action:model.openShots) { Label(tr("截图文件夹","Screenshots"),systemImage:"folder") }
                Button(action:model.openFolder) { Label(tr("录屏文件夹","Recordings"),systemImage:"folder") }
                Button(action:wire.openReceived) { Label(tr("Wire 收件箱","Wire inbox"),systemImage:"tray") }
            }.foregroundStyle(muted).padding(.top,6)
        }
        .frame(maxWidth:.infinity,alignment:.leading).padding(.horizontal,42)
        .task(id:model.recentRevision) {
            let pending = model.pendingMovie
            let items = await Task.detached(priority:.utility) { RecentCapture.latest(excluding:pending) }.value
            if !Task.isCancelled { recent = items }
        }
        .onReceive(NotificationCenter.default.publisher(for:RecentCapture.saved).receive(on:RunLoop.main)) { _ in
            model.recentRevision += 1
        }
        .onChange(of:model.phase) { _, phase in if phase == .idle { model.recentRevision += 1 } }
    }

    private func panelButton(_ panel:Controller.Panel, _ icon:String, _ title:String) -> some View {
        Button { model.panel = model.panel == panel ? nil : panel } label: {
            Image(systemName:icon).frame(width:16).font(.system(size:14))
        }.help(title).accessibilityLabel(title).foregroundStyle(model.panel == panel ? accent : muted)
    }
    private var language: some View {
        Button(model.english ? "中" : "EN",action:model.language)
            .help(model.english ? "简体中文" : "English").disabled(model.active)
    }
    private var separator: some View {
        Rectangle().fill(muted.opacity(0.32)).frame(width:1,height:10)
    }
    private var footer: some View {
        HStack(spacing:4) {
            panelButton(.settings,"gearshape",tr("偏好设置","Preferences"))
            panelButton(.help,"questionmark.circle",tr("手势帮助","Gestures"))
            language
            Spacer(minLength:4)
            Button(model.sound ? tr("收音 开","Audio on") : tr("收音 关","Audio off"),action:model.toggleSound)
                .foregroundStyle(model.sound ? accent : muted).disabled(!model.canChangeAudio)
                .help(tr("系统声音与麦克风","System audio and microphone"))
            separator
            Button(model.lockWindow ? tr("锁定窗口","Window") : tr("屏幕区域","Region")) { model.lockWindow.toggle() }
                .disabled(model.active || model.selecting)
                .help(tr("切换录屏方式","Switch recording mode"))
            separator
            Button(action:wire.toggle) {
                HStack(spacing:6) { dot(wireColor); Text(wireLabel).lineLimit(1).minimumScaleFactor(0.85) }
            }.help(wireDetail + "\n" + (wire.paused ? tr("开启 Wire","Enable Wire") : tr("关闭 Wire","Disable Wire")))
        }
        .foregroundStyle(muted).font(.system(size:11)).padding(.horizontal,12).frame(height:36)
        .overlay(alignment:.top) { Rectangle().fill(ink.opacity(0.08)).frame(height:1) }
    }

    private func pair(_ name:String,_ value:String) -> some View {
        HStack(spacing:10) {
            Text(name).fontWeight(.medium)
            Spacer(minLength:4)
            Text(value).foregroundStyle(muted).multilineTextAlignment(.trailing)
        }
    }
    private var help: some View {
        VStack(spacing:12) {
            pair(tr("选字","Select text"),tr("按下后直接拖动","Drag immediately"))
            pair(tr("截图","Screenshot"),tr("按住 \(delay)s，见绿色十字后拖动","Hold \(delay)s, then drag on green"))
            pair(tr("录屏","Record"),tr("按住 \(movieDelay)s，见红色十字后拖动","Hold \(movieDelay)s, then drag on red"))
            pair(tr("取消","Cancel"),tr("拖回起点松手，或取消倒计时","Drag back or cancel the countdown"))
            pair(tr("手动选区","Manual capture"),tr("按 Esc 取消","Esc to cancel"))
            pair(tr("定位文件","Find file"),tr("点按最近捕获，在访达中显示","Click a recent file to reveal it"))
        }
    }
    private var preferences: some View {
        VStack(spacing:10) {
            pair(tr("截图长按","Hold to capture"),delay + tr(" 秒"," s"))
            Picker(tr("截图长按","Hold to capture"),selection:$model.delay) {
                ForEach([0.3,0.4,0.5,0.7],id:\.self) { value in
                    Text(String(format:"%.1fs",value)).tag(value)
                }
            }.disabled(model.active)
            pair(tr("录屏方式","Record mode"),tr("\(movieDelay) 秒触发","Hold \(movieDelay) s"))
            Picker(tr("录屏方式","Record mode"),selection:$model.lockWindow) {
                Text(tr("锁定窗口","Window")).tag(true)
                Text(tr("屏幕区域","Screen region")).tag(false)
            }.disabled(model.active)
            Divider()
            HStack {
                Text(tr("同时录制系统声音与麦克风","System audio and mic"))
                Spacer()
                if model.denied { Button(tr("授权","Allow"),action:model.openMic).foregroundStyle(accent) }
                Toggle(tr("收音","Audio"),isOn:Binding(get:{model.sound},set:model.changeSound))
                    .disabled(!model.canChangeAudio)
            }
            HStack {
                Text(tr("手势范围","Gestures"))
                Spacer()
                Text(model.everywhere ? tr("所有应用","All apps") : tr("仅浏览器","Browsers only")).foregroundStyle(muted)
                Toggle(tr("手势应用于所有应用","Use gestures in all apps"),isOn:$model.everywhere).disabled(model.active)
            }
            HStack {
                Text(tr("外观","Appearance"))
                Spacer()
                Picker(tr("外观","Appearance"),selection:$appearance) {
                    Text(tr("系统","Auto")).tag("system")
                    Text(tr("浅色","Light")).tag("light")
                    Text(tr("深色","Dark")).tag("dark")
                }.frame(width:184)
            }
            Divider()
            HStack {
                Button(action:model.revealApplication) {
                    HStack(spacing:8) {
                        Text("HoldShot " + (Bundle.main.object(forInfoDictionaryKey:"CFBundleShortVersionString") as? String ?? ""))
                        Image(systemName:"folder")
                    }
                }.help(tr("定位当前应用","Show in Finder"))
                Spacer()
                Button(tr("重启应用","Relaunch"),action:model.restart).disabled(model.active)
            }
            HStack {
                Button { model.checkScreen() } label: {
                    HStack(spacing:8) {
                        Text(tr("权限检测","Check access"))
                        Image(systemName:model.screen ? "checkmark.circle" : "exclamationmark.circle")
                            .foregroundStyle(model.screen ? Color.green : .orange)
                    }
                }.disabled(model.checkingScreen || model.active)
                Spacer()
                Button(model.english ? "切换中文" : "English",action:model.language).disabled(model.active)
                Spacer()
                Button(tr("退出","Quit"),action:model.quit).foregroundStyle(.red)
            }
        }
        .controlSize(.small).pickerStyle(.segmented).labelsHidden().toggleStyle(.switch)
    }

    private func popover(_ panel: Controller.Panel) -> some View {
        VStack(spacing:12) {
            HStack {
                Text(panel == .settings ? tr("捕获与偏好设置","Capture preferences") : tr("手势速查","Gesture guide"))
                    .fontWeight(.semibold)
                Spacer()
                Button(tr("完成","Done")) { model.panel = nil }
                    .keyboardShortcut(.cancelAction).foregroundStyle(accent)
            }
            if panel == .settings { preferences } else { help }
        }
        .buttonStyle(.plain)
        .padding(16).frame(width:306)
        .background(dark ? Color(red:0.145,green:0.157,blue:0.18) : .white,
                    in:RoundedRectangle(cornerRadius:14))
        .overlay(RoundedRectangle(cornerRadius:14).strokeBorder(ink.opacity(0.13)))
        .shadow(color:.black.opacity(dark ? 0.45 : 0.14),radius:15,y:5)
        .padding(.leading,16).padding(.bottom,8)
    }

    var body: some View {
        VStack(spacing:0) {
            ZStack(alignment:.bottomLeading) {
                VStack(spacing:0) {
                    header
                    hero
                    Spacer(minLength:18)
                    files
                    Spacer().frame(height:24)
                }
                .allowsHitTesting(model.panel == nil)
                .accessibilityHidden(model.panel != nil)
                if let panel = model.panel {
                    Color.clear.contentShape(Rectangle()).onTapGesture { model.panel = nil }
                    popover(panel)
                }
            }
            footer
        }
        .font(.system(size:12)).foregroundStyle(ink)
        .buttonStyle(LaunchButton(raised:false))
        .frame(width:Self.size.width,height:Self.size.height)
        .background(canvas).ignoresSafeArea()
        .preferredColorScheme(appearance == "dark" ? .dark : appearance == "light" ? .light : nil)
    }
}
