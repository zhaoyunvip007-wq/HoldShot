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
                    self.overlay.draw(self.gesture,on:screen)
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
        case .show, .update: overlay.draw(gesture,on:screen)
        case .cancel: reset()
        case .record(let rect):
            let region = rect.offsetBy(dx:-gesture.limit.minX,dy:-gesture.limit.minY)
            reset()
            recorder.begin(region,on:screen)
        case .capture(let rect):
            let region = rect.offsetBy(dx:-gesture.limit.minX,dy:-gesture.limit.minY)
            reset()
            copyImage(region,screen)
        }
        return false
    }
    private func copyImage(_ region:CGRect,_ screen:NSScreen) {
        busy = true
        let id = screen.displayID, scale = screen.backingScaleFactor
        Task { @MainActor in
            defer { self.busy = false }
            do {
                let data = try await screenshot(region,id:id,scale:scale)
                let pb = NSPasteboard.general
                pb.clearContents()
                guard pb.setData(data,forType:.png) else { throw ShotError.encode }
                self.overlay.message(tr("✓  已复制","✓  Copied"),on:screen)
            } catch {
                self.overlay.message(tr("截图失败，请检查录屏权限并重新打开 HoldShot","Check screen access and reopen HoldShot"),on:screen,duration:3.5)
            }
        }
    }
}
