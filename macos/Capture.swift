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
    var frozen:CGImage?
    var windowFrame:CGRect?
    override var isFlipped: Bool { true }
    override func draw(_ dirtyRect: NSRect) {
        if let frozen {
            let image = NSImage(cgImage:frozen,size:bounds.size)
            image.draw(in:bounds,from:.zero,operation:.copy,fraction:1,respectFlipped:true,hints:nil)
        }
        let g = gesture
        let p = CGPoint(x:g.position.x-g.limit.minX,y:g.position.y-g.limit.minY)
        let crop = g.movie ? (windowFrame.map { $0.intersection(g.selection) } ?? g.selection) : g.selection
        let r = crop.offsetBy(dx:-g.limit.minX,dy:-g.limit.minY)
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
        let videoLabel = windowFrame == nil ? tr("录屏","Record") : tr("窗口录屏","Window")
        let hint = g.movie ? videoLabel : (g.locked ? tr("截图","Screenshot") : tr("截图  ·  继续按住录屏","Screenshot  ·  Hold for video"))
        let end = g.movie ? videoLabel : tr("截图","Screenshot")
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

private enum RelayLink {
    static var folder:URL {FileManager.default.homeDirectoryForCurrentUser.appendingPathComponent("Library/Application Support/MWRelayLink")}
    static var ready:Bool {
        guard let stamp=try? folder.appendingPathComponent("live").resourceValues(forKeys:[.contentModificationDateKey]).contentModificationDate else{return false}
        return abs(stamp.timeIntervalSinceNow)<10
    }
    static func send(_ url:URL)->Bool {
        guard ready else{return false}
        do{try Data(url.lastPathComponent.utf8).write(to:folder.appendingPathComponent(UUID().uuidString+".send"),options:.atomic);return true}
        catch{return false}
    }
}
private final class RevealButton: NSButton {
    override func acceptsFirstMouse(for event:NSEvent?) -> Bool { true }
    var destination:URL?
    @objc func relay() {
        guard let destination else{return}
        title=RelayLink.send(destination) ? tr("已提交","Queued") : tr("未连接","Offline")
        isEnabled=false
    }
    @objc func reveal() {
        guard let destination else { return }
        window?.orderOut(nil)
        NSWorkspace.shared.activateFileViewerSelecting([destination])
    }
}

final class Overlays {
    private var guide: NSPanel?
    private var toast: NSPanel?
    func draw(_ gesture: HoldGesture, on screen: NSScreen, frozen:CGImage? = nil, windowFrame:CGRect? = nil) {
        if let v = guide?.contentView as? GuideView {
            v.windowFrame = windowFrame
            v.frozen = frozen
            v.gesture = gesture
            v.needsDisplay = true
        } else {
            toast?.orderOut(nil)
            let v = GuideView(frame:NSRect(origin:.zero,size:screen.frame.size))
            v.windowFrame = windowFrame
            v.frozen = frozen
            v.gesture = gesture
            v.scale = screen.backingScaleFactor
            guide = floatingPanel(screen.frame,v)
        }
    }
    func hide() { guide?.orderOut(nil); guide = nil }
    func message(_ s:String, on screen:NSScreen, duration:Double = 3.1, file:URL? = nil) {
        toast?.orderOut(nil)
        var offer=file != nil && RelayLink.ready
        var title=s
        if offer,let file,file.pathExtension=="png", FileManager.default.fileExists(atPath:RelayLink.folder.appendingPathComponent("auto").path),RelayLink.send(file){
            offer=false;title=tr("截图已交给 MW Relay","Screenshot queued")
        }
        let extra:CGFloat=offer ? 146 : 0
        let label = NSTextField(labelWithString:title + (file == nil ? "" : tr("    在访达中显示  ›","    Show in Finder  ›")))
        label.textColor = .white
        label.font = .systemFont(ofSize:14,weight:.medium)
        label.sizeToFit()
        label.setFrameOrigin(CGPoint(x:18,y:10))
        let f = NSRect(origin:.zero,size:CGSize(width:label.frame.width+36+extra,height:label.frame.height+20))
        let v = NSView(frame:f)
        v.wantsLayer = true
        v.layer?.backgroundColor = NSColor.black.withAlphaComponent(0.85).cgColor
        v.layer?.cornerRadius = 12
        v.addSubview(label)
        toast = floatingPanel(f.offsetBy(dx:screen.frame.midX-f.width/2,dy:screen.visibleFrame.maxY-82),v)
        if let file {
            var bounds=v.bounds;bounds.size.width-=extra
            let button = RevealButton(frame:bounds)
            button.title = ""
            button.isBordered = false
            button.isTransparent = true
            button.destination = file
            button.setAccessibilityLabel(label.stringValue)
            button.toolTip = file.path
            button.target = button
            button.action = #selector(RevealButton.reveal)
            v.addSubview(button)
            if offer {
                let send=RevealButton(frame:NSRect(x:bounds.maxX,y:3,width:extra-6,height:f.height-6))
                send.destination=file;send.title=tr("发送到 Windows","Send to Windows")
                send.bezelStyle = .rounded;send.target=send;send.action = #selector(RevealButton.relay)
                v.addSubview(send)
            }
            toast?.ignoresMouseEvents = false
        }
        DispatchQueue.main.asyncAfter(deadline:.now()+duration) { [weak panel = toast] in panel?.orderOut(nil) }
    }
}

enum ShotError: Error { case display, encode }
func freezeDisplay(_ size:CGSize, id: CGDirectDisplayID, scale:CGFloat) async throws -> CGImage {
    let content = try await SCShareableContent.excludingDesktopWindows(false,onScreenWindowsOnly:true)
    guard let display = content.displays.first(where: { $0.displayID == id }) else { throw ShotError.display }
    let ours = content.applications.filter { $0.processID == getpid() }
    let filter = SCContentFilter(display:display,excludingApplications:ours,exceptingWindows:[])
    let config = SCStreamConfiguration()
    config.sourceRect = CGRect(origin:.zero,size:size)
    config.showsCursor = false
    config.capturesAudio = false
    config.width = Int(size.width*scale)
    config.height = Int(size.height*scale)
    try Task.checkCancellation()
    return try await SCScreenshotManager.captureImage(contentFilter:filter,configuration:config)
}

// Both the guide and saved PNG use the same immutable frame. Quartz and
// CGImage cropping start in the upper left, even on a secondary display.
func cropPNG(_ frame:CGImage, size:CGSize, region r:CGRect) throws -> Data {
    guard !r.isEmpty, CGRect(origin:.zero,size:size).contains(r) else { throw ShotError.display }
    let pixels = r.applying(CGAffineTransform(scaleX:CGFloat(frame.width)/size.width,y:CGFloat(frame.height)/size.height)).integral
    guard let image = frame.cropping(to:pixels) else { throw ShotError.encode }
    let rep = NSBitmapImageRep(cgImage:image)
    rep.size = r.size
    guard let data = rep.representation(using:.png,properties:[:]) else { throw ShotError.encode }
    return data
}

enum ShotFile {
    static var folder:URL {
        FileManager.default.urls(for:.picturesDirectory,in:.userDomainMask)[0].appendingPathComponent("HoldShot",isDirectory:true)
    }
    static func save(_ data:Data,in directory:URL = folder,at date:Date = Date()) throws -> URL {
        try FileManager.default.createDirectory(at:directory,withIntermediateDirectories:true)
        let fmt = DateFormatter()
        fmt.locale = Locale(identifier:"en_US_POSIX")
        fmt.dateFormat = "yyyy-MM-dd HH.mm.ss"
        let base = "HoldShot " + fmt.string(from:date)
        var count = 1
        while true {
            let suffix = count == 1 ? "" : " (\(count))"
            let url = directory.appendingPathComponent(base + suffix + ".png")
            do {
                try data.write(to:url,options:.withoutOverwriting)
                return url
            } catch CocoaError.fileWriteFileExists { count += 1 }
        }
    }
}

// Capture the window identity and frame once, before showing any guide.
// WindowServer lists windows front-to-back. Never choose a new window at
// countdown completion or silently substitute display capture.
struct WindowTarget {
    let id:CGWindowID
    let owner:pid_t
    let frame:CGRect

    static func at(_ point:CGPoint) -> Self? {
        let options:CGWindowListOption = [.optionOnScreenOnly,.excludeDesktopElements]
        guard let entries = CGWindowListCopyWindowInfo(options,kCGNullWindowID) as? [[String:Any]] else { return nil }
        for entry in entries {
            guard let pid = entry[kCGWindowOwnerPID as String] as? pid_t, pid != getpid(),
                  let id = entry[kCGWindowNumber as String] as? CGWindowID,
                  let layer = entry[kCGWindowLayer as String] as? Int, layer == 0,
                  let bounds = entry[kCGWindowBounds as String] as? NSDictionary,
                  let frame = CGRect(dictionaryRepresentation:bounds), frame.contains(point),
                  (entry[kCGWindowAlpha as String] as? Double ?? 1) > 0 else { continue }
            return Self(id:id,owner:pid,frame:frame)
        }
        return nil
    }
    func localRect(_ global:CGRect) -> CGRect {
        global.intersection(frame).offsetBy(dx:-frame.minX,dy:-frame.minY)
    }
}
