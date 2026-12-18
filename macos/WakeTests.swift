import Cocoa

// The test bridge cannot reach the real keychain, register a global hotkey,
// use a live network service or send clipboard contents.
@main struct WakeTests {
 @MainActor static func main(){
  UserDefaults.standard.register(defaults:["wireEnabled":true])
  let b=Bridge()
  let synthetic=Data(repeating:1,count:32)
  var calls=[Bool]()
  var result:(OSStatus,Data?)=(errSecSuccess,synthetic)
  b.simulatedRead={interactive in calls.append(interactive);return result}
  b.start()
  precondition(b.trusted==synthetic && !b.needsUnlock && calls==[false])
  for _ in 0..<100 {
   let old=b.generation
   b.address="192.0.2.1";b.peer=true;b.userPair=true
   b.resumeAfterWake()
   precondition(b.trusted==synthetic && !b.paused && !b.userPair && !b.peer && b.address.isEmpty)
   precondition(b.generation==old+1 && b.handle(old,102,Data())==0)
  }
  b.stop()
  b.resumeAfterWake()
  precondition(b.trusted==nil && b.paused && calls==[false])
  result=(errSecInteractionNotAllowed,nil)
  b.start()
  for _ in 0..<100 {b.resumeAfterWake()}
  precondition(b.needsUnlock && calls==[false,false])
  result=(errSecUserCanceled,nil)
  b.configure()
  b.resumeAfterWake()
  precondition(b.needsUnlock && calls==[false,false,true])
  result=(errSecSuccess,synthetic)
  b.configure()
  b.resumeAfterWake()
  precondition(!b.needsUnlock && b.trusted==synthetic && calls==[false,false,true,true])
  b.stop()
  result=(errSecItemNotFound,nil)
  b.start();b.resumeAfterWake()
  precondition(!b.needsUnlock && b.trusted==nil && !b.userPair && calls==[false,false,true,true,false])
  b.stop()
  testShotCard()
  print("204 simulated wakes: no keychain reads. Pause, deny, retry, cancellation, stale sessions and unpaired state passed.")
 }
 @MainActor static func testShotCard(){
  _ = NSApplication.shared
  let ctx=CGContext(data:nil,width:32,height:20,bitsPerComponent:8,bytesPerRow:0,space:CGColorSpaceCreateDeviceRGB(),bitmapInfo:CGImageAlphaInfo.premultipliedLast.rawValue)!
  let screenshot=ctx.makeImage()!
  let fake=URL(fileURLWithPath:"/nonexistent/never-read.png")
  func tick(){RunLoop.main.run(until:Date(timeIntervalSinceNow:0.04))}
  func card()->NSButton{
   ShotCard.show(screenshot,fake,on:NSScreen.main!,"test")
   return ShotCard.current!.contentView!.subviews.compactMap{$0 as? NSButton}.first{$0.tag==0}!
  }
  func click(_ button:NSButton){button.performClick(nil);tick()}
  var unlock=false,reads=[Bool](),sent=[UInt32]()
  bridge.simulatedRead={interactive in
   reads.append(interactive)
   return unlock && interactive ? (errSecSuccess,Data(repeating:2,count:32)):(errSecInteractionNotAllowed,nil)
  }
  bridge.simulatedShot={tag,raw in
   precondition(raw.count==16+32*20*4)
   sent.append(tag);return true
  }
  bridge.start()
  let send=card()
  precondition(send.isEnabled && reads==[false])
  click(send)
  precondition(send.isEnabled && sent.isEmpty && reads==[false,true])
  unlock=true;click(send)
  precondition(sent.isEmpty && reads==[false,true,true])
  let epoch=bridge.generation
  _=bridge.handle(epoch,102,Data());tick()
  precondition(!send.isEnabled && sent.count==1)
  _=bridge.handle(epoch,104,Data());tick()
  precondition(send.title==tr("发送中…","Sending…"))
  func receipt(_ n:UInt32)->Data{withUnsafeBytes(of:n.bigEndian){Data($0)}}
  _=bridge.handle(epoch,105,receipt(sent[0]));tick()
  precondition(send.isEnabled)
  click(send);precondition(sent.count==2)
  _=bridge.handle(epoch,104,receipt(sent[0]));tick()
  precondition(send.title==tr("发送中…","Sending…"))
  _=bridge.handle(epoch,104,receipt(sent[1]));tick()
  precondition(send.title==tr("Windows 已接收","Received by Windows") && !send.isEnabled)
  let next=card();click(next);precondition(sent.count==3)
  bridge.resumeAfterWake();tick()
  precondition(next.isEnabled && reads.count==3)
  click(next);click(next)
  _=bridge.handle(bridge.generation,102,Data());tick()
  precondition(sent.count==3 && next.title==tr("发送到 Windows","Send to Windows"))
  bridge.resumeAfterWake();tick()
  click(next)
  let replacement=card()
  _=bridge.handle(bridge.generation,102,Data());tick()
  precondition(replacement.isEnabled && sent.count==3)
  bridge.stop();ShotCard.current?.orderOut(nil);ShotCard.current=nil
  print("ShotCard: locked, cancelled, unlock + reconnect, send, unrelated receipt, reject, retry, confirm, wake, cancel and replacement passed")
 }
}
