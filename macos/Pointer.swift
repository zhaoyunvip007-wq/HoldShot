import AppKit

final class Pointer {
    var recorder: Recorder!
    var delay = 0.4
    var browsersOnly = true
    private var mouseObserver:Any?
    private var gesture = HoldGesture()
    private var releaseGuard:Timer?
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
        if releaseGuard == nil {
            // A change of active desktop can hide mouse-up from a global monitor.
            var missed = 0
            releaseGuard = Timer.scheduledTimer(withTimeInterval:0.2,repeats:true) { [weak self] t in
                guard let self else { t.invalidate(); return }
                missed = (NSEvent.pressedMouseButtons & 1) == 0 ? missed + 1 : 0
                if missed >= 2 { self.reset() }
            }
        }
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
                NSHapticFeedbackManager.defaultPerformer.perform(.alignment,performanceTime:.now)
                self.overlay.draw(self.gesture,on:screen,frozen:image)
            } else {
                self.overlay.message(tr("无法定格画面，请检查录屏权限","Cannot freeze screen. Check screen access."),on:screen)
            }
        }
    }
    private let overlay = Overlays()
    var running:Bool { mouseObserver != nil }

    // Global AppKit monitors see mouse events delivered to other apps.
    // They cannot swallow clicks, and we do not request keyboard events.
    func start() {
        guard mouseObserver == nil else { return }
        mouseObserver = NSEvent.addGlobalMonitorForEvents(matching:[.leftMouseDown,.leftMouseDragged,.leftMouseUp]) { [weak self] event in
            self?.receive(event)
        }
    }
    func stop() {
        if let token = mouseObserver { NSEvent.removeMonitor(token) }
        mouseObserver = nil
        reset()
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
        releaseGuard?.invalidate()
        releaseGuard = nil
        monitor = nil
        overlay.hide()
    }
    private func scheduleGuide() {
        func schedule(_ seconds: Double) -> DispatchWorkItem {
            let w = DispatchWorkItem { [weak self] in
                guard let self, let screen = self.monitor, !self.gesture.locked else { return }
                guard (NSEvent.pressedMouseButtons & 1) != 0 else { self.reset(); return }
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
    private func receive(_ event:NSEvent) {
        guard running else { return }
        let location = NSEvent.mouseLocation
        let point = event.cgEvent?.location ?? CGPoint(x:location.x,y:(NSScreen.screens.first?.frame.maxY ?? 0)-location.y)
        if event.type == .leftMouseDown {
            reset()
            guard !busy, !recorder.active,
                  event.modifierFlags.intersection([.command,.control,.option,.shift]).isEmpty,
                  event.clickCount == 1,
                  let app = NSWorkspace.shared.frontmostApplication, app.processIdentifier != getpid(),
                  let bundle = app.bundleIdentifier,
                  !["com.apple.systempreferences","com.apple.SecurityAgent","com.apple.loginwindow"].contains(bundle),
                  !browsersOnly || browser(bundle),
                  let screen = NSScreen.screens.first(where:{ $0.quartz.contains(point) }),
                  screen.inWorkArea(point) else { return }
            monitor = screen
            _ = gesture.begin(at:point,in:screen.quartz,now:DispatchTime.now().uptimeNanoseconds,delay:delay)
            scheduleGuide()
            return
        }
        guard let screen = monitor else { return }
        let action = gesture.move(to:point,now:DispatchTime.now().uptimeNanoseconds,releasing:event.type == .leftMouseUp)
        switch action {
        case .pass, .withhold: break
        case .replay: reset()
        case .show, .update: drawGuide(on:screen)
        case .cancel: reset()
        case .record(let rect):
            let source = lockWindow ? target : nil
            let selected = source.map { rect.intersection($0.frame) } ?? rect
            let region = selected.offsetBy(dx:-gesture.limit.minX,dy:-gesture.limit.minY)
            reset()
            guard !lockWindow || source != nil else {
                overlay.message(tr("未找到窗口，请在窗口内开始或切换到屏幕区域","Start inside a window or select Screen mode"),on:screen)
                return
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
    }
    private func copyImage(_ region:CGRect,_ screen:NSScreen,_ frame:Task<CGImage,Error>) {
        busy = true
        let size = screen.quartz.size
        Task { @MainActor in
            defer { self.busy = false }
            do {
                let image = try await frame.value
                let pixels=region.applying(CGAffineTransform(scaleX:CGFloat(image.width)/size.width,y:CGFloat(image.height)/size.height)).integral
                guard let crop=image.cropping(to:pixels) else{throw ShotError.encode}
                finishImage(crop,screen)
            } catch {
                self.overlay.message(tr("截图失败，请检查录屏权限并重新打开 HoldShot","Check screen access and reopen HoldShot"),on:screen,duration:3.5)
            }
        }
    }
    func finishShot(_ data:Data,_ screen:NSScreen) {
        guard let image=NSBitmapImageRep(data:data)?.cgImage else{return}
        finishImage(image,screen)
    }
    private func finishImage(_ crop:CGImage,_ screen:NSScreen) {
        let copied=ImagePromise.publish(crop)
        let promise=copied ? (ImagePromise.latest ?? ImagePromise(crop)) : ImagePromise(crop)
        let auto=bridge.automatic && bridge.ready
        let sent=auto && bridge.sendPixels(crop)
        Task { @MainActor in
            guard let data=await promise.png.value,let url=try? await Task.detached(operation:{try ShotFile.save(data)}).value else{
                self.overlay.message("PNG 保存失败",on:screen);return
            }
            ShotCard.show(crop,url,on:screen,sent ? "已提交至 Wire":copied ? "已复制 · 拖动缩略图":"已保存 · 复制失败")
        }
    }
}
