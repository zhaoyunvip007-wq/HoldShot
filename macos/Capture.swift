import AppKit
import ScreenCaptureKit

extension NSScreen {
    var displayID: CGDirectDisplayID {
        (deviceDescription[NSDeviceDescriptionKey("NSScreenNumber")] as! NSNumber).uint32Value
    }
    var quartz: CGRect { CGDisplayBounds(displayID) }
    func inWorkArea(_ p: CGPoint) -> Bool {
        let x = frame.minX + p.x - quartz.minX
        let y = frame.maxY - (p.y - quartz.minY)
        return visibleFrame.contains(CGPoint(x:x,y:y))
    }
}

final class GuideView: NSView {
    var gesture = HoldGesture()
    var scale: CGFloat = 1
    override var isFlipped: Bool { true }
    override func draw(_ dirtyRect: NSRect) {
        let g = gesture
        let p = CGPoint(x:g.position.x-g.limit.minX,y:g.position.y-g.limit.minY)
        let r = g.selection.offsetBy(dx:-g.limit.minX,dy:-g.limit.minY)
        let valid = !r.isNull && r.width >= 6 && r.height >= 6
        let shade = NSBezierPath(rect: bounds)
        if valid { shade.appendRectSafe(r) }
        shade.windingRule = .evenOdd
        NSColor.black.withAlphaComponent(0.20).setFill()
        shade.fill()
        let accent = g.movie ? NSColor(srgbRed:1,green:0.24,blue:0.24,alpha:1) : NSColor(srgbRed:0.13,green:0.94,blue:0.79,alpha:1)
        if valid {
            NSColor.white.setStroke()
            let border = NSBezierPath(rect:r.insetBy(dx:-1,dy:-1))
            border.lineWidth = 2
            border.stroke()
            accent.setStroke()
            NSBezierPath(rect:r).stroke()
        }
        let cross = NSBezierPath()
        cross.move(to: CGPoint(x:p.x-14,y:p.y))
        cross.line(to: CGPoint(x:p.x+14,y:p.y))
        cross.move(to: CGPoint(x:p.x,y:p.y-14))
        cross.line(to: CGPoint(x:p.x,y:p.y+14))
        NSColor.black.setStroke()
        cross.lineWidth = 3
        cross.stroke()
        accent.setStroke()
        cross.lineWidth = 1.5
        cross.stroke()
        let hint = g.movie ? tr("录屏","Record") : (g.locked ? tr("截图","Screenshot") : tr("截图  ·  继续按住录屏","Screenshot  ·  Hold for video"))
        let end = g.movie ? tr("录屏","Record") : tr("截图","Screenshot")
        let label = valid ? "\(Int(r.width*scale)) × \(Int(r.height*scale))  ·  \(end)" : hint
        let attr: [NSAttributedString.Key:Any] = [.font:NSFont.systemFont(ofSize:13,weight:.medium), .foregroundColor:NSColor.white]
        let size = label.size(withAttributes:attr)
        let x = p.x + size.width + 46 > bounds.width ? max(4,p.x-size.width-40) : p.x+18
        let y = p.y + 56 > bounds.height ? p.y-48 : p.y+18
        (g.movie ? NSColor(srgbRed:0.77,green:0.12,blue:0.15,alpha:0.97) : NSColor.black.withAlphaComponent(0.85)).setFill()
        NSBezierPath(roundedRect:CGRect(x:x,y:y,width:size.width+22,height:size.height+12),xRadius:8,yRadius:8).fill()
        label.draw(at:CGPoint(x:x+11,y:y+6),withAttributes:attr)
    }
}
extension NSBezierPath {
    func appendRectSafe(_ r: CGRect) { append(NSBezierPath(rect:r)) }
}

func floatingPanel(_ frame: CGRect, _ view: NSView) -> NSPanel {
    let panel = NSPanel(contentRect:frame,styleMask:[.borderless,.nonactivatingPanel],backing:.buffered,defer:false)
    panel.isOpaque = false
    panel.backgroundColor = .clear
    panel.hasShadow = false
    panel.ignoresMouseEvents = true
    panel.hidesOnDeactivate = false
    panel.level = .screenSaver
    panel.collectionBehavior = [.canJoinAllSpaces,.fullScreenAuxiliary,.stationary,.ignoresCycle]
    panel.contentView = view
    panel.setFrame(frame,display:false)
    panel.orderFrontRegardless()
    return panel
}

final class Overlays {
    private var guide: NSPanel?
    private var toast: NSPanel?
    func draw(_ gesture: HoldGesture, on screen: NSScreen) {
        if let v = guide?.contentView as? GuideView {
            v.gesture = gesture
            v.needsDisplay = true
        } else {
            toast?.orderOut(nil)
            let v = GuideView(frame:NSRect(origin:.zero,size:screen.frame.size))
            v.gesture = gesture
            v.scale = screen.backingScaleFactor
            guide = floatingPanel(screen.frame,v)
        }
    }
    func hide() { guide?.orderOut(nil); guide = nil }
    func message(_ s:String, on screen:NSScreen, duration:Double = 1.1) {
        toast?.orderOut(nil)
        let label = NSTextField(labelWithString:s)
        label.textColor = .white
        label.font = .systemFont(ofSize:14,weight:.medium)
        label.sizeToFit()
        label.setFrameOrigin(CGPoint(x:18,y:10))
        let f = NSRect(origin:.zero,size:CGSize(width:label.frame.width+36,height:label.frame.height+20))
        let v = NSView(frame:f)
        v.wantsLayer = true
        v.layer?.backgroundColor = NSColor.black.withAlphaComponent(0.85).cgColor
        v.layer?.cornerRadius = 12
        v.addSubview(label)
        toast = floatingPanel(f.offsetBy(dx:screen.frame.midX-f.width/2,dy:screen.visibleFrame.maxY-82),v)
        DispatchQueue.main.asyncAfter(deadline:.now()+duration) { [weak panel = toast] in panel?.orderOut(nil) }
    }
}

enum ShotError: Error { case display, encode }
func screenshot(_ r:CGRect, id: CGDirectDisplayID, scale:CGFloat) async throws -> Data {
    let content = try await SCShareableContent.excludingDesktopWindows(false,onScreenWindowsOnly:true)
    guard let display = content.displays.first(where: { $0.displayID == id }) else { throw ShotError.display }
    let ours = content.applications.filter { $0.processID == getpid() }
    let filter = SCContentFilter(display:display,excludingApplications:ours,exceptingWindows:[])
    let config = SCStreamConfiguration()
    config.sourceRect = r
    config.showsCursor = false
    config.capturesAudio = false
    config.width = Int(r.width*scale)
    config.height = Int(r.height*scale)
    let image = try await SCScreenshotManager.captureImage(contentFilter:filter,configuration:config)
    let rep = NSBitmapImageRep(cgImage:image)
    rep.size = r.size
    guard let data = rep.representation(using:.png,properties:[:]) else { throw ShotError.encode }
    return data
}
