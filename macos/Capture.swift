import AppKit
import Combine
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
    private var queued=false
    private var previous:TimeInterval=0
    func updateGuide(){
        guard !queued else{return}
        let delay=max(0,0.05-(ProcessInfo.processInfo.systemUptime-previous))
        queued=true
        DispatchQueue.main.asyncAfter(deadline:.now()+delay){[weak self] in
            guard let self else{return}
            self.queued=false;self.previous=ProcessInfo.processInfo.systemUptime;self.needsDisplay=true
        }
    }
    override var isFlipped: Bool { true }
    override func draw(_ dirtyRect: NSRect) {
        if let frozen,window == nil {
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
        NSColor.black.withAlphaComponent(0.58).setFill()
        shade.fill()
        let accent = g.movie ? NSColor(srgbRed:1,green:0.24,blue:0.24,alpha:1) : NSColor(srgbRed:0.13,green:0.94,blue:0.79,alpha:1)
        if valid {
            NSColor.white.setStroke()
            let border = NSBezierPath()
            let arm=min(17,r.width/3,r.height/3)
            for a:CGFloat in [-1,1]{for b:CGFloat in [-1,1]{
                let x=a<0 ? r.maxX:r.minX,y=b<0 ? r.maxY:r.minY
                border.move(to:CGPoint(x:x+a*arm,y:y));border.line(to:CGPoint(x:x,y:y));border.line(to:CGPoint(x:x,y:y+b*arm))
            }}
            NSColor.white.withAlphaComponent(0.24).setStroke()
            for k:CGFloat in [1/3,2/3]{
                NSBezierPath.strokeLine(from:CGPoint(x:r.minX+r.width*k,y:r.minY),to:CGPoint(x:r.minX+r.width*k,y:r.maxY))
                NSBezierPath.strokeLine(from:CGPoint(x:r.minX,y:r.minY+r.height*k),to:CGPoint(x:r.maxX,y:r.minY+r.height*k))
            }
            NSColor.white.setStroke()
            border.lineWidth = 2
            border.stroke()
            accent.setStroke()
            NSBezierPath(rect:r).stroke()
        }
        if let frozen,!g.movie {
            let px=min(frozen.width-1,max(0,Int(p.x*CGFloat(frozen.width)/bounds.width)))
            let py=min(frozen.height-1,max(0,Int(p.y*CGFloat(frozen.height)/bounds.height)))
            let left=min(max(0,px-5),max(0,frozen.width-11)),top=min(max(0,py-5),max(0,frozen.height-11))
            if let sample=frozen.cropping(to:CGRect(x:left,y:top,width:11,height:11)){
                let x=p.x+164>bounds.width ? p.x-158:p.x+22
                let y=p.y>200 ? p.y-192:p.y+60
                let dest=CGRect(x:x,y:y,width:132,height:132)
                NSColor.black.setFill();NSBezierPath(roundedRect:dest.insetBy(dx:-4,dy:-4).union(CGRect(x:x,y:y+132,width:132,height:24)),xRadius:6,yRadius:6).fill()
                NSGraphicsContext.saveGraphicsState();NSGraphicsContext.current?.imageInterpolation = .none
                NSImage(cgImage:sample,size:.zero).draw(in:dest,from:.zero,operation:.copy,fraction:1,respectFlipped:true,hints:nil)
                NSGraphicsContext.restoreGraphicsState()
                accent.setStroke();NSBezierPath(rect:CGRect(x:x+CGFloat(px-left)*12,y:y+CGFloat(py-top)*12,width:12,height:12)).stroke()
                if let c=NSBitmapImageRep(cgImage:sample).colorAt(x:px-left,y:py-top)?.usingColorSpace(.sRGB){
                    let hex=String(format:"12×  #%02X%02X%02X",Int(c.redComponent*255),Int(c.greenComponent*255),Int(c.blueComponent*255))
                    hex.draw(at:CGPoint(x:x+12,y:y+136),withAttributes:[.foregroundColor:NSColor.white,.font:NSFont.monospacedSystemFont(ofSize:12,weight:.medium)])
                }
            }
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
    static var ready:Bool {bridge.ready}
    static func send(_ file:URL)->Bool {bridge.sendFile(file)}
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
        if let v = guide?.contentView?.subviews.last as? GuideView {
            v.windowFrame = windowFrame
            v.frozen = frozen
            v.gesture = gesture
            if frozen == nil{(guide?.contentView?.subviews.first as? NSImageView)?.image=nil}
            v.updateGuide()
        } else {
            toast?.orderOut(nil)
            let v = GuideView(frame:NSRect(origin:.zero,size:screen.frame.size))
            v.windowFrame = windowFrame
            v.frozen = frozen
            v.gesture = gesture
            v.scale = screen.backingScaleFactor
            let root=NSView(frame:v.bounds)
            let bg=NSImageView(frame:v.bounds);bg.imageScaling = .scaleAxesIndependently;bg.wantsLayer=true
            if let frozen{bg.image=NSImage(cgImage:frozen,size:v.bounds.size)}
            root.addSubview(bg);v.wantsLayer=true;root.addSubview(v)
            guide = floatingPanel(screen.frame,root)
        }
    }
    func hide() { guide?.orderOut(nil); guide = nil }
    func message(_ s:String, on screen:NSScreen, duration:Double = 3.1, file:URL? = nil) {
        toast?.orderOut(nil)
        var offer=file != nil && RelayLink.ready
        var title=s
        if offer,let file,file.pathExtension=="png", bridge.automatic,RelayLink.send(file){
            offer=false;title=tr("截图已投递","Screenshot queued")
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
                NotificationCenter.default.post(name:RecentCapture.saved,object:url)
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

import Vision
// Keep one immutable crop alive until AppKit finishes asking for representations.
final class ImagePromise:NSObject,NSPasteboardItemDataProvider {
    static var latest:ImagePromise?
    let image:CGImage
    final class Encoder:@unchecked Sendable {
        let lock=NSLock()
        var value:Data?
        func get(_ image:CGImage)->Data?{
            lock.lock();defer{lock.unlock()}
            if value==nil{value=NSBitmapImageRep(cgImage:image).representation(using:.png,properties:[:])}
            return value
        }
    }
    let encoder:Encoder
    let png:Task<Data?,Never>
    init(_ image:CGImage){
        self.image=image
        let encoder=Encoder();self.encoder=encoder
        png=Task.detached(priority:.userInitiated){encoder.get(image)}
    }
    func pasteboardFinishedWithDataProvider(_ pasteboard:NSPasteboard){
        if Self.latest===self{Self.latest=nil}
    }
    static func publish(_ image:CGImage,to board:NSPasteboard = .general)->Bool {
        let owner=ImagePromise(image),item=NSPasteboardItem()
        guard item.setDataProvider(owner,forTypes:[.png,.tiff]) else{return false}
        board.clearContents()
        guard board.writeObjects([item]) else{return false}
        latest=owner
        return true
    }
    func pasteboard(_ pasteboard:NSPasteboard?,item:NSPasteboardItem,provideDataForType type:NSPasteboard.PasteboardType){
        if let data=type == .png ? encoder.get(image):NSBitmapImageRep(cgImage:image).tiffRepresentation{item.setData(data,forType:type)}
    }
}

private final class DragPreview:NSImageView,NSDraggingSource {
    var file:URL!
    override func acceptsFirstMouse(for event:NSEvent?)->Bool {true}
    override func mouseDown(with event:NSEvent){}
    override func mouseDragged(with event:NSEvent){
        let item=NSDraggingItem(pasteboardWriter:file as NSURL)
        item.setDraggingFrame(bounds,contents:image)
        beginDraggingSession(with:[item],event:event,source:self)
    }
    func draggingSession(_ session:NSDraggingSession,sourceOperationMaskFor context:NSDraggingContext)->NSDragOperation{.copy}
}

private final class ShotActionButton:NSButton {
    override func acceptsFirstMouse(for event:NSEvent?)->Bool {true}
}

final class ShotCard:NSVisualEffectView {
    private enum SendState {case idle, prompting, connecting, sending, delivered}
    private var stateOfSend=SendState.idle
    private var wireObserver:AnyCancellable?
    private var sendButton:NSButton!
    private var connectionLimit:DispatchWorkItem?
    private var pendingEpoch:UInt64=0
    private var manual=false
    private var currentCard:Bool {window != nil && window === Self.current}
    private func updateAction(){
        guard currentCard else{return}
        if stateOfSend == .connecting {
            if bridge.paused || pendingEpoch != bridge.connectionEpoch{
                finishSend(tr("连接中断，未发送","Disconnected · not sent"))
            }else if bridge.ready{submitScreenshot()}
            return
        }
        guard stateOfSend == .idle else{return}
        sendButton.isEnabled=true
        if bridge.ready{
            manual=false
            sendButton.title=tr("发送到 Windows","Send to Windows")
        }else if bridge.paused{
            sendButton.title=tr("开启 Wire 并发送","Enable Wire & send")
        }else if bridge.needsUnlock{
            sendButton.title=tr("解锁并发送到 Windows","Unlock & send to Windows")
        }else if bridge.trusted==nil && bridge.session==nil{
            sendButton.title=tr("配对并发送…","Pair & send…")
        }else if manual && bridge.session==nil{
            sendButton.title=tr("输入 Windows IP 并发送…","Enter Windows IP & send…")
        }else{
            sendButton.title=tr("连接并发送到 Windows","Connect & send to Windows")
        }
    }
    private func finishSend(_ text:String,delivered:Bool=false){
        connectionLimit?.cancel();connectionLimit=nil
        guard currentCard else{return}
        status.stringValue=text
        stateOfSend=delivered ? .delivered:.idle
        if delivered{sendButton.title=tr("Windows 已接收","Received by Windows");sendButton.isEnabled=false}
        else{updateAction()}
        expire()
    }
    private func submitScreenshot(){
        guard currentCard,bridge.ready else{return}
        connectionLimit?.cancel();connectionLimit=nil
        stateOfSend = .sending
        sendButton.isEnabled=false
        sendButton.title=tr("发送中…","Sending…")
        status.stringValue=tr("等待 Windows 确认","Waiting for Windows")
        guard fits(image.width,image.height) else{
            finishSend(tr("图片太大，请缩小选区","Image too large"));return
        }
        // The preview owns the selected pixels. Never re-read a later clipboard or
        // reject a valid selection because its PNG file exceeds the file limit.
        let queued=bridge.sendPixels(image){[weak self] result in
            switch result{
            case .accepted:self?.finishSend(tr("发送成功","Delivered"),delivered:true)
            case .rejected:self?.finishSend(tr("对端未接收，请重试","Rejected · retry"))
            case .interrupted:self?.finishSend(tr("连接中断，未确认接收","Delivery unconfirmed"))
            }
        }
        if !queued{finishSend(tr("发送失败，请重试","Could not send · retry"))}
    }
    private func sendScreenshot(){
        guard currentCard else{return}
        if stateOfSend == .connecting{
            finishSend(tr("已取消发送","Send cancelled"));return
        }
        guard stateOfSend == .idle else{return}
        timer?.cancel()
        if bridge.ready{submitScreenshot();return}
        stateOfSend = .prompting
        sendButton.isEnabled=false
        let epoch=bridge.connectionEpoch
        guard bridge.prepareScreenshot(manual:manual),currentCard,epoch==bridge.connectionEpoch else{
            finishSend(tr("未发送，请重试","Not sent · retry"));return
        }
        if bridge.ready{submitScreenshot();return}
        stateOfSend = .connecting
        pendingEpoch=epoch
        sendButton.isEnabled=true
        sendButton.title=tr("取消发送","Cancel send")
        status.stringValue=tr("正在连接 Windows…","Connecting…")
        let limit=DispatchWorkItem{[weak self] in
            guard let self,self.currentCard,self.stateOfSend == .connecting else{return}
            self.manual=true
            self.finishSend(tr("未连接，请检查 Win 端 Wire","Check Wire on Windows"))
        }
        connectionLimit=limit
        DispatchQueue.main.asyncAfter(deadline:.now()+(bridge.trusted == nil ? 60:8),execute:limit)
    }
    static var current:NSPanel?
    static var pins=[NSPanel]()
    var file:URL!
    var image:CGImage!
    var timer:DispatchWorkItem?
    let status=NSTextField(labelWithString:"")
    static func show(_ image:CGImage,_ url:URL,on screen:NSScreen,_ message:String){
        current?.orderOut(nil)
        let area=screen.visibleFrame
        let rect=CGRect(x:area.maxX-412,y:area.minY+20,width:392,height:136)
        let card=ShotCard(frame:NSRect(origin:.zero,size:rect.size))
        card.file=url;card.image=image
        card.material = .hudWindow;card.state = .active;card.blendingMode = .behindWindow
        card.appearance=NSAppearance(named:.darkAqua)
        card.wantsLayer=true;card.layer?.cornerRadius=18;card.layer?.masksToBounds=true
        card.layer?.borderWidth=1;card.layer?.borderColor=NSColor.white.withAlphaComponent(0.24).cgColor
        let thumb=DragPreview(frame:NSRect(x:12,y:12,width:146,height:112))
        thumb.image=NSImage(cgImage:image,size:.zero);thumb.file=url;thumb.imageScaling = .scaleProportionallyUpOrDown
        thumb.toolTip="拖入聊天框或文档";card.addSubview(thumb)
        card.status.frame=NSRect(x:170,y:98,width:185,height:23)
        card.status.font = .systemFont(ofSize:12,weight:.medium);card.status.stringValue=message
        card.status.lineBreakMode = .byTruncatingTail;card.addSubview(card.status)
        for (i,name) in ["发送到 Windows","钉屏","OCR","标注","定位","×"].enumerated(){
            let button=ShotActionButton(title:name,target:card,action:#selector(action(_:)))
            button.tag=i;button.bezelStyle = .rounded;button.font = .systemFont(ofSize:12)
            button.frame=i==0 ? NSRect(x:165,y:57,width:216,height:36) : i==5 ? NSRect(x:349,y:96,width:34,height:28):NSRect(x:165+(i-1)*54,y:16,width:54,height:32)
            if i==0{card.sendButton=button;button.bezelColor = .systemTeal}
            card.addSubview(button)
        }
        card.addTrackingArea(NSTrackingArea(rect:card.bounds,options:[.activeAlways,.mouseEnteredAndExited,.inVisibleRect],owner:card))
        let panel=floatingPanel(rect,card);panel.hasShadow=true;panel.ignoresMouseEvents=false
        current=panel
        card.wireObserver=bridge.objectWillChange.receive(on:DispatchQueue.main).sink{[weak card] _ in card?.updateAction()}
        card.updateAction();card.expire()
    }
    func expire(){
        timer?.cancel()
        guard stateOfSend == .idle || stateOfSend == .delivered else{return}
        let item=DispatchWorkItem{[weak self] in
            guard let self,let panel=self.window,ShotCard.current===panel else{return}
            if panel.frame.contains(NSEvent.mouseLocation){self.expire();return}
            panel.orderOut(nil);ShotCard.current=nil
        }
        timer=item;DispatchQueue.main.asyncAfter(deadline:.now()+7,execute:item)
    }
    override func mouseEntered(with event:NSEvent){timer?.cancel()}
    override func mouseExited(with event:NSEvent){expire()}
    @objc func action(_ b:NSButton){
        switch b.tag {
        case 0:sendScreenshot()
        case 1:
            let size=CGSize(width:image.width,height:image.height)
            let factor=min(1,600/size.width,500/size.height)
            let panel=NSPanel(contentRect:NSRect(x:0,y:0,width:size.width*factor,height:size.height*factor),styleMask:[.titled,.closable,.resizable,.utilityWindow],backing:.buffered,defer:false)
            panel.isReleasedWhenClosed=false;panel.title="HoldShot";panel.hidesOnDeactivate=false
            panel.level = .floating;panel.contentAspectRatio=size
            let v=NSImageView(image:NSImage(cgImage:image,size:size));v.imageScaling = .scaleProportionallyUpOrDown
            panel.contentView=v;panel.center()
            ShotCard.pins.append(panel)
            NotificationCenter.default.addObserver(forName:NSWindow.willCloseNotification,object:panel,queue:.main){[weak panel] _ in
                ShotCard.pins.removeAll{$0===panel}
            }
            panel.orderFrontRegardless()
        case 2:
            status.stringValue="识别中…"
            let source=image!
            DispatchQueue.global(qos:.userInitiated).async{
                let request=VNRecognizeTextRequest();request.recognitionLanguages=["zh-Hans","en-US"];request.recognitionLevel = .accurate
                try? VNImageRequestHandler(cgImage:source).perform([request])
                let text=request.results?.compactMap{$0.topCandidates(1).first?.string}.joined(separator:"\n") ?? ""
                DispatchQueue.main.async{
                    guard !text.isEmpty else{self.status.stringValue="未识别到文字";return}
                    let pb=NSPasteboard.general;pb.clearContents()
                    self.status.stringValue=pb.setString(text,forType:.string) ? "文字已复制":"复制失败"
                }
            }
        case 3:
            InkEditor.open(image)
        case 4:NSWorkspace.shared.activateFileViewerSelecting([file])
        default:window?.orderOut(nil);ShotCard.current=nil
        }
    }
}

final class InkEditor:NSView {
    static var editor:NSWindow?
    var source:CGImage!
    var start=CGPoint.zero
    var boxes=[CGRect]()
    static func open(_ image:CGImage){
        editor?.orderOut(nil)
        let area=NSScreen.main!.visibleFrame
        let scale=min(1,area.width*0.78/CGFloat(image.width),area.height*0.74/CGFloat(image.height))
        let canvas=InkEditor(frame:NSRect(x:0,y:50,width:CGFloat(image.width)*scale,height:CGFloat(image.height)*scale))
        canvas.source=image
        let panel=NSWindow(contentRect:NSRect(x:0,y:0,width:max(340,canvas.bounds.width),height:canvas.bounds.height+50),styleMask:[.titled,.closable],backing:.buffered,defer:false)
        editor=panel;panel.title="拖动标注矩形 · 原图保留";panel.isReleasedWhenClosed=false
        panel.contentView!.addSubview(canvas)
        for (i,name) in ["撤销","存为副本并复制"].enumerated(){
            let b=NSButton(title:name,target:canvas,action:#selector(edit(_:)));b.tag=i
            b.frame=NSRect(x:12+i*100,y:8,width:i==0 ? 90:170,height:32);panel.contentView!.addSubview(b)
        }
        panel.center();NSApp.activate(ignoringOtherApps:true);panel.makeKeyAndOrderFront(nil)
    }
    override func mouseDown(with event:NSEvent){start=convert(event.locationInWindow,from:nil);boxes.append(.zero)}
    override func mouseDragged(with event:NSEvent){
        guard !boxes.isEmpty else{return}
        let p=convert(event.locationInWindow,from:nil)
        boxes[boxes.count-1]=CGRect(x:start.x,y:start.y,width:p.x-start.x,height:p.y-start.y).standardized.intersection(bounds)
        needsDisplay=true
    }
    func render(_ c:CGContext){
        c.draw(source,in:bounds);c.setLineWidth(3);c.setStrokeColor(NSColor.systemRed.cgColor)
        for r in boxes where !r.isEmpty{c.stroke(r)}
    }
    override func draw(_ r:NSRect){render(NSGraphicsContext.current!.cgContext)}
    @objc func edit(_ b:NSButton){
        if b.tag==0{_ = boxes.popLast();needsDisplay=true;return}
        guard let c=CGContext(data:nil,width:source.width,height:source.height,bitsPerComponent:8,bytesPerRow:0,space:CGColorSpace(name:CGColorSpace.sRGB)!,bitmapInfo:CGImageAlphaInfo.premultipliedLast.rawValue) else{return}
        c.scaleBy(x:CGFloat(source.width)/bounds.width,y:CGFloat(source.height)/bounds.height);render(c)
        guard let img=c.makeImage(),let d=NSBitmapImageRep(cgImage:img).representation(using:.png,properties:[:]),let file=try? ShotFile.save(d) else{NSSound.beep();return}
        let copied=ImagePromise.publish(img)
        ShotCard.show(img,file,on:window?.screen ?? NSScreen.main!,copied ? "副本已复制":"已保存副本")
        window?.close()
    }
}

// Only explicit "Record" selections intercept input, inside our own windows.
// The existing global hold monitor stays passive and is stopped during selection.
final class RecordingPanel: NSPanel {
    private final class Surface: NSView {
        override func resetCursorRects() { addCursorRect(bounds,cursor:.crosshair) }
    }
    private let display: NSScreen
    private let lockWindow: Bool
    private let finish: (CGRect?, WindowTarget?) -> Void
    private let guide = GuideView()
    private let hint = NSTextField(labelWithString:"")
    private var target: WindowTarget?
    override var canBecomeKey: Bool { true }

    init(display: NSScreen, lockWindow: Bool, finish: @escaping (CGRect?, WindowTarget?) -> Void) {
        self.display = display
        self.lockWindow = lockWindow
        self.finish = finish
        super.init(contentRect:display.frame, styleMask:.borderless, backing:.buffered, defer:false)
        level = .screenSaver
        isOpaque = false
        isReleasedWhenClosed = false
        hasShadow = false
        backgroundColor = .black.withAlphaComponent(0.25)
        collectionBehavior = [.fullScreenAuxiliary, .moveToActiveSpace, .ignoresCycle]
        setFrame(display.frame,display:false)
        let root = Surface(frame:NSRect(origin:.zero,size:display.frame.size))
        contentView = root
        guide.frame = root.bounds
        guide.scale = display.backingScaleFactor
        guide.isHidden = true
        root.addSubview(guide)
        hint.textColor = .white
        hint.font = .systemFont(ofSize:14,weight:.medium)
        hint.alignment = .center
        hint.wantsLayer = true
        hint.layer?.backgroundColor = NSColor.black.withAlphaComponent(0.85).cgColor
        hint.layer?.cornerRadius = 9
        hint.stringValue = lockWindow
            ? tr("在目标窗口内拖动选取录屏范围   ·   Esc 取消","Drag inside a window to record   ·   Esc to cancel")
            : tr("拖动选取录屏范围   ·   Esc 取消","Drag to select a recording area   ·   Esc to cancel")
        let width = hint.intrinsicContentSize.width + 32
        hint.frame = NSRect(x:root.bounds.midX-width/2,y:root.bounds.maxY-96,width:width,height:32)
        root.addSubview(hint)
    }

    override func sendEvent(_ event: NSEvent) {
        switch event.type {
        case .rightMouseDown: finish(nil,nil)
        case .keyDown where event.keyCode == 53: finish(nil,nil)
        case .leftMouseDown, .leftMouseDragged, .leftMouseUp:
            select(event.type,at:event.locationInWindow)
        default: super.sendEvent(event)
        }
    }

    func select(_ type: NSEvent.EventType, at mouse: NSPoint) {
        let bounds = display.quartz
        let point = CGPoint(x:bounds.minX+mouse.x,y:bounds.maxY-mouse.y)
        switch type {
        case .leftMouseDown:
            target = lockWindow ? WindowTarget.at(point) : nil
            if lockWindow && target == nil {
                hint.stringValue = tr("请从窗口内开始拖动   ·   Esc 取消","Start inside a window   ·   Esc to cancel")
                NSSound.beep()
                return
            }
            guide.gesture.beginRecording(at:point,in:bounds)
            guide.windowFrame = target?.frame
            hint.isHidden = true
            backgroundColor = .clear
            guide.isHidden = false
            guide.needsDisplay = true
        case .leftMouseDragged, .leftMouseUp:
            guard guide.gesture.phase == .drawing else { return }
            let action = guide.gesture.move(to:point,now:0,releasing:type == .leftMouseUp)
            switch action {
            case .record(let rect):
                let crop = target.map { rect.intersection($0.frame) } ?? rect
                finish(crop.offsetBy(dx:-bounds.minX,dy:-bounds.minY),target)
            case .cancel: finish(nil,nil)
            default: guide.updateGuide()
            }
        default: break
        }
    }
}

struct RecentCapture: Identifiable, Sendable {
    static let saved = Notification.Name("HoldShot.didSavePNG")
    let url: URL
    let date: Date
    var id: URL { url }

    static func latest(shots: URL = ShotFile.folder, movies: URL = MovieFile.folder,
                       excluding pending: URL? = nil) -> [Self] {
        let keys: [URLResourceKey] = [.isRegularFileKey,.contentModificationDateKey,.fileSizeKey]
        // One movie folder. FileManager may expand /var to /private/var when listing it.
        let excluded = pending?.lastPathComponent
        let requested = Set(keys)
        var newest = [Self]()
        for (folder,ext) in [(shots,"png"),(movies,"mp4")] {
            let files = (try? FileManager.default.contentsOfDirectory(at:folder,
                includingPropertiesForKeys:keys,options:.skipsHiddenFiles)) ?? []
            for url in files where url.pathExtension.lowercased() == ext && url.lastPathComponent.hasPrefix("HoldShot ") {
                guard url.lastPathComponent != excluded, let info = try? url.resourceValues(forKeys:requested),
                      info.isRegularFile == true, (info.fileSize ?? 0) > 0,
                      let date = info.contentModificationDate else { continue }
                let entry = Self(url:url,date:date)
                let index = newest.firstIndex { date > $0.date || (date == $0.date && url.path > $0.url.path) } ?? newest.count
                guard index < 2 else { continue }
                newest.insert(entry,at:index)
                if newest.count > 2 { newest.removeLast() }
            }
        }
        return newest
    }
}
