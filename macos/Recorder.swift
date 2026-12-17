import AppKit
import AVFoundation
import ScreenCaptureKit

// State and UI are confined to the main run loop. Delegate callbacks hop to it before accessing state.
final class Recorder: NSObject, SCStreamDelegate, SCRecordingOutputDelegate, @unchecked Sendable {
    enum Phase { case idle, countdown, preparing, capturing, saving, checking }
    private(set) var phase = Phase.idle { didSet { refreshButtons(); changed?() } }
    var active:Bool { phase != .idle }
    var audio = false { didSet { refreshButtons() } }
    var requestAudio:(()->Void)?
    var openSettings:(()->Void)?
    private let audioButton = NSButton()
    private let settingsButton = NSButton()
    private var countdownID = UUID()
    private var region = CGRect.zero
    private var target:WindowTarget?
    private var filter:SCContentFilter?
    private var live:LiveAudio?
    private var audioOrigin:Double = 0
    private var preRoll:Double = 0
    private var clips:[AudioClip] = []
    private var missingAudio = false
    private var pendingAudio:Task<Void,Never>?
    private(set) var switching = false { didSet { refreshButtons(); changed?() } }
    var canChangeAudio:Bool { !switching && (phase == .idle || phase == .countdown || phase == .capturing) }
    @objc private func toggleAudio() { if canChangeAudio { requestAudio?() } }
    @objc private func settings() { openSettings?() }
    private func refreshButtons() {
        audioButton.title = switching ? "…" : audio ? tr("有声","Sound on") : tr("无声","Muted")
        audioButton.toolTip = audio ? tr("关闭系统声音和麦克风","Mute system audio and microphone") : tr("开启系统声音和麦克风","Record system audio and microphone")
        audioButton.image = NSImage(systemSymbolName:audio ? "speaker.wave.2.fill" : "speaker.slash.fill",accessibilityDescription:nil)
        audioButton.imagePosition = .imageLeading
        audioButton.bezelColor = audio ? .systemGreen : .darkGray
        audioButton.isEnabled = canChangeAudio
    }
    func waitForPermission() {
        if phase == .countdown {
            countdownID = UUID()
            label.stringValue = tr("等待麦克风授权","Mic access")
        }
        switching = true
    }
    func applyAudio(_ on:Bool, completion:@escaping (Bool)->Void) {
        if phase == .capturing,let filter {
            switching = true
            let id = token
            let now = LiveAudio.now
            pendingAudio = Task { @MainActor in
                let result:Bool
                if on { result = await self.startSound(filter) }
                else { await self.endSound(now); result = false }
                guard self.token == id else { return }
                self.audio = result
                completion(result)
                self.switching = false
            }
        } else {
            audio = on
            completion(on)
            switching = false
            if phase == .countdown { countdown() }
        }
    }
    @MainActor private func startSound(_ filter:SCContentFilter) async -> Bool {
        let session = LiveAudio(origin:audioOrigin)
        session.interrupted = { [weak self, weak session] in
            guard let self, let session, self.live === session, self.phase == .capturing else { return }
            self.missingAudio = true
            self.warn()
            self.requestAudio?()
        }
        do {
            try await session.start(filter)
            live = session
            return true
        } catch {
            let unused = await session.finish(at:LiveAudio.now)
            for clip in unused { try? FileManager.default.removeItem(at:clip.url) }
            warn()
            return false
        }
    }
    private func warn() {
        if let screen = sourceScreen {
            toast.message(tr("收音失败，请检查系统声音和麦克风","Check system audio and microphone"),on:screen,duration:4)
        }
    }
    @MainActor private func endSound(_ now:Double) async {
        guard let session = live else { return }
        live = nil
        let parts = await session.finish(at:now)
        missingAudio = missingAudio || parts.count < 2
        clips += parts.map { AudioClip(url:$0.url,offset:$0.offset-preRoll,length:$0.length,mic:$0.mic) }
        preRoll = 0
    }
    var audioFailed:(()->Void)?
    var changed:(()->Void)?
    private var token = UUID()
    private var sourceScreen:NSScreen?
    private var stream:SCStream?
    private var output:SCRecordingOutput?
    private(set) var url:URL?
    private var hud:NSPanel?
    private let label = NSTextField(labelWithString:"")
    private let button = NSButton()
    private let toast = Overlays()
    private var timer:Timer?
    private var startTime:TimeInterval = 0
    private var stopPending = false
    var menuTitle:String {
        switch phase {
        case .idle: return ""
        case .countdown: return tr("取消倒计时","Cancel")
        case .preparing: return tr("取消启动","Cancel")
        case .capturing: return tr("停止并保存录屏","Stop and save")
        case .saving, .checking: return tr("正在保存…","Saving…")
        }
    }
    func begin(_ rect:CGRect,on screen:NSScreen,target:WindowTarget? = nil) {
        guard !active && !switching else { return }
        guard rect.width >= 32,rect.height >= 32 else {
            toast.message(tr("录屏范围太小，请框选更大的区域","Select a larger area"),on:screen,duration:2.4); return
        }
        if audio && (AVCaptureDevice.authorizationStatus(for:.audio) != .authorized || AVCaptureDevice.default(for:.audio) == nil) {
            toast.message(tr("麦克风不可用，请在设置中检查权限或关闭录音","Microphone unavailable. Check access or turn audio off."),on:screen,duration:4)
            return
        }
        self.target = target
        region = rect
        sourceScreen = screen
        missingAudio = false
        let id = UUID()
        token = id
        stopPending = false
        phase = .countdown
        let frame = NSRect(x:screen.frame.minX + rect.minX,y:screen.frame.maxY - rect.maxY,width:rect.width,height:rect.height)
        showHUD(on:screen,avoiding:frame)
        countdown()
    }
    private func countdown() {
        guard let screen = sourceScreen else { return }
        let id = token, rect = region, generation = UUID()
        countdownID = generation
        label.stringValue = "●  3 s"
        for i in 1...3 {
            DispatchQueue.main.asyncAfter(deadline:.now()+Double(i)) { [weak self] in
                guard let self, self.token == id, self.countdownID == generation, self.phase == .countdown else { return }
                if i < 3 {
                    self.label.stringValue = "●  \(3-i) s"
                } else {
                    self.phase = .preparing
                    self.label.stringValue = tr("●  正在启动","●  Starting")
                    Task { @MainActor in await self.start(rect,screen,id) }
                }
            }
        }
    }
    private func showHUD(on screen:NSScreen,avoiding r:NSRect) {
        let v = NSView(frame:NSRect(x:0,y:0,width:368,height:48))
        v.wantsLayer = true
        v.layer?.backgroundColor = NSColor(srgbRed:0.15,green:0.09,blue:0.105,alpha:0.97).cgColor
        v.layer?.cornerRadius = 14
        label.frame = NSRect(x:16,y:14,width:120,height:21)
        label.textColor = .white
        label.font = .monospacedDigitSystemFont(ofSize:14,weight:.semibold)
        v.addSubview(label)
        label.lineBreakMode = .byTruncatingTail
        audioButton.frame = NSRect(x:132,y:8,width:102,height:32)
        audioButton.bezelStyle = .rounded
        audioButton.target = self
        audioButton.action = #selector(toggleAudio)
        audioButton.setAccessibilityIdentifier("audio")
        v.addSubview(audioButton)
        settingsButton.frame = NSRect(x:236,y:8,width:36,height:32)
        settingsButton.image = NSImage(systemSymbolName:"gearshape",accessibilityDescription:tr("设置","Settings"))
        settingsButton.title = ""
        settingsButton.imagePosition = .imageOnly
        settingsButton.isBordered = false
        settingsButton.contentTintColor = .white
        settingsButton.toolTip = tr("打开 HoldShot","Open HoldShot")
        settingsButton.target = self
        settingsButton.action = #selector(settings)
        v.addSubview(settingsButton)
        refreshButtons()
        button.bezelStyle = .rounded
        button.bezelColor = .systemRed
        button.frame = NSRect(x:274,y:8,width:84,height:32)
        button.title = tr("取消","Cancel")
        button.isEnabled = true
        button.target = self
        button.action = #selector(stop)
        v.addSubview(button)
        let area = screen.visibleFrame.insetBy(dx:10,dy:10)
        let top = NSRect(x:area.midX-184,y:area.maxY-48,width:368,height:48)
        let candidates = [top, NSRect(x:area.minX,y:top.minY,width:368,height:48), NSRect(x:area.maxX-368,y:top.minY,width:368,height:48),NSRect(x:top.minX,y:area.minY,width:368,height:48)]
        hud = floatingPanel(candidates.first { !$0.intersects(r) } ?? top,v)
        hud?.ignoresMouseEvents = false
        hud?.isMovableByWindowBackground = true
    }
    @MainActor private func start(_ rect:CGRect,_ screen:NSScreen,_ id:UUID) async {
        do {
            let content = try await SCShareableContent.excludingDesktopWindows(false,onScreenWindowsOnly:target == nil)
            guard token == id, phase == .preparing else { return }
            guard let display = content.displays.first(where: { $0.displayID == screen.displayID }),
                  rect.maxX <= CGFloat(display.width), rect.maxY <= CGFloat(display.height) else { throw ShotError.display }
            let ownApps = content.applications.filter { $0.processID == getpid() }
            let entireDisplay = SCContentFilter(display:display,excludingApplications:ownApps,exceptingWindows:[])
            // System audio still uses the display filter. Its stream has no video output.
            self.filter = entireDisplay
            let filter:SCContentFilter
            let config:SCStreamConfiguration
            if let target {
                let global = rect.offsetBy(dx:screen.quartz.minX,dy:screen.quartz.minY)
                let crop = target.localRect(global)
                guard let window = content.windows.first(where:{
                    $0.windowID == target.id && $0.owningApplication?.processID == target.owner
                }), CGRect(origin:.zero,size:window.frame.size).contains(crop) else {
                    reset(tr("原窗口已关闭或变小，请重新框选","Window closed or resized. Select again."))
                    return
                }
                filter = SCContentFilter(desktopIndependentWindow:window)
                config = MovieFile.configuration(crop,scale:screen.backingScaleFactor,audio:false)
                config.ignoreShadowsSingleWindow = true
                config.includeChildWindows = false
                config.showsCursor = false
            } else {
                filter = entireDisplay
                config = MovieFile.configuration(rect,scale:screen.backingScaleFactor,audio:false)
            }
            let file = try MovieFile.newURL()
            let out = SCRecordingOutput(configuration:MovieFile.output(file),delegate:self)
            let stream = SCStream(filter:filter,configuration:config,delegate:self)
            self.stream = stream
            self.output = out
            self.url = file
            try stream.addRecordingOutput(out)
            audioOrigin = LiveAudio.now
            preRoll = 0
            if audio {
                let ok = await startSound(entireDisplay)
                if !ok { audio = false; audioFailed?() }
            }
            if stopPending {
                await endSound(LiveAudio.now)
                reset(tr("已取消录屏","Recording cancelled"))
                return
            }
            if live != nil { preRoll = LiveAudio.now - audioOrigin }
            audioOrigin = LiveAudio.now
            try await stream.startCapture()
            guard token == id, phase == .preparing else { return }
            if stopPending { finishCapture(); return }
            showRunning()
        } catch {
            if token == id { fail(tr("无法开始录屏","Cannot record"),error) }
        }
    }
    private func showRunning() {
        phase = .capturing
        button.title = tr("停止","Stop")
        startTime = ProcessInfo.processInfo.systemUptime
        updateLabel()
        let t = Timer(timeInterval:0.5,repeats:true) { [weak self] _ in self?.updateLabel() }
        timer = t
        RunLoop.main.add(t,forMode:.common)
    }
    private func updateLabel() {
        guard phase == .capturing else { return }
        let t = Int(ProcessInfo.processInfo.systemUptime-startTime)
        label.stringValue = String(format:"🔴  %02d:%02d",t/60,t%60)
    }
    @objc func stop() {
        switch phase {
        case .countdown: reset(tr("已取消录屏","Recording cancelled"))
        case .preparing:
            if stream == nil { reset(tr("已取消录屏","Recording cancelled")) }
            else { stopPending = true; button.isEnabled = false; label.stringValue = tr("正在取消…","Cancelling…") }
        case .capturing: finishCapture()
        default: break
        }
    }
    private func finishCapture() {
        guard let stream else { reset(tr("未能启动录屏","Recording failed")); return }
        timer?.invalidate()
        stopSound()
        phase = .saving
        label.stringValue = tr("正在保存 MP4…","Saving MP4…")
        button.isEnabled = false
        let id = token
        Task { @MainActor in
            do {
                try await stream.stopCapture()
                guard self.token == id && self.phase == .saving else { return }
                DispatchQueue.main.asyncAfter(deadline:.now()+8) {
                    if self.token == id && self.phase == .saving { self.checkFile() }
                }
            } catch {
                if self.token == id && self.phase == .saving { self.fail(tr("停止录屏时出错","Could not stop recording"),error) }
            }
        }
    }
    func recordingOutputDidFinishRecording(_ recordingOutput: SCRecordingOutput) {
        DispatchQueue.main.async {
            guard self.output === recordingOutput else { return }
            self.checkFile()
        }
    }
    private var shutdown:Task<Void,Never>?
    private func stopSound() {
        guard shutdown == nil else { return }
        let now = LiveAudio.now, pending = pendingAudio
        shutdown = Task { @MainActor in
            await pending?.value
            await self.endSound(now)
        }
    }
    private func checkFile() {
        guard phase != .checking, let url else { return }
        timer?.invalidate()
        stopSound()
        phase = .checking
        button.isEnabled = false
        label.stringValue = tr("正在保存…","Saving…")
        let id = token
        Task { @MainActor in
            do {
                await self.shutdown?.value
                if !self.clips.isEmpty { try await MovieFile.attach(self.clips,to:url) }
                try await MovieFile.finish(url,audio:!self.clips.isEmpty)
                let hasMotionSamples = try await MovieFile.hasMultipleFrames(url)
                guard self.token == id else { return }
                if !hasMotionSamples {
                    self.reset(tr("仅录到一帧，已保留文件。请检查画面或改用屏幕区域录制","Single frame saved. Check the video or try Region mode."), file:url)
                    return
                }
                if self.missingAudio {
                    self.reset(tr("已保存，部分声音缺失，请检查音频设备","Saved with missing audio. Check devices."),file:url)
                    return
                }
                guard self.token == id else { return }
                self.reset(tr("✓  已保存","✓  Saved") + "  ·  " + url.lastPathComponent,file:url)
            } catch MovieFile.FileProblem.audio {
                self.reset(tr("视频已保存，但没有检测到音轨，请检查声音权限","Video saved without audio. Check permissions."),file:url)
            } catch {
                self.reset(tr("视频检查未通过，请打开录屏文件夹检查原文件","Check the original video in Movies / HoldShot"),file:url)
            }
        }
    }
    func recordingOutput(_ recordingOutput:SCRecordingOutput,didFailWithError error:Error) {
        DispatchQueue.main.async {
            if self.output === recordingOutput { self.fail(tr("写入录屏失败","Could not write recording"),error) }
        }
    }
    func stream(_ stream:SCStream,didStopWithError error:Error) {
        DispatchQueue.main.async {
            guard self.stream === stream,self.phase != .checking else { return }
            if self.phase == .capturing || self.phase == .saving {
                self.stopSound()
                self.phase = .saving
                self.button.isEnabled = false
                self.label.stringValue = tr("录制中断，正在检查文件…","Interrupted. Checking file…")
                DispatchQueue.main.asyncAfter(deadline:.now()+2) {
                    if self.stream === stream && self.phase == .saving { self.checkFile() }
                }
            } else { self.fail(tr("录制中断","Recording interrupted"),error) }
        }
    }
    private func fail(_ title:String,_ error:Error) {
        stream?.stopCapture(completionHandler:{ _ in })
        phase = .checking
        stopSound()
        let id = token
        Task { @MainActor in
            await self.shutdown?.value
            guard self.token == id else { return }
            self.reset(title + "  ·  " + String(error.localizedDescription.prefix(50)))
        }
    }
    private func reset(_ message:String,file:URL? = nil) {
        token = UUID()
        for clip in clips { try? FileManager.default.removeItem(at:clip.url) }
        clips = []
        pendingAudio = nil
        shutdown = nil
        switching = false
        filter = nil
        target = nil
        timer?.invalidate()
        timer = nil
        hud?.orderOut(nil)
        hud = nil
        if let screen = sourceScreen { toast.message(message,on:screen,duration:file == nil ? 3.6 : 5.6,file:file) }
        stream = nil
        output = nil
        url = nil
        sourceScreen = nil
        phase = .idle
    }
}
