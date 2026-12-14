import AppKit

private func handlePointer(_ proxy:CGEventTapProxy, _ type:CGEventType, _ event:CGEvent, _ context:UnsafeMutableRawPointer?) -> Unmanaged<CGEvent>? {
    guard let context else { return .passUnretained(event) }
    let pointer = Unmanaged<Pointer>.fromOpaque(context).takeUnretainedValue()
    return pointer.receive(proxy,type,event) ? .passUnretained(event) : nil
}

final class Pointer {
    var recorder: Recorder!
    var delay = 0.4
    var browsersOnly = true
    private var tap: CFMachPort?
    private var source: CFRunLoopSource?
    private var gesture = HoldGesture()
    private var held: CGEvent?
    private var monitor: NSScreen?
    private var timer: DispatchWorkItem?
    private var movieTimer: DispatchWorkItem?
    private var busy = false
    var lockWindow = true
    private var target:WindowTarget?
    private var targetResolved = false
    private var snapshot:Task<CGImage,Error>?
    private var frozen:CGImage?
    private var generation = UUID()

    // No reading the screen for ordinary presses. The first green crosshair
    // appears only after its backing frame has been captured.
    private func drawGuide(on screen:NSScreen) {
        if lockWindow && !targetResolved {
            targetResolved = true
            target = WindowTarget.at(gesture.start)
        }
        if gesture.movie {
            snapshot?.cancel()
            snapshot = nil
            frozen = nil
            overlay.draw(gesture,on:screen,windowFrame:target?.frame)
            return
        }
        if let frozen { overlay.draw(gesture,on:screen,frozen:frozen); return }
        guard snapshot == nil else { return }
        let size = screen.quartz.size, id = screen.displayID, scale = screen.backingScaleFactor
        let ticket = generation
        let frame = Task { try await freezeDisplay(size,id:id,scale:scale) }
        snapshot = frame
        Task { @MainActor [weak self] in
            let result = await frame.result
            guard let self, self.generation == ticket, !self.gesture.movie else { return }
            if case .success(let image) = result {
                self.frozen = image
                self.overlay.draw(self.gesture,on:screen,frozen:image)
            } else {
                self.overlay.message(tr("无法定格画面，请检查录屏权限","Cannot freeze screen. Check screen access."),on:screen)
            }
        }
    }
    private let overlay = Overlays()
    var running:Bool { if let tap { return CGEvent.tapIsEnabled(tap:tap) }; return false }

    func start() {
        if running { return }
        stop()
        let types:[CGEventType] = [.leftMouseDown,.leftMouseDragged,.leftMouseUp]
        let mask = types.reduce(CGEventMask(0)) { $0 | (CGEventMask(1) << $1.rawValue) }
        guard let port = CGEvent.tapCreate(tap:.cgSessionEventTap,place:.tailAppendEventTap,options:.defaultTap,
                  eventsOfInterest:mask,callback:handlePointer,userInfo:Unmanaged.passUnretained(self).toOpaque()) else { return }
        tap = port
        source = CFMachPortCreateRunLoopSource(kCFAllocatorDefault,port,0)
        CFRunLoopAddSource(CFRunLoopGetMain(),source,.commonModes)
        CGEvent.tapEnable(tap:port,enable:true)
    }
    func stop() {
        reset()
        if let tap { CGEvent.tapEnable(tap:tap,enable:false); CFMachPortInvalidate(tap) }
        if let source { CFRunLoopRemoveSource(CFRunLoopGetMain(),source,.commonModes) }
        tap = nil
        source = nil
    }
    private func reset() {
        target = nil
        targetResolved = false
        generation = UUID()
        snapshot?.cancel()
        snapshot = nil
        frozen = nil
        gesture = HoldGesture()
        timer?.cancel()
        timer = nil
        movieTimer?.cancel()
        movieTimer = nil
        held = nil
        monitor = nil
        overlay.hide()
    }
    private func scheduleGuide() {
        func schedule(_ seconds: Double) -> DispatchWorkItem {
            let w = DispatchWorkItem { [weak self] in
                guard let self, let screen = self.monitor, !self.gesture.locked else { return }
                guard CGEventSource.buttonState(.hidSystemState,button:.left) || CGEventSource.buttonState(.combinedSessionState,button:.left) else { self.reset(); return }
                if self.gesture.tick(DispatchTime.now().uptimeNanoseconds) == .show {
                    self.drawGuide(on:screen)
                }
            }
            DispatchQueue.main.asyncAfter(deadline:.now()+seconds,execute:w)
            return w
        }
        timer = schedule(delay)
        movieTimer = schedule(HoldGesture.movieDelay)
    }
    func receive(_ proxy:CGEventTapProxy,_ type:CGEventType,_ event:CGEvent) -> Bool {
        if type == .tapDisabledByTimeout || type == .tapDisabledByUserInput {
            reset()
            if let tap { CGEvent.tapEnable(tap:tap,enable:true) }
            return true
        }
        if type == .leftMouseDown {
            reset()
            guard !busy, !recorder.active,
                  !NSApp.windows.contains(where:{ $0.isVisible && $0.level == .screenSaver && !$0.ignoresMouseEvents && $0.frame.contains(NSEvent.mouseLocation) }),
                  event.flags.intersection([.maskCommand,.maskControl,.maskAlternate,.maskShift]).isEmpty,
                  event.getIntegerValueField(.mouseEventClickState) == 1,
                  let app = NSWorkspace.shared.frontmostApplication, app.processIdentifier != getpid(),
                  let bundle = app.bundleIdentifier,
                  !["com.apple.systempreferences","com.apple.SecurityAgent","com.apple.loginwindow"].contains(bundle),
                  !browsersOnly || browser(bundle),
                  let screen = NSScreen.screens.first(where: { $0.quartz.contains(event.location) }),
                  screen.inWorkArea(event.location),
                  let down = event.copy() else { return true }
            monitor = screen
            held = down
            _ = gesture.begin(at:event.location,in:screen.quartz,now:DispatchTime.now().uptimeNanoseconds,delay:delay)
            scheduleGuide()
            return false
        }
        guard let screen = monitor, let down = held else { return true }
        let action = gesture.move(to:event.location,now:DispatchTime.now().uptimeNanoseconds,releasing:type == .leftMouseUp)
        switch action {
        case .pass: return true
        case .withhold: break
        case .replay:
            // Reinsert the original press immediately before this drag or release.
            down.tapPostEvent(proxy)
            reset()
            return true
        case .show, .update: drawGuide(on:screen)
        case .cancel: reset()
        case .record(let rect):
            let source = lockWindow ? target : nil
            let selected = source.map { rect.intersection($0.frame) } ?? rect
            let region = selected.offsetBy(dx:-gesture.limit.minX,dy:-gesture.limit.minY)
            reset()
            guard !lockWindow || source != nil else {
                overlay.message(tr("未找到窗口，请在窗口内开始或切换到屏幕区域","Start inside a window or select Screen mode"),on:screen)
                return false
            }
            recorder.begin(region,on:screen,target:source)
        case .capture(let rect):
            let region = rect.offsetBy(dx:-gesture.limit.minX,dy:-gesture.limit.minY)
            // Transfer ownership to the copy operation. Never recapture the
            // desktop on mouse-up, even when the original frame is still in flight.
            let frame = snapshot
            snapshot = nil
            reset()
            if let frame { copyImage(region,screen,frame) }
            else { overlay.message(tr("等绿色十字出现后再拖动","Wait for the green crosshair"),on:screen) }
        }
        return false
    }
    private func copyImage(_ region:CGRect,_ screen:NSScreen,_ frame:Task<CGImage,Error>) {
        busy = true
        let size = screen.quartz.size
        Task { @MainActor in
            defer { self.busy = false }
            do {
                let image = try await frame.value
                let data = try await Task.detached(priority:.userInitiated) {
                    try cropPNG(image,size:size,region:region)
                }.value
                self.finishShot(data,screen)
            } catch {
                self.overlay.message(tr("截图失败，请检查录屏权限并重新打开 HoldShot","Check screen access and reopen HoldShot"),on:screen,duration:3.5)
            }
        }
    }
    func finishShot(_ data:Data,_ screen:NSScreen) {
        let pb = NSPasteboard.general
        pb.clearContents()
        let copied = pb.setData(data,forType:.png)
        do {
            let url = try ShotFile.save(data)
            let title = copied ? tr("已复制并保存","Copied & saved") : tr("已保存，复制失败","Saved, copy failed")
            self.overlay.message(title + "  ·  " + url.lastPathComponent,on:screen,duration:3.5,file:url)
        } catch {
            self.overlay.message(copied ? tr("已复制，图片保存失败","Copied, but could not save PNG") : tr("图片复制和保存失败","Could not copy or save PNG"),on:screen,duration:4)
        }
    }
}
