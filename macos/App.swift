import SwiftUI
import AppKit
import ApplicationServices
import AVFoundation
import ScreenCaptureKit

final class Controller: NSObject, NSApplicationDelegate, ObservableObject, NSMenuDelegate, NSWindowDelegate {
    @Published var english = UserDefaults.standard.bool(forKey:"english") {
        didSet { UserDefaults.standard.set(english,forKey:"english"); updateIcon() }
    }
    @Published var lockWindow = UserDefaults.standard.object(forKey:"lockWindow") as? Bool ?? true {
        didSet { pointer.lockWindow = lockWindow; UserDefaults.standard.set(lockWindow,forKey:"lockWindow") }
    }
    enum Panel { case settings, help }
    @Published var panel: Panel?
    @Published var recentRevision = 0
    var pendingMovie: URL? { recorder.url }
    @Published var checkingScreen = false
    private var screenAccess = ScreenAccess()
    @Published var screen = false
    @Published var running = false
    @Published var paused = UserDefaults.standard.bool(forKey:"paused") {
        didSet { UserDefaults.standard.set(paused,forKey:"paused"); refresh() }
    }
    @Published var delay = UserDefaults.standard.object(forKey:"delay") as? Double ?? 0.4 {
        didSet { UserDefaults.standard.set(delay,forKey:"delay"); pointer.delay = delay }
    }
    @Published var everywhere = UserDefaults.standard.object(forKey:"everywhere") as? Bool ?? true {
        didSet { UserDefaults.standard.set(everywhere,forKey:"everywhere"); pointer.browsersOnly = !everywhere }
    }
    private let recorder = Recorder()
    private var waitingForQuit = false
    @Published var phase = Recorder.Phase.idle
    @Published var sound = UserDefaults.standard.bool(forKey:"recordSound") {
        didSet { UserDefaults.standard.set(sound,forKey:"recordSound") }
    }
    @Published var requestingMic = false
    @Published var denied = false
    var active:Bool { phase != .idle }
    var canChangeAudio:Bool { !requestingMic && recorder.canChangeAudio }
    var stopLabel:String { recorder.menuTitle }
    var canStop:Bool { phase == .countdown || phase == .capturing || phase == .preparing }
    @objc func stopMovie() { recorder.stop() }
    @Published private(set) var selecting = false
    private var selectors = [RecordingPanel]()

    @objc func selectMovie() {
        guard !active, !selecting, canChangeAudio, !NSScreen.screens.isEmpty else { return }
        guard screen else { checkScreen(then: selectMovie); return }
        selecting = true
        pointer.stop()
        hide()
        NSApp.activate(ignoringOtherApps:true)
        selectors = NSScreen.screens.map { display in
            RecordingPanel(display:display, lockWindow:lockWindow) { [weak self] region, target in
                guard let self else { return }
                self.dismissSelectors()
                guard let region else { self.show(); return }
                self.recorder.begin(region,on:display,target:target)
                if !self.active { self.show() }
            }
        }
        for picker in selectors { picker.orderFrontRegardless() }
        selectors.first?.makeKey()
    }
    private func dismissSelectors() {
        guard !selectors.isEmpty else { return }
        for picker in selectors { picker.orderOut(nil) }
        selectors.removeAll()
        selecting = false
        refresh()
    }
    func applicationDidResignActive(_ notification: Notification) { dismissSelectors() }
    func windowDidBecomeKey(_ notification: Notification) { recentRevision += 1 }
    func windowWillClose(_ notification: Notification) { panel = nil }
    @objc func selectShot() {
        guard !active, !selecting, let display = NSScreen.main else { return }
        guard screen else { checkScreen(then: selectShot); return }
        selecting = true
        pointer.stop()
        hide()
        let file = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString + ".png")
        let capture = Process()
        capture.executableURL = URL(fileURLWithPath:"/usr/sbin/screencapture")
        capture.arguments = ["-i","-s","-x","-t","png",file.path]
        capture.terminationHandler = { [weak self] job in
            DispatchQueue.main.async {
                defer { try? FileManager.default.removeItem(at:file) }
                guard let self else { return }
                self.selecting = false
                self.refresh()
                if job.terminationStatus == 0, let data = try? Data(contentsOf:file), !data.isEmpty {
                    self.pointer.finishShot(data,display)
                }
            }
        }
        do { try capture.run() }
        catch { selecting = false; refresh(); show(); NSSound.beep() }
    }
    @objc func openShots() {
        try? FileManager.default.createDirectory(at:ShotFile.folder,withIntermediateDirectories:true)
        NSWorkspace.shared.open(ShotFile.folder)
    }
    @objc func openFolder() {
        try? FileManager.default.createDirectory(at:MovieFile.folder,withIntermediateDirectories:true)
        NSWorkspace.shared.open(MovieFile.folder)
    }
    @objc func toggleSound() { changeSound(!sound) }
    func changeSound(_ on:Bool) {
        guard canChangeAudio else { return }
        denied = false
        if !on { apply(false); return }
        switch AVCaptureDevice.authorizationStatus(for:.audio) {
        case .authorized: apply(true)
        case .notDetermined:
            requestingMic = true
            recorder.waitForPermission()
            AVCaptureDevice.requestAccess(for:.audio) { [weak self] allowed in
                DispatchQueue.main.async {
                    guard let self else { return }
                    self.requestingMic = false
                    self.apply(allowed)
                    self.denied = !allowed
                    if !allowed { self.show() }
                }
            }
        default:
            apply(false)
            denied = true
            show()
            openMic()
        }
    }
    private func apply(_ on:Bool) {
        let ok = !on || AVCaptureDevice.default(for:.audio) != nil
        recorder.applyAudio(on && ok) { [weak self] actual in self?.sound = actual }
        if !ok {
            show()
            let alert = NSAlert()
            alert.messageText = tr("未找到麦克风","Microphone unavailable")
            alert.informativeText = tr("请连接麦克风后再开启声音。","Connect a microphone and try again.")
            alert.beginSheetModal(for:window)
        }
    }
    func openMic() {
        NSWorkspace.shared.open(URL(string:"x-apple.systempreferences:com.apple.preference.security?Privacy_Microphone")!)
    }
    private let pointer = Pointer()
    private var item: NSStatusItem!
    private var window: NSWindow!
    var state: String {
        switch phase {
        case .countdown: return tr("倒计时","Countdown")
        case .preparing: return tr("准备录屏","Starting")
        case .capturing: return tr("录制中","Recording")
        case .saving, .checking: return tr("保存中","Saving")
        case .idle: break
        }
        if paused { return tr("已暂停","Paused") }
        if !screen { return tr("请检测录屏","Check screen access") }
        return running ? tr("已开启","Enabled") : tr("请重新打开","Reopen")
    }
    func applicationDidFinishLaunching(_ notification: Notification) {
        item = NSStatusBar.system.statusItem(withLength:NSStatusItem.squareLength)
        item.menu = NSMenu()
        item.menu?.delegate = self
        bridge.start()
        pointer.recorder = recorder
        pointer.lockWindow = lockWindow
        recorder.audio = sound
        recorder.requestAudio = { [weak self] in self?.toggleSound() }
        recorder.openSettings = { [weak self] in self?.showSettings() }
        recorder.audioFailed = { [weak self] in self?.sound = false }
        recorder.changed = { [weak self] in
            guard let self else { return }
            self.phase = self.recorder.phase
            self.updateIcon()
            if !self.active && self.waitingForQuit {
                DispatchQueue.main.async { NSApp.reply(toApplicationShouldTerminate:true) }
            }
        }
        pointer.delay = delay
        let workspace = NSWorkspace.shared.notificationCenter
        for event in [NSWorkspace.didWakeNotification, NSWorkspace.sessionDidBecomeActiveNotification] {
            workspace.addObserver(self,selector:#selector(reconnectMouse),name:event,object:nil)
        }
        NotificationCenter.default.addObserver(self,selector:#selector(reconnectMouse),name:NSApplication.didChangeScreenParametersNotification,object:nil)
        pointer.browsersOnly = !everywhere
        refresh()
        if !CommandLine.arguments.contains("--login") { show() }
        NSWorkspace.shared.notificationCenter.addObserver(forName:NSWorkspace.didWakeNotification,object:nil,queue:.main){_ in
            if !bridge.paused{bridge.stop();bridge.start()}
        }
    }
    func applicationShouldHandleReopen(_ sender:NSApplication,hasVisibleWindows flag:Bool) -> Bool {
        show()
        return true
    }
    func applicationDidBecomeActive(_ notification: Notification) { if item != nil { refresh() } }
    func applicationShouldTerminate(_ sender:NSApplication) -> NSApplication.TerminateReply {
        guard recorder.active else { return .terminateNow }
        waitingForQuit = true
        recorder.stop()
        return .terminateLater
    }
    func applicationWillTerminate(_ notification: Notification) { bridge.stop(); pointer.stop() }
    func refresh() {
        let preflight = CGPreflightScreenCaptureAccess()
        let sc = screenAccess.refresh(preflight)
        if sc != screen { screen = sc }
        if screen && !paused && !selecting {
            pointer.start()
        } else if pointer.running {
            pointer.stop()
        }
        running = pointer.running
        if !active && sound && AVCaptureDevice.authorizationStatus(for:.audio) != .authorized {
            recorder.audio = false
            sound = false
            denied = true
        }
        if denied && AVCaptureDevice.authorizationStatus(for:.audio) == .authorized { denied = false }
        updateIcon()
    }
    private func updateIcon() {
        let icon = active ? "stop.circle.fill" : (running ? "viewfinder" : "viewfinder.circle")
        item.button?.image = NSImage(systemSymbolName:icon,accessibilityDescription:"HoldShot")
        item.button?.contentTintColor = active ? .systemRed : nil
        item.button?.toolTip = "HoldShot · " + state
    }
    func menuNeedsUpdate(_ menu: NSMenu) {
        refresh()
        menu.removeAllItems()
        func add(_ name:String,_ action:Selector?) {
            let m = NSMenuItem(title:name,action:action,keyEquivalent:"")
            m.target = self
            menu.addItem(m)
        }
        add("HoldShot  ·  " + state,nil)
        if active { add(stopLabel,canStop ? #selector(stopMovie) : nil) }
        if !active && !selecting {
            add(tr("截图…","Capture…"),#selector(selectShot))
            add(tr("开始录屏…","Record…"),canChangeAudio ? #selector(selectMovie) : nil)
        }
        add(tr("打开 HoldShot","Open HoldShot"),#selector(show))
        add(tr("手势与权限…","Settings…"),#selector(showSettings))
        add(english ? "简体中文" : "English",active ? nil : #selector(language))
        add(tr("同时录制系统声音和麦克风","System audio and microphone"), canChangeAudio ? #selector(toggleSound) : nil)
        menu.items.last?.state = sound ? .on : .off
        add(tr("打开截图文件夹","Open screenshots"),#selector(openShots))
        add(tr("打开录屏文件夹","Open recordings"),#selector(openFolder))
        if screen && !active {
            add(paused ? tr("恢复手势","Resume") : tr("暂停手势","Pause"),#selector(toggle))
            if running { add(tr("打开试用网页","Practice"),#selector(practice)) }
        }
        bridge.appendMenu(menu)
        add(tr("检查更新…","Check for updates…"),#selector(checkUpdate))
        menu.addItem(.separator())
        add(tr("退出 HoldShot","Quit HoldShot"),#selector(quit))
    }
    @objc func checkUpdate(){
        let api=URL(string:"https://api.github.com/repos/zhaoyunvip007-wq/HoldShot/releases/latest")!
        let current=Bundle.main.object(forInfoDictionaryKey:"CFBundleShortVersionString") as? String ?? ""
        URLSession.shared.dataTask(with:api){data,_,_ in
            let json=data.flatMap{try? JSONSerialization.jsonObject(with:$0) as? [String:Any]}
            let version=(json?["tag_name"] as? String)?.dropFirst().split(separator:"-").first.map(String.init)
            DispatchQueue.main.async{
                let alert=NSAlert()
                alert.messageText="HoldShot "+current
                alert.informativeText=version.map{current.compare($0,options:.numeric) == .orderedAscending ? "有新版可用 · "+$0 : "当前正式版 · "+$0} ?? "无法连接 GitHub"
                alert.addButton(withTitle:"打开发布页");alert.addButton(withTitle:"关闭")
                if alert.runModal() == .alertFirstButtonReturn{NSWorkspace.shared.open(URL(string:"https://github.com/zhaoyunvip007-wq/HoldShot/releases")!)}
            }
        }.resume()
    }
    @objc func toggle() { paused.toggle() }
    @objc func language() { english.toggle() }
    func hide() { panel = nil; window?.orderOut(nil) }
    @objc func quit() { NSApp.terminate(nil) }
    private func prepareWindow(){
        guard window == nil else{return}
        let content = NSHostingController(rootView:SettingsView(model:self))
        content.sizingOptions = []
        window = NSWindow(contentViewController:content)
        window.styleMask = [.titled,.closable,.miniaturizable,.fullSizeContentView]
        window.delegate = self
        window.backgroundColor = .windowBackgroundColor
        window.title = "HoldShot"
        window.titleVisibility = .hidden
        window.titlebarAppearsTransparent = true
        window.isReleasedWhenClosed = false
        window.isMovableByWindowBackground = true
        window.setContentSize(SettingsView.size)
        window.collectionBehavior = [.moveToActiveSpace,.fullScreenAuxiliary]
        window.center()
    }
    @objc func show() {
        dismissSelectors()
        prepareWindow()
        refresh()
        panel = nil
        NSApp.unhide(nil)
        if window.isMiniaturized { window.deminiaturize(nil) }
        NSApp.activate(ignoringOtherApps:true)
        window.makeKeyAndOrderFront(nil)
    }
    @objc func showSettings() { show(); panel = .settings }
    @objc func practice() {
        if let url = Bundle.main.url(forResource:"Practice",withExtension:"html") {
            if NSWorkspace.shared.open(url) { window?.orderOut(nil) }
        }
    }
    @objc private func reconnectMouse(_ note:Notification) {
        guard item != nil else { return }
        dismissSelectors()
        pointer.stop()
        refresh()
    }
    func revealApplication() {
        NSWorkspace.shared.activateFileViewerSelecting([Bundle.main.bundleURL])
    }
    func checkScreen(then proceed:(() -> Void)? = nil) {
        guard !checkingScreen, !active, !selecting else { return }
        checkingScreen = true
        Task { @MainActor in
            defer { self.checkingScreen = false }
            // Only on an explicit user action. No screenshots are saved by this check.
            let content = try? await SCShareableContent.excludingDesktopWindows(true,onScreenWindowsOnly:true)
            _ = self.screenAccess.refresh(CGPreflightScreenCaptureAccess(),displaysAvailable:content?.displays.isEmpty == false)
            self.refresh()
            if self.screen {
                proceed?()
                return
            }
            self.show()
            self.panel = .settings
            let alert = NSAlert()
            alert.messageText = tr("当前 HoldShot 无法访问屏幕","Screen access is unavailable")
            alert.informativeText = tr("请在「录屏与系统录音」中核对下方这个应用。已开启但仍然失败时，退出同名的其他版本，重新添加当前应用并重新打开。","Check this copy under Screen & System Audio Recording. Quit duplicate copies and re-add this app if needed, then reopen it.") + "\n" + Bundle.main.bundlePath
            alert.addButton(withTitle:tr("系统设置","Settings"))
            alert.addButton(withTitle:tr("定位应用","Show app"))
            alert.addButton(withTitle:tr("取消","Cancel"))
            alert.beginSheetModal(for:self.window) { response in
                if response == .alertFirstButtonReturn {
                    NSWorkspace.shared.open(URL(string:"x-apple.systempreferences:com.apple.preference.security?Privacy_ScreenCapture")!)
                } else if response == .alertSecondButtonReturn { self.revealApplication() }
            }
        }
    }
    func restart() {
        let p = Process()
        p.executableURL = URL(fileURLWithPath:"/usr/bin/open")
        p.arguments = ["-n",Bundle.main.bundlePath,"--args","--settings"]
        do { try p.run(); quit() } catch { NSSound.beep() }
    }
}

@main struct Main {
    static func main() {
        let app = NSApplication.shared
        let delegate = Controller()
        app.setActivationPolicy(.regular)
        let menu = NSMenu()
        let root = menu.addItem(withTitle:"HoldShot",action:nil,keyEquivalent:"")
        let appMenu = NSMenu(title:"HoldShot")
        root.submenu = appMenu
        let settings = appMenu.addItem(withTitle:"HoldShot…",action:#selector(Controller.showSettings),keyEquivalent:",")
        settings.target = delegate
        appMenu.addItem(withTitle:tr("退出 HoldShot","Quit HoldShot"),action:#selector(NSApplication.terminate(_:)),keyEquivalent:"q")
        app.mainMenu = menu
        app.delegate = delegate
        withExtendedLifetime(delegate) { app.run() }
    }
}
