import Cocoa
import Carbon
import Security
private let fm=FileManager.default
private let prefs=UserDefaults.standard
private var key:EventHotKeyRef?
let maxPNG=16*1024*1024
func fits(_ w:Int,_ h:Int)->Bool{
 return w>0 && h>0 && w<=8192 && h<=8192 && w*h<=32000000
}
func validPNG(_ data:Data)->Bool{
 guard data.count>=33,data.count<=maxPNG else{return false}
 let b=Array(data.prefix(24))
 guard Array(b.prefix(16))==[137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82] else{return false}
 func n(_ i:Int)->Int { return b[i..<(i+4)].reduce(0){$0*256+Int($1)} }
 return fits(n(16),n(20))
}
final class Bridge:NSObject,ObservableObject,NetServiceBrowserDelegate,NetServiceDelegate {
 var handler:EventHandlerRef?
 @Published var paused=true
 @Published var summary="未开启"
 @Published var peer=false
 @Published var device=""
 @Published var latency="—"
 var automatic:Bool {prefs.bool(forKey:"wireAuto")}
 var ready:Bool {!paused && peer}
 var browser:NetServiceBrowser?
 var services=[NetService]()
 private let transport=DispatchQueue(label:"HoldShot.Wire",qos:.userInitiated)
 var session:OpaquePointer?
 var generation:UInt64=0
 var address=""
 var reconnectDelay=2.0
 var userPair=false
 private(set) var trusted:Data?
 @Published private(set) var needsUnlock=false
 private var identity:[String:Any] { [kSecClass as String:kSecClassGenericPassword,kSecAttrService as String:"HoldShot.Wire.v4",kSecAttrAccount as String:"Windows"] }
 // Existing Wire items use the Mac file-based login keychain. Background
 // launches must never present an ACL dialog. Leave the keychain, its access
 // rules, and the process's previous interaction setting unchanged.
 private func readKey(_ query:[String:Any],interactive:Bool)->(OSStatus,Data?){
  var previous:DarwinBoolean=false
  if !interactive {
   guard SecKeychainGetUserInteractionAllowed(&previous)==errSecSuccess,
         SecKeychainSetUserInteractionAllowed(false)==errSecSuccess else{
    return (errSecInteractionNotAllowed,nil)
   }
  }
  defer { if !interactive { SecKeychainSetUserInteractionAllowed(previous.boolValue) } }
  var result:CFTypeRef?
  let status=SecItemCopyMatching(query as CFDictionary,&result)
  return (status,result as? Data)
 }
 #if WIRE_WAKE_TEST
 var simulatedShot:((UInt32,Data)->Bool)?
 var simulatedRead:((Bool)->(OSStatus,Data?))?
 #endif
 private func loadKey(interactive:Bool){
  var q=identity;q[kSecReturnData as String]=true
  let result:(OSStatus,Data?)
  #if WIRE_WAKE_TEST
  result=simulatedRead!(interactive)
  #else
  result=readKey(q,interactive:interactive)
  #endif
  if result.0==errSecSuccess,let data=result.1,data.count==32 {
   trusted=data;needsUnlock=false
  }else{
   trusted=nil
   needsUnlock=result.0 != errSecItemNotFound
  }
 }
 func saveKey(_ data:Data)->Bool {
  var q=identity;q[kSecValueData as String]=data;q[kSecAttrAccessible as String]=kSecAttrAccessibleAfterFirstUnlockThisDeviceOnly
  guard SecItemAdd(q as CFDictionary,nil)==errSecSuccess else{return false}
  trusted=data;return true
 }
 func status(_ s:String){summary=s}

 var receipt:NSPanel?
 var receiptFile:URL?
 var receiptData:Data?
 var hideTask:DispatchWorkItem?
 func inbox(_ side:String,_ kind:String="视频")throws->URL{

  var folder=fm.homeDirectoryForCurrentUser
  for segment in ["Exchange","HoldShot",side+" 收件箱",kind]{
   folder=folder.appendingPathComponent(segment,isDirectory:true)
   if !fm.fileExists(atPath:folder.path){try fm.createDirectory(at:folder,withIntermediateDirectories:false)}
   let flags=try folder.resourceValues(forKeys:[.isDirectoryKey,.isSymbolicLinkKey])
   guard flags.isDirectory==true,flags.isSymbolicLink != true else{throw CocoaError(.fileReadNoPermission)}
  }
  return folder
 }
 func saveImage(_ data:Data)throws->URL{
  let fmt=DateFormatter();fmt.locale=Locale(identifier:"en_US_POSIX");fmt.dateFormat="yyyyMMdd-HHmmssSSS"
  let dest=try inbox("Mac","截图").appendingPathComponent("Windows-"+fmt.string(from:Date())+"-"+UUID().uuidString+".png")
  try data.write(to:dest,options:.atomic)
  return dest
 }
 @objc func dismissReceipt(){
  hideTask?.cancel();receipt?.orderOut(nil);receipt=nil;receiptFile=nil;receiptData=nil
 }
 @objc func useReceipt(_ button:NSButton){
  if let file=receiptFile{NSWorkspace.shared.activateFileViewerSelecting([file]);dismissReceipt();return}
  guard let data=receiptData else{return}
  do{receiptFile=try saveImage(data);button.title="查看文件";status("已保存")}catch{status("保存失败")}
 }
 func received(_ image:Data?,_ file:URL?){
  dismissReceipt()
  receiptFile=file;receiptData=image
  if let data=image,UserDefaults.standard.bool(forKey:"saveReceived"){
   do{receiptFile=try saveImage(data)}catch{status("保存失败")}
  }
  guard let area=NSScreen.main?.visibleFrame else{return}
  let panel=NSPanel(contentRect:NSRect(x:area.maxX-424,y:area.maxY-100,width:406,height:66),styleMask:[.borderless,.nonactivatingPanel],backing:.buffered,defer:false)
  panel.level = .floating;panel.isFloatingPanel=true;panel.hidesOnDeactivate=false
  panel.backgroundColor = .clear;panel.hasShadow=true
  let view=NSView(frame:NSRect(x:0,y:0,width:406,height:66));view.wantsLayer=true
  view.layer?.backgroundColor=NSColor(calibratedRed:0.09,green:0.19,blue:0.22,alpha:0.98).cgColor;view.layer?.cornerRadius=13
  let label=NSTextField(labelWithString:image==nil ? "收到 Windows 录屏" : "Windows 截图已复制 · ⌘V")
  label.textColor = .white;label.frame=NSRect(x:16,y:21,width:223,height:23)
  let action=NSButton(title:receiptFile==nil ? "保存截图":"查看文件",target:self,action:#selector(Bridge.useReceipt(_:)))
  action.frame=NSRect(x:234,y:15,width:120,height:34)
  let close=NSButton(title:"×",target:self,action:#selector(Bridge.dismissReceipt))
  close.frame=NSRect(x:353,y:15,width:44,height:34)
  view.addSubview(label);view.addSubview(action);view.addSubview(close)
  panel.contentView=view;receipt=panel;panel.orderFrontRegardless()
  let task=DispatchWorkItem{[weak self,weak panel] in if self?.receipt === panel{self?.dismissReceipt()}}
  hideTask=task;DispatchQueue.main.asyncAfter(deadline:.now()+10,execute:task)
 }
 @objc func saveToggle(_ sender:NSMenuItem){
  let on=sender.state != .on
  UserDefaults.standard.set(on,forKey:"saveReceived");sender.state=on ? .on:.off
 }
 @objc func openReceived(){

  do{NSWorkspace.shared.open(try inbox("Mac","截图").deletingLastPathComponent())}catch{status("无法打开")}
 }
 @objc func openImages(){
  do{NSWorkspace.shared.open(try inbox("Mac","截图"))}catch{status("无法打开")}
 }
 @objc func openInbox(){
  do{NSWorkspace.shared.open(try inbox("Mac"))}catch{status("无法打开")}
 }
 @objc func changeAuto(_ sender:NSMenuItem){
  prefs.set(!automatic,forKey:"wireAuto")
  sender.state=automatic ? .on:.off
 }

 func submit(_ type:Int32,_ data:Data)->Bool {
  guard let session,ready else{status("Wire 未连接");return false}
  let sent=data.withUnsafeBytes{hs_send(session,type,$0.bindMemory(to:UInt8.self).baseAddress,Int32(data.count)) != 0}
  status(sent ? "等待 Windows 确认":"发送队列已满");return sent
 }
 func sendFile(_ file:URL)->Bool {
  guard ready,let a=try? file.resourceValues(forKeys:[.isRegularFileKey,.isSymbolicLinkKey,.fileSizeKey]),a.isRegularFile==true,a.isSymbolicLink==false else{return false}
  if file.pathExtension=="mp4"{return submit(32,Data(file.path.utf8))}
  guard file.pathExtension=="png",(a.fileSize ?? Int.max)<=maxPNG,let data=try? Data(contentsOf:file),validPNG(data) else{return false}
  return sendPNG(data)
 }
 func sendPNG(_ data:Data)->Bool {
  guard let image=NSBitmapImageRep(data:data)?.cgImage else{return false}
  return sendPixels(image)
 }
 // Only a matching authenticated peer acknowledgement completes a screenshot.
 enum Delivery {case accepted, rejected, interrupted}
 private var nextTag:UInt32=0
 private var deliveries=[UInt32:(Delivery)->Void]()
 private(set) var connectionEpoch:UInt64=0
 private func interruptDeliveries(){
  connectionEpoch &+= 1
  let outstanding=deliveries
  deliveries.removeAll()
  for callback in outstanding.values{callback(.interrupted)}
 }
 func sendPixels(_ image:CGImage,completion:((Delivery)->Void)?=nil)->Bool {
  let w=image.width,h=image.height
  guard fits(w,h) else{return false}
  var raw=Data(count:16+w*h*4)
  let drawn=raw.withUnsafeMutableBytes{(p:UnsafeMutableRawBufferPointer)->Bool in
   for (i,v) in [w,h,96,0].enumerated(){p.storeBytes(of:UInt32(v).bigEndian,toByteOffset:i*4,as:UInt32.self)}
   guard let ctx=CGContext(data:p.baseAddress!+16,width:w,height:h,bitsPerComponent:8,bytesPerRow:w*4,space:CGColorSpace(name:CGColorSpace.sRGB)!,bitmapInfo:CGBitmapInfo.byteOrder32Little.rawValue|CGImageAlphaInfo.premultipliedFirst.rawValue) else{return false}
   ctx.draw(image,in:CGRect(x:0,y:0,width:w,height:h));return true
  }
  guard drawn,ready else{return false}
  guard let completion else{return submit(17,raw)}
  repeat { nextTag &+= 1 } while nextTag==0 || deliveries[nextTag] != nil
  let tag=nextTag
  #if WIRE_WAKE_TEST
  let sent=simulatedShot?(tag,raw) ?? false
  #else
  guard let session else{return false}
  let sent=raw.withUnsafeBytes{hs_send_shot(session,$0.bindMemory(to:UInt8.self).baseAddress,Int32(raw.count),tag) != 0}
  #endif
  if sent{deliveries[tag]=completion}
  status(sent ? "等待 Windows 确认":"发送队列已满")
  return sent
 }
 @objc func send(){
  guard ready else{status("Wire 未连接");return}
  let pb=NSPasteboard.general
  if let data=pb.data(forType:.png) ?? pb.data(forType:.tiff){_ = sendPNG(data)}
  else if let s=pb.string(forType:.string),!s.isEmpty,!s.contains("\0"),s.utf8.count<=262144{_ = submit(16,Data(s.utf8))}
  else{status("请复制文字或截图")}
 }
 func handle(_ token:UInt64,_ event:Int32,_ data:Data)->Int32 {
  guard token==generation,!paused else{return 0}
  let text=event==16 || event==33 || event==100 ? String(data:data,encoding:.utf8):nil
  switch event {
  case 100:
   guard userPair else{return 0}
   userPair=false
   let a=NSAlert();a.messageText="HoldShot Wire  ·  "+(text ?? "")
   a.informativeText="仅当 Windows 显示相同的六位码时确认。配对后，对方可写入本机剪贴板并发送录屏。"
   a.addButton(withTitle:"取消");a.addButton(withTitle:"确认配对")
   return a.runModal() == .alertSecondButtonReturn && generation==token ? 1:0
  case 101: return saveKey(data) ? 1:0
  case 102: reconnectDelay=2;peer=true;status("已加密连接")
  case 103: latency=String(format:"%.2f ms",Double(data.reduce(0){$0*256+Int($1)})/1000)
  case 106:
   let median=Double(data.prefix(4).reduce(0){$0*256+Int($1)})/1000
   let tail=Double(data.suffix(4).reduce(0){$0*256+Int($1)})/1000
   latency=String(format:"P50 %.2f · P95 %.2f ms",median,tail)
   status("100 次")
  case 104,105:
   if data.count==4{
    let tag=data.reduce(UInt32(0)){($0 << 8) | UInt32($1)}
    deliveries.removeValue(forKey:tag)?(event==104 ? .accepted:.rejected)
   }
   status(event==104 ? "Windows 已接收":"对端未接收")
  case 16:
   guard let text,!text.isEmpty,!text.contains("\0") else{return 0}
   let pb=NSPasteboard.general;pb.clearContents();return pb.setString(text,forType:.string) ? 1:0
  case 17:
   let w=data.prefix(4).reduce(0){$0*256+Int($1)},h=data.dropFirst(4).prefix(4).reduce(0){$0*256+Int($1)}
   guard fits(w,h),data.count==16+w*h*4,let provider=CGDataProvider(data:data.dropFirst(16) as CFData),
     let image=CGImage(width:w,height:h,bitsPerComponent:8,bitsPerPixel:32,bytesPerRow:w*4,space:CGColorSpace(name:CGColorSpace.sRGB)!,bitmapInfo:CGBitmapInfo(rawValue:CGBitmapInfo.byteOrder32Little.rawValue|CGImageAlphaInfo.premultipliedFirst.rawValue),provider:provider,decode:nil,shouldInterpolate:false,intent:.defaultIntent) else{return 0}
   guard ImagePromise.publish(image) else{return 0}
   if let promise=ImagePromise.latest{
    Task{@MainActor in
     if let png=await promise.png.value,self.generation==token{self.received(png,nil)}
    }
   }
  case 33:guard let text else{return 0};received(nil,URL(fileURLWithPath:text))
  default:return 0
  }
  return 1
 }
 func netServiceBrowser(_ browser:NetServiceBrowser,didFind service:NetService,moreComing:Bool){
  guard browser===self.browser else{return}
  services.append(service);service.delegate=self;service.resolve(withTimeout:6)
 }
 func netServiceBrowser(_ browser:NetServiceBrowser,didRemove service:NetService,moreComing:Bool){
  guard browser===self.browser else{return}
  services.removeAll{$0==service}
  if device==service.name && !peer{address="";device=""}
 }
 func netServiceDidResolveAddress(_ sender:NetService){
  guard !paused,!peer,session==nil,services.contains(where:{$0 === sender}),sender.port==49384 else{return}
  for a in sender.addresses ?? [] {
   var buf=[CChar](repeating:0,count:Int(NI_MAXHOST))
   let valid=a.withUnsafeBytes{p->Bool in
    let addr=p.bindMemory(to:sockaddr.self).baseAddress!
    return addr.pointee.sa_family==AF_INET && getnameinfo(addr,socklen_t(a.count),&buf,socklen_t(buf.count),nil,0,NI_NUMERICHOST)==0
   }
   if valid{
    address=String(cString:buf);device=sender.name
    if trusted != nil{connect()}else{status("发现 Windows · 等待配对")};return
   }
  }
 }
 func connect(){
  guard !paused,session==nil,!address.isEmpty,trusted != nil || userPair,let dir=try? inbox("Mac") else{return}
  generation &+= 1
  let token=generation,ip=address,secret=trusted
  guard let h=hs_new(token,{id,e,p,n in
   let d=n>0 ? Data(bytes:p!,count:Int(n)):Data()
   return DispatchQueue.main.sync{bridge.handle(id,e,d)}
  }) else{status("Wire 初始化失败");return}
  session=h;status("正在连接…")
  let opaque=UInt(bitPattern:h)
  transport.async{
   let handle=OpaquePointer(bitPattern:opaque)!
   if let secret{secret.withUnsafeBytes{hs_run(handle,ip,$0.bindMemory(to:UInt8.self).baseAddress,dir.path)}}
   else{hs_run(handle,ip,nil,dir.path)}
   DispatchQueue.main.async{
    hs_free(OpaquePointer(bitPattern:opaque))
    guard self.generation==token else{return}
    self.interruptDeliveries()
    self.session=nil;self.peer=false;self.userPair=false;self.latency="—";self.status("连接断开")
    if self.trusted != nil{
      DispatchQueue.main.asyncAfter(deadline:.now()+self.reconnectDelay){
       if self.generation==token{self.connect()}
      }
      self.reconnectDelay=min(60,self.reconnectDelay*2)
    }
   }
  }
 }
 // Only explicit clicks can reach the interactive Keychain request.
 private func unlockForAction()->Bool{
  guard needsUnlock else{return true}
  loadKey(interactive:true)
  guard !needsUnlock else{status("点按解锁 Wire");return false}
  startDiscovery()
  return true
 }
 func prepareScreenshot(manual:Bool)->Bool{
  if paused{toggle()}
  guard unlockForAction() else{return false}
  if ready || session != nil{return true}
  if trusted == nil || manual{
   return requestConnection(manual:manual)
  }
  if !address.isEmpty{connect()}
  else if browser==nil{startDiscovery()}
  return true
 }
 @objc func configure(){
  if paused{toggle()}
  if needsUnlock{
   guard unlockForAction(),trusted==nil else{return}
  }
  if peer{if submit(1,Data()){status("测速中…")};return}
  _ = requestConnection(manual:false)
 }
 private func requestConnection(manual:Bool)->Bool{
  guard session==nil else{return true}
  if manual || address.isEmpty{
   let a=NSAlert();a.messageText="Windows IPv4";a.informativeText="请先在 Windows 开启 Wire。也可以等待局域网自动发现。"
   let field=NSTextField(frame:NSRect(x:0,y:0,width:260,height:24));a.accessoryView=field;field.stringValue=address;a.window.initialFirstResponder=field
   a.addButton(withTitle:"连接");a.addButton(withTitle:"取消")
   var addr=in_addr()
   let epoch=connectionEpoch
   guard a.runModal() == .alertFirstButtonReturn,epoch==connectionEpoch,!paused,
         inet_pton(AF_INET,field.stringValue,&addr)==1 else{return false}
   if ready || session != nil{return true}
   address=field.stringValue;device=address
  }
  userPair=trusted==nil;connect();return session != nil
 }
 @objc func forget(){
  let a=NSAlert();a.messageText="解除 Wire 配对？";a.informativeText="也需要在 Windows 端解除配对。";a.addButton(withTitle:"取消");a.addButton(withTitle:"解除")
  guard a.runModal() == .alertSecondButtonReturn else{return}
  stop();SecItemDelete(identity as CFDictionary);trusted=nil;start()
 }
 func start(){
  guard prefs.bool(forKey:"wireEnabled"),paused else{return}
  paused=false
  loadKey(interactive:false)
  startDiscovery()
  setShortcuts(shortcuts)
 }
 private var shortcuts=false
 func setShortcuts(_ enabled:Bool){
  shortcuts=enabled
  if !enabled || paused {
   if let k=key{UnregisterEventHotKey(k);key=nil}
   if let h=handler{RemoveEventHandler(h);handler=nil}
   return
  }
  guard handler==nil else{return}
  #if WIRE_WAKE_TEST
  return
  #else
  var spec=EventTypeSpec(eventClass:OSType(kEventClassKeyboard),eventKind:UInt32(kEventHotKeyPressed))
  let h=InstallEventHandler(GetApplicationEventTarget(),{ _,event,_ in
   guard let event=event else{return OSStatus(eventNotHandledErr)}
   var id=EventHotKeyID(signature:0,id:0)
   guard GetEventParameter(event,EventParamName(kEventParamDirectObject),EventParamType(typeEventHotKeyID),nil,MemoryLayout<EventHotKeyID>.size,nil,&id)==noErr,id.signature==0x434c4950,id.id==1 else{return OSStatus(eventNotHandledErr)}
   DispatchQueue.main.async{bridge.send()}
   return noErr
  },1,&spec,nil,&handler)
  if h==noErr{_ = RegisterEventHotKey(UInt32(kVK_ANSI_S),UInt32(controlKey | optionKey),EventHotKeyID(signature:0x434c4950,id:1),GetApplicationEventTarget(),0,&key)}
  #endif

 }
 private func startDiscovery(){
  guard !paused,!needsUnlock else{status("点按解锁 Wire");return}
  status("搜索局域网…")
  #if !WIRE_WAKE_TEST
  browser=NetServiceBrowser();browser?.delegate=self;browser?.searchForServices(ofType:"_holdshot._tcp.",inDomain:"local.")
  #endif
 }
 // Waking invalidates sockets and Bonjour results, not the user's trust
 // decision. Do not start a new pairing or touch Keychain on this path.
 func resumeAfterWake(){
  guard !paused,!needsUnlock else{return}
  disconnect()
  startDiscovery()
 }
 private func disconnect(){
  interruptDeliveries()
  generation &+= 1;peer=false;userPair=false;latency="—";reconnectDelay=2
  if let session{hs_stop(session)};session=nil
  browser?.stop();browser=nil;services.forEach{$0.stop()};services=[];address="";device=""
 }
 func stop(){
  paused=true
  disconnect()
  trusted=nil;needsUnlock=false
  if let k=key{UnregisterEventHotKey(k);key=nil}
  if let h=handler{RemoveEventHandler(h);handler=nil}

  dismissReceipt();status("未开启")
 }
 @objc func toggle(){
  prefs.set(paused,forKey:"wireEnabled");if paused{start()}else{stop()}
 }
 func appendMenu(_ menu:NSMenu){
  func add(_ s:String,_ sel:Selector,_ checked:Bool=false){
   let entry=NSMenuItem(title:s,action:sel,keyEquivalent:"")
   entry.target=self;entry.state=checked ? .on:.off;menu.addItem(entry)
  }
  menu.addItem(.separator())
  add("跨设备传输 · "+summary,#selector(toggle),!paused)
  if !paused{
   menu.addItem(withTitle:peer ? "Windows 在线":"未检测到 Windows 在线",action:nil,keyEquivalent:"")
   add(key==nil ? "发送剪贴板到 Windows":"发送剪贴板到 Windows    ⌃⌥S",#selector(send))
   add("自动发送截图",#selector(changeAuto(_:)),automatic)
   add("自动保存收到的截图",#selector(saveToggle(_:)),prefs.bool(forKey:"saveReceived"))
   add("打开截图收件夹",#selector(openImages))
   add("打开录屏收件夹",#selector(openInbox))
   add("解除配对…",#selector(forget))
  }
  add(needsUnlock ? tr("解锁 Wire…","Unlock Wire…") : "Wire 配对 / 测速…",#selector(configure))
 }
}
let bridge=Bridge()
