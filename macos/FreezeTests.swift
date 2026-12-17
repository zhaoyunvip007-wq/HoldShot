import AppKit
@main struct FreezeTests {
    @MainActor static func main() throws {
        _ = NSApplication.shared
        let size = CGSize(width:400,height:300)
        let context = CGContext(data:nil,width:800,height:600,bitsPerComponent:8,bytesPerRow:0,
                                space:CGColorSpaceCreateDeviceRGB(),bitmapInfo:CGImageAlphaInfo.premultipliedLast.rawValue)!
        context.setFillColor(NSColor.red.cgColor)
        context.fill(CGRect(x:0,y:300,width:800,height:300))
        context.setFillColor(NSColor.blue.cgColor)
        context.fill(CGRect(x:0,y:0,width:800,height:300))
        let frame = context.makeImage()!
        context.setFillColor(NSColor.green.cgColor)
        context.fill(CGRect(x:0,y:0,width:800,height:600))
        let png = try cropPNG(frame,size:size,region:CGRect(x:25,y:50,width:150,height:60))
        let image = NSBitmapImageRep(data:png)!
        precondition(image.pixelsWide == 300 && image.pixelsHigh == 120)
        precondition(image.colorAt(x:20,y:20)!.redComponent > 0.9)
        let bottom = try cropPNG(frame,size:size,region:CGRect(x:25,y:200,width:150,height:60))
        precondition(NSBitmapImageRep(data:bottom)!.colorAt(x:20,y:20)!.blueComponent > 0.9)
        let target = WindowTarget(id:1,owner:1,frame:CGRect(x:-800,y:30,width:450,height:250))
        precondition(target.localRect(CGRect(x:-775,y:45,width:50,height:80)) == CGRect(x:25,y:15,width:50,height:80))
        precondition(target.localRect(CGRect(x:-400,y:80,width:120,height:80)).width == 50)
        let dir = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        defer { try? FileManager.default.removeItem(at:dir) }
        let time = Date()
        let first = try ShotFile.save(png,in:dir,at:time)
        let second = try ShotFile.save(bottom,in:dir,at:time)
        let stored = try Data(contentsOf:first)
        precondition(first != second && stored == png)
        let movie = dir.appendingPathComponent("HoldShot test.mp4")
        try Data([1]).write(to:movie)
        try FileManager.default.setAttributes([.modificationDate:time.addingTimeInterval(5)],ofItemAtPath:movie.path)
        try Data().write(to:dir.appendingPathComponent("HoldShot empty.mp4"))
        try Data([1]).write(to:dir.appendingPathComponent("other.png"))
        precondition(RecentCapture.latest(shots:dir,movies:dir).first?.url.lastPathComponent == movie.lastPathComponent)
        let prior = RecentCapture.latest(shots:dir,movies:dir,excluding:movie)
        precondition(Set(prior.map(\.url.lastPathComponent)) == [first.lastPathComponent,second.lastPathComponent])
        print("Recent screenshots, movies and in-progress exclusion passed")
        let v = GuideView(frame:NSRect(origin:.zero,size:size))
        var gesture = HoldGesture()
        _ = gesture.begin(at:CGPoint(x:20,y:20),in:v.bounds,now:0,delay:0.4)
        _ = gesture.move(to:CGPoint(x:320,y:220),now:600_000_000)
        v.gesture = gesture
        v.frozen = frame
        let rep = v.bitmapImageRepForCachingDisplay(in:v.bounds)!
        v.cacheDisplay(in:v.bounds,to:rep)
        precondition(rep.colorAt(x:rep.pixelsWide/3,y:rep.pixelsHigh/4)!.redComponent > 0.9)
        let toast = Overlays()
        toast.message("HoldShot · PNG",on:NSScreen.main!,duration:0.35,file:first)
        let panel = NSApp.windows.first { $0.isVisible && $0.level == .screenSaver && !$0.ignoresMouseEvents }!
        let body = panel.contentView!
        for fraction in [0.05,0.5,0.95] {
            let point = CGPoint(x:body.bounds.width*fraction,y:body.bounds.midY)
            guard let button = body.hitTest(point) as? NSButton else { fatalError("Toast did not receive the click") }
            precondition(button.action == NSSelectorFromString("reveal") && button.toolTip == first.path)
        }
        RunLoop.current.run(until:Date().addingTimeInterval(0.48))
        precondition(!panel.isVisible)
        print("Frozen frame, crop, preview, coordinates, unique files, clickable banner and timeout passed")
    }
}
