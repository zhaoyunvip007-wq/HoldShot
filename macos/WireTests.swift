import AppKit
@main struct WireTests {
 @MainActor static func main() throws {
  _ = NSApplication.shared
  let ctx=CGContext(data:nil,width:1920,height:1080,bitsPerComponent:8,bytesPerRow:0,space:CGColorSpaceCreateDeviceRGB(),bitmapInfo:CGImageAlphaInfo.premultipliedLast.rawValue)!
  ctx.setFillColor(NSColor.green.cgColor);ctx.fill(CGRect(x:0,y:0,width:1920,height:1080))
  let image=ctx.makeImage()!,pb=NSPasteboard.withUniqueName()
  defer{pb.releaseGlobally()}
  var times=[Double]()
  for _ in 0..<100{
   let t=DispatchTime.now().uptimeNanoseconds
   let part=image.cropping(to:CGRect(x:4,y:5,width:320,height:200))!
   precondition(ImagePromise.publish(part,to:pb))
   times.append(Double(DispatchTime.now().uptimeNanoseconds-t)/1e6)
   let d=pb.data(forType:.png)!
   precondition(validPNG(d) && NSBitmapImageRep(data:d)?.pixelsWide==320)
  }
  times.sort();print("isolated pasteboard crop + promise ms",times[49],times[94])
  let path=FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
  try Data([1]).write(to:path);defer{try? FileManager.default.removeItem(at:path)}
  ShotCard.show(image,path,on:NSScreen.main!,"Test")
  precondition(ShotCard.current?.contentView?.subviews.compactMap{$0 as? NSButton}.count==6)
  ShotCard.current?.orderOut(nil)
 }
}
