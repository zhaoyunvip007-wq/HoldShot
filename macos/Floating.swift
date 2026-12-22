import AppKit
import ServiceManagement

final class FloatingButton: NSView {
    private let panel = NSPanel(contentRect:NSRect(x:0,y:0,width:36,height:36),
                                styleMask:[.borderless,.nonactivatingPanel],backing:.buffered,defer:false)
    private var anchor = NSPoint.zero, origin = NSPoint.zero
    private var start:TimeInterval = 0
    private var dragging = false, longPress = false
    private var timer:Timer?
    var action:((Bool)->Void)?
    var options:(()->NSMenu)?
    var standby=true { didSet { if standby != oldValue { needsDisplay=true } } }
    init() {
        super.init(frame:NSRect(x:0,y:0,width:36,height:36))
        panel.backgroundColor = .clear
        panel.isOpaque=false
        panel.hasShadow=true
        panel.level = .floating
        panel.hidesOnDeactivate=false
        panel.isReleasedWhenClosed=false
        panel.collectionBehavior=[.canJoinAllSpaces,.fullScreenAuxiliary,.ignoresCycle]
        panel.contentView=self
        panel.alphaValue=0.42
        addTrackingArea(NSTrackingArea(rect:bounds,options:[.activeAlways,.mouseEnteredAndExited],owner:self))
        setAccessibilityRole(.button)
        setAccessibilityLabel("HoldShot")
        restore()
    }
    required init?(coder:NSCoder){fatalError()}
    static func placement(_ point:NSPoint,in r:NSRect,snap:Bool)->NSPoint {
        let lo=r.minX+8, hi=max(lo,r.maxX-44)
        let x=snap ? (point.x+18 < r.midX ? lo:hi) : min(hi,max(lo,point.x))
        return NSPoint(x:x,y:max(r.minY+8,min(point.y,r.maxY-44)))
    }
    func restore(){
        guard let screen=NSScreen.main else{return}
        let r=screen.visibleFrame
        let p=UserDefaults.standard.string(forKey:"floatingPosition").map(NSPointFromString) ?? NSPoint(x:r.maxX-44,y:r.midY)
        let area=NSScreen.screens.first{$0.frame.contains(p)}?.visibleFrame ?? r
        panel.setFrameOrigin(Self.placement(p,in:area,snap:true))
    }
    func displayButton(_ show:Bool){
        if show && !panel.isVisible {panel.orderFrontRegardless()}
        if !show && panel.isVisible {panel.orderOut(nil);panel.alphaValue=0.42}
        toolTip=standby ? tr("点击截图 · 长按松开录屏 · 右键设置","Click to capture · Hold for video · Right-click for settings") : tr("点击暂停全局手势及快捷键","Click to pause gestures and shortcuts")
    }
    override func acceptsFirstMouse(for event:NSEvent?) -> Bool {true}
    override func mouseEntered(with event:NSEvent){panel.alphaValue=1}
    override func mouseExited(with event:NSEvent){panel.alphaValue=0.42}
    override func draw(_ dirtyRect:NSRect){
        (longPress ? NSColor.systemRed : standby ? .systemBlue : .systemGreen).setFill()
        NSBezierPath(ovalIn:bounds).fill()
        let symbol=longPress || !standby ? "stop.fill" : "viewfinder"
        let icon=NSImage(systemSymbolName:symbol,accessibilityDescription:nil)
        let image=NSImage(size:NSSize(width:20,height:20),flipped:false){rect in
            icon?.draw(in:rect)
            NSColor.white.setFill();rect.fill(using:.sourceAtop);return true
        }
        image.draw(in:NSRect(x:8,y:8,width:20,height:20))
    }
    override func rightMouseDown(with event:NSEvent){
        if let menu=options?(){NSMenu.popUpContextMenu(menu,with:event,for:self)}
    }
    override func mouseDown(with event:NSEvent){
        anchor=NSEvent.mouseLocation;origin=panel.frame.origin;start=event.timestamp;dragging=false
        timer?.invalidate()
        let t=Timer(timeInterval:0.55,repeats:false){[weak self] _ in
            guard let self,self.standby,!self.dragging else{return}
            self.longPress=true;self.needsDisplay=true
        }
        timer=t;RunLoop.main.add(t,forMode:.common)
    }
    override func mouseDragged(with event:NSEvent){
        let p=NSEvent.mouseLocation,dx=p.x-anchor.x,dy=p.y-anchor.y
        guard dragging || hypot(dx,dy)>5 else{return}
        dragging=true;longPress=false;needsDisplay=true
        panel.setFrameOrigin(NSPoint(x:origin.x+dx,y:origin.y+dy))
    }
    override func mouseUp(with event:NSEvent){
        timer?.invalidate();longPress=false;needsDisplay=true
        if dragging {
            dragging=false
            guard let r=(NSScreen.screens.first{$0.frame.contains(NSEvent.mouseLocation)} ?? panel.screen ?? NSScreen.main)?.visibleFrame else{return}
            let p=Self.placement(panel.frame.origin,in:r,snap:true)
            panel.setFrameOrigin(p);UserDefaults.standard.set(NSStringFromPoint(p),forKey:"floatingPosition")
        } else {action?(event.timestamp-start>=0.55)}
    }
    override func accessibilityPerformPress()->Bool {action?(false);return true}
}

// Recognize only the historical HoldShot login entry, never run or rewrite its plist.
enum LoginSupport {
    static let label="local.holdshot.login"
    static func matches(_ plist:[String:Any])->Bool {
        plist["Label"] as? String == label && plist["RunAtLoad"] as? Bool == true &&
        plist["ProgramArguments"] as? [String] == ["/usr/bin/open","-g","/Applications/HoldShot.app","--args","--login"]
    }
    static func control(_ args:[String]) throws -> String {
        let task=Process(),pipe=Pipe()
        task.executableURL=URL(fileURLWithPath:"/bin/launchctl")
        task.arguments=args
        task.standardOutput=pipe
        task.standardError=pipe
        try task.run()
        let bytes=pipe.fileHandleForReading.readDataToEndOfFile()
        task.waitUntilExit()
        let text=String(decoding:bytes,as:UTF8.self)
        guard task.terminationStatus==0 else {
            throw NSError(domain:"HoldShot.Login",code:Int(task.terminationStatus),userInfo:[NSLocalizedDescriptionKey:text])
        }
        return text
    }
    static func legacyEnabled()->Bool {
        let url=FileManager.default.homeDirectoryForCurrentUser.appendingPathComponent("Library/LaunchAgents/"+label+".plist")
        guard let data=try? Data(contentsOf:url),
              let plist=try? PropertyListSerialization.propertyList(from:data,format:nil) as? [String:Any],
              matches(plist) else{return false}
        let list=(try? control(["print-disabled","gui/\(getuid())"])) ?? ""
        return !list.split(separator:"\n").contains{$0.contains("\""+label+"\"") && ($0.contains("disabled") || $0.contains("true"))}
    }
    static var enabled:Bool { SMAppService.mainApp.status == .enabled || legacyEnabled() }
}

#if !FLOAT_TEST
extension Controller {
    @objc func toggleFloat(){floating.toggle()}
    @objc func toggleLogin(){
        let service=SMAppService.mainApp
        do {
            if LoginSupport.legacyEnabled() {
                _ = try LoginSupport.control(["disable","gui/\(getuid())/"+LoginSupport.label])
                if service.status == .enabled {try service.unregister()}
                login=LoginSupport.enabled
                return
            }
            switch service.status {
            case .enabled:try service.unregister()
            case .requiresApproval:SMAppService.openSystemSettingsLoginItems()
            default:try service.register()
            }
            if service.status == .requiresApproval {SMAppService.openSystemSettingsLoginItems()}
        } catch {
            let alert=NSAlert(error:error);alert.runModal()
        }
        login=LoginSupport.enabled
    }
    func floatMenu()->NSMenu {
        let m=NSMenu()
        func entry(_ title:String,_ sel:Selector,_ checked:Bool=false){
            let i=m.addItem(withTitle:title,action:sel,keyEquivalent:"")
            i.target=self;i.state=checked ? .on:.off
        }
        entry(tr("立即截图","Capture"),#selector(selectShot))
        entry(tr("开始录屏","Record"),#selector(selectMovie))
        entry(tr("全局手势与快捷键","Global gestures and shortcuts"),#selector(toggle),!paused)
        m.addItem(.separator())
        entry(tr("登录时启动","Launch at login"),#selector(toggleLogin),login)
        entry(tr("隐藏悬浮球","Hide floating button"),#selector(toggleFloat))
        entry(tr("打开设置","Settings"),#selector(showSettings))
        entry(tr("退出","Quit"),#selector(quit))
        return m
    }
}
#endif
