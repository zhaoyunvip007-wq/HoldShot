import AppKit
let dir = URL(fileURLWithPath:CommandLine.arguments[1])
for s in [16,32,128,256,512] {
    for k in 1...2 {
        let n = s*k
        let bitmap = NSBitmapImageRep(bitmapDataPlanes:nil,pixelsWide:n,pixelsHigh:n,bitsPerSample:8,samplesPerPixel:4,hasAlpha:true,isPlanar:false,colorSpaceName:.deviceRGB,bytesPerRow:0,bitsPerPixel:0)!
        NSGraphicsContext.saveGraphicsState()
        let ctx = NSGraphicsContext(bitmapImageRep:bitmap)!
        NSGraphicsContext.current = ctx
        let a = CGFloat(n)/1024
        ctx.cgContext.scaleBy(x:a,y:a)
        let bg = NSBezierPath(roundedRect:CGRect(x:92,y:92,width:840,height:840),xRadius:192,yRadius:192)
        NSGradient(starting:NSColor(srgbRed:0.05,green:0.68,blue:0.55,alpha:1),ending:NSColor(srgbRed:0,green:0.28,blue:0.26,alpha:1))!.draw(in:bg,angle:-70)
        NSColor.white.setStroke()
        ctx.cgContext.translateBy(x:512,y:512)
        for _ in 0..<4 {
            let path = NSBezierPath()
            path.lineCapStyle = .round
            path.lineWidth = 62
            path.move(to:CGPoint(x:90,y:252))
            path.line(to:CGPoint(x:180,y:252))
            path.curve(to:CGPoint(x:252,y:180),controlPoint1:CGPoint(x:224,y:252),controlPoint2:CGPoint(x:252,y:224))
            path.line(to:CGPoint(x:252,y:90))
            path.stroke()
            ctx.cgContext.rotate(by:.pi/2)
        }
        NSColor(srgbRed:1,green:0.87,blue:0.58,alpha:1).setFill()
        NSBezierPath(ovalIn:CGRect(x:-86,y:-86,width:172,height:172)).fill()
        NSGraphicsContext.restoreGraphicsState()
        try! bitmap.representation(using:.png,properties:[:])!.write(to:dir.appendingPathComponent("icon_\(s)x\(s)"+(k==2 ? "@2x":"")+".png"))
    }
}
