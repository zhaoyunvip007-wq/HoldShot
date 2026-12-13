import AppKit
@main struct HUDTests {
    @MainActor static func main() {
        _ = NSApplication.shared
        NSApp.setActivationPolicy(.accessory)
        let rec = Recorder()
        let rect = CGRect(x:100,y:120,width:400,height:220)
        let screen = NSScreen.main!
        rec.begin(rect,on:screen)
        precondition(rec.phase == .countdown)
        let bar = NSApp.windows.first(where: { $0.isVisible && $0.frame.width == 368 })!
        let btn = bar.contentView!.subviews.compactMap { $0 as? NSButton }.first!
        precondition(btn.title == tr("取消","Cancel") && !bar.ignoresMouseEvents)
        btn.performClick(nil)
        precondition(rec.phase == .idle && !bar.isVisible)
        print("Countdown and cancel button passed")
    }
}
