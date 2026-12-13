import AppKit
@main struct PreviewTests {
    @MainActor static func main() throws {
        _ = NSApplication.shared
        let bounds = CGRect(x:-800,y:0,width:800,height:450)
        var g = HoldGesture()
        _ = g.begin(at:CGPoint(x:-740,y:60),in:bounds,now:0,delay:0.4)
        _ = g.tick(405_000_000)
        let video = CommandLine.arguments.contains("--video")
        if video { _ = g.tick(1_200_000_000) }
        _ = g.move(to:CGPoint(x:-320,y:280),now:video ? 1_600_000_000 : 600_000_000)
        precondition(g.movie == video)
        let view = GuideView(frame:NSRect(origin:.zero,size:bounds.size))
        view.gesture = g
        view.scale = 2
        let rep = view.bitmapImageRepForCachingDisplay(in:view.bounds)!
        view.cacheDisplay(in:view.bounds,to:rep)
        let data = rep.representation(using:.png,properties:[:])!
        let bp = NSPasteboard.withUniqueName()
        defer { bp.releaseGlobally() }
        bp.clearContents()
        precondition(bp.setData(data,forType:.png))
        precondition(bp.canReadObject(forClasses:[NSImage.self]))
        precondition(bp.data(forType:.png) == data)
        let decoded = NSImage(data:data)!
        precondition(decoded.size.width == 800)
        if CommandLine.arguments.count > 1 {
            try data.write(to:URL(fileURLWithPath:CommandLine.arguments[1]))
        }
        print("Off-screen overlay and isolated PNG pasteboard checks passed", data.count)
    }
}
