import AppKit
@main struct HUDTests {
    @MainActor static func main() {
        _ = NSApplication.shared
        NSApp.setActivationPolicy(.accessory)
        let rec = Recorder()
        var opened = false
        rec.openSettings = { opened = true }
        rec.requestAudio = { rec.applyAudio(!rec.audio) { _ in } }
        let rect = CGRect(x:100,y:120,width:400,height:220)
        let screen = NSScreen.main!
        var selected: CGRect?
        let picker = RecordingPanel(display:screen,lockWindow:false) { area, target in
            precondition(target == nil)
            selected = area
        }
        picker.select(.leftMouseDown,at:NSPoint(x:500,y:screen.frame.height-340))
        picker.select(.leftMouseDragged,at:NSPoint(x:300,y:screen.frame.height-220))
        picker.select(.leftMouseUp,at:NSPoint(x:100,y:screen.frame.height-120))
        precondition(selected == rect)
        picker.select(.leftMouseDown,at:NSPoint(x:200,y:200))
        picker.select(.leftMouseUp,at:NSPoint(x:200,y:200))
        precondition(selected == nil)
        print("Manual recording selection and cancellation passed")
        rec.begin(rect,on:screen)
        precondition(rec.phase == .countdown)
        let bar = NSApp.windows.first(where: { $0.isVisible && $0.frame.width == 368 })!
        let buttons = bar.contentView!.subviews.compactMap { $0 as? NSButton }
        let audio = buttons.first { $0.title == tr("无声","Muted") }!
        let cancel = buttons.first { $0.title == tr("取消","Cancel") }!
        let settings = buttons.first { $0.title.isEmpty }!
        precondition(!bar.ignoresMouseEvents)
        audio.performClick(nil)
        precondition(rec.audio && audio.title == tr("有声","Sound on"))
        audio.performClick(nil)
        precondition(!rec.audio)
        settings.performClick(nil)
        precondition(opened)
        rec.waitForPermission()
        RunLoop.current.run(until:Date().addingTimeInterval(3.3))
        precondition(rec.phase == .countdown && !audio.isEnabled)
        rec.applyAudio(false) { _ in }
        cancel.performClick(nil)
        precondition(rec.phase == .idle && !bar.isVisible)
        print("HUD audio toggles, settings, permission pause and cancel passed")
    }
}
