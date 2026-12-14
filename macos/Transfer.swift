import Cocoa
import Carbon
private let fm=FileManager.default
private let prefs=UserDefaults.standard
private let oldShare=UserDefaults(suiteName:"local.mwrelay.desktop")?.string(forKey:"share")
private var server:URL? {
 guard let value=prefs.string(forKey:"relayShare") ?? oldShare,
       let url=URL(string:value),url.scheme=="smb",url.host != nil,url.user==nil,url.password==nil,
       url.pathComponents.count==2,![".","..","/",""].contains(url.lastPathComponent) else{return nil}
 return url
}
private var mountedRoot:URL?
private var root:URL {mountedRoot ?? URL(fileURLWithPath:"/Volumes/.holdshot-disconnected/.clipbridge")}
private func resolveMount(_ server:URL)->URL?{
 let keys:[URLResourceKey]=[.volumeURLForRemountingKey,.volumeIsLocalKey]
 let volumes=fm.mountedVolumeURLs(includingResourceValuesForKeys:keys,options:[]) ?? []
 for v in volumes where v.path.hasPrefix("/Volumes/") {
  guard let info=try? v.resourceValues(forKeys:Set(keys)),info.volumeIsLocal==false,
        let remote=info.volumeURLForRemounting,remote.scheme=="smb",
        remote.host?.lowercased()==server.host?.lowercased(),
        remote.lastPathComponent.lowercased()==server.lastPathComponent.lowercased() else{continue}
  return v.appendingPathComponent(".clipbridge",isDirectory:true)
 }
 return nil
}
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
class Bridge:NSObject {
 var timer:Timer?
 var handler:EventHandlerRef?
 var paused=true
 var summary="未开启"
 var automatic:Bool {prefs.bool(forKey:"autoShot")}
 var runningOld:Bool {!NSRunningApplication.runningApplications(withBundleIdentifier:"local.mwrelay.desktop").isEmpty}
 var ready:Bool {!paused && !runningOld && available()}
 var lastVideo=""
 var nextHeartbeat=Date.distantPast
 var reconnectAt=Date.distantPast
 var reconnectTried=false
 var peer=false
 var waiting:URL?
 var expires=Date.distantPast
 func publish(_ data:Data,_ kind:String)throws{
  if waiting != nil && expires>Date(){throw CocoaError(.fileWriteUnknown)}
  let id=peer ? "HS-Win-"+UUID().uuidString : "toWin"
  let dest=root.appendingPathComponent(id+"."+kind)
  if !peer {
   let other=root.appendingPathComponent(kind=="png" ? "toWin.txt":"toWin.png")
   if fm.fileExists(atPath:other.path){try fm.removeItem(at:other)}
  }
  try data.write(to:dest,options:.atomic)
  waiting=root.appendingPathComponent(id+".ok")
  expires=Date().addingTimeInterval(30)
  status(peer ? "等待 Windows 确认":"未检测到 Windows，等待确认")
 }
 func acknowledge(_ url:URL){
  if url.lastPathComponent.hasPrefix("HS-Mac-"){
   let receipt=url.deletingPathExtension().appendingPathExtension("ok")
   try? Data([49]).write(to:receipt,options:.atomic)
  }
  try? fm.removeItem(at:url)
 }
 func checkReceipt(){
  guard let ack=waiting else{return}
  if ack.lastPathComponent.hasPrefix("HS-Win-") && available() && fm.fileExists(atPath:ack.path){
   status("Windows 已接收");try? fm.removeItem(at:ack);waiting=nil
  }else if Date()>=expires{status("超时，未获确认");waiting=nil}
 }

 var copying=false
 var receipt:NSPanel?
 var receiptFile:URL?
 var receiptData:Data?
 var hideTask:DispatchWorkItem?
 func inbox(_ side:String,_ kind:String="视频")throws->URL{
  guard available() else{throw CocoaError(.fileNoSuchFile)}
  var folder=root.deletingLastPathComponent()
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
  guard available() else{if server==nil{configure()}else{mount()};return}
  do{NSWorkspace.shared.open(try inbox("Mac","截图").deletingLastPathComponent())}catch{status("无法打开")}
 }
 @objc func openImages(){
  do{guard available() else{status("未连接");return};NSWorkspace.shared.open(try inbox("Mac","截图"))}catch{status("无法打开")}
 }
 @objc func openInbox(){
  do{guard available() else{status("未连接");return};NSWorkspace.shared.open(try inbox("Mac"))}catch{status("无法打开")}
 }
 @objc func changeAuto(_ sender:NSMenuItem){
  prefs.set(!automatic,forKey:"autoShot")
  sender.state=automatic ? .on:.off
 }
 func recent(_ url:URL)throws->Bool{
  let v=try url.resourceValues(forKeys:[.isRegularFileKey,.isSymbolicLinkKey,.contentModificationDateKey])
  return v.isRegularFile==true && v.isSymbolicLink != true && abs(v.contentModificationDate?.timeIntervalSinceNow ?? 60)<30
 }
 func accept()throws{
  let folder=try inbox("Mac")
  if let name=try fm.contentsOfDirectory(atPath:folder.path).filter({$0.hasSuffix(".mp4")}).sorted().last,name != lastVideo{
   let video=folder.appendingPathComponent(name)
   if lastVideo != "" || (try? recent(video)) == true {status("收到录屏");received(nil,video)}
   lastVideo=name
  }
 }
 func sendFile(_ file:URL)->Bool{
  let movie=file.pathExtension=="mp4"
  guard ready, (movie ? !copying : file.pathExtension=="png") else{return false}
  do{
   let attributes=try file.resourceValues(forKeys:[.isRegularFileKey,.isSymbolicLinkKey])
   guard attributes.isRegularFile==true,attributes.isSymbolicLink != true else{return false}
   if movie{
    let fmt=DateFormatter();fmt.locale=Locale(identifier:"en_US_POSIX");fmt.timeZone=TimeZone(secondsFromGMT:0);fmt.dateFormat="yyyyMMdd-HHmmssSSS"
    let dst=try inbox("Windows").appendingPathComponent(fmt.string(from:Date())+"-"+UUID().uuidString+".mp4")
    let tmp=dst.appendingPathExtension("part")
    copying=true;status("发送中")
    DispatchQueue.global(qos:.utility).async{
     do{
      try FileManager.default.copyItem(at:file,to:tmp)
      try FileManager.default.moveItem(at:tmp,to:dst)
      DispatchQueue.main.async{self.copying=false;self.status("录屏已投递")}
     }catch{
      try? FileManager.default.removeItem(at:tmp)
      DispatchQueue.main.async{self.copying=false;self.status("发送失败")}
     }
    }
   }else{
    guard (try file.resourceValues(forKeys:[.fileSizeKey]).fileSize ?? Int.max)<=maxPNG else{status("截图过大");return false}
    let bytes=try Data(contentsOf:file)
    guard validPNG(bytes) else{status("图片不支持");return false}
    try publish(bytes,"png")
   }
 
   return true
  }catch{status("发送失败");return false}
 }
 func status(_ s:String){summary=s}
 func available()->Bool {
  var d:ObjCBool=false
  return mountedRoot != nil && fm.fileExists(atPath:root.path,isDirectory:&d) && d.boolValue && (try? root.resourceValues(forKeys:[.isSymbolicLinkKey]).isSymbolicLink)==false
 }
 @objc func send(){
  if paused || runningOld{return}
  guard available() else {status("未连接");return}
  let pb=NSPasteboard.general
  var payload:Data
  var kind="txt"
  if let raw=pb.data(forType:.png) ?? pb.data(forType:.tiff){
   if validPNG(raw){payload=raw}
   else{
    guard let rep=NSBitmapImageRep(data:raw),fits(rep.pixelsWide,rep.pixelsHigh),
          let bytes=rep.representation(using:.png,properties:[:]),validPNG(bytes)
    else{status("图片过大或格式不支持");return}
    payload=bytes
   }
   kind="png"
  }else{
   guard let s=pb.string(forType:.string),!s.isEmpty,!s.contains("\0"),s.utf8.count<=262144 else{status("请复制文字或截图");return}
   payload=Data(s.utf8)
  }
  do{
   try publish(payload,kind)
  }catch{status("发送失败")}
 }
 @objc func tick(){
  guard !paused else{return}
  if runningOld{stop();status("请退出旧版传输程序");return}
  if !available(){
   peer=false
   if let srv=server,Date()>=reconnectAt {
    reconnectAt=Date().addingTimeInterval(8)
    mountedRoot=resolveMount(srv)
    if !available() && !reconnectTried && mountedRoot==nil {
     reconnectTried=true
     NSWorkspace.shared.open(srv)
    }
   }
  }
  checkReceipt()
  guard available() else{status("共享未连接");return}
  reconnectTried=false
  if summary=="共享未连接"{status("共享已连接")}
  if Date()>=nextHeartbeat {
   nextHeartbeat=Date().addingTimeInterval(4)
   try? Data([49]).write(to:root.appendingPathComponent("Mac.live"),options:.atomic)
   let live=root.appendingPathComponent("Windows.live")
   peer=((try? live.resourceValues(forKeys:[.contentModificationDateKey]).contentModificationDate)?.timeIntervalSinceNow ?? -60) > -16
  }
  do{try accept()}catch{status("检查目录权限")}
  guard let list=try? fm.contentsOfDirectory(atPath:root.path) else{status("无法读取共享");return}
  for name in list{
   let modern=name.hasPrefix("HS-Mac-") || name.hasPrefix("HS-Win-")
   if modern && name.hasSuffix(".ok"){
    let f=root.appendingPathComponent(name)
    if let stamp=try? f.resourceValues(forKeys:[.contentModificationDateKey]).contentModificationDate,stamp.timeIntervalSinceNow < -60 {try? fm.removeItem(at:f)}
    continue
   }
   if !(modern && (name.hasSuffix(".png") || name.hasSuffix(".txt"))) && !["toWin.txt","toMac.txt","toWin.png","toMac.png"].contains(name){continue}
   let url=root.appendingPathComponent(name)
   guard let v=try? url.resourceValues(forKeys:[.contentModificationDateKey,.fileSizeKey,.isRegularFileKey,.isSymbolicLinkKey]),v.isRegularFile==true,v.isSymbolicLink != true,let stamp=v.contentModificationDate,let size=v.fileSize else{continue}
   if stamp.timeIntervalSinceNow < -30 || stamp.timeIntervalSinceNow > 10 || size>(name.hasSuffix(".png") ? maxPNG:262144) {try? fm.removeItem(at:url);continue}
   if name.hasPrefix("toWin.") || name.hasPrefix("HS-Win-") || paused {continue}
   if name.hasSuffix(".png"){
    guard let data=try? Data(contentsOf:url),validPNG(data),let rep=NSBitmapImageRep(data:data),
          fits(rep.pixelsWide,rep.pixelsHigh) else{try? fm.removeItem(at:url);status("无效截图");continue}
    let clip=NSPasteboardItem()
    guard clip.setData(data,forType:.png) else{continue}
    if let tiff=rep.tiffRepresentation{clip.setData(tiff,forType:.tiff)}
    NSPasteboard.general.clearContents()
    if NSPasteboard.general.writeObjects([clip]){acknowledge(url);status("已收到截图");received(data,nil)}
    continue
   }
   if let s=try? String(contentsOf:url,encoding:.utf8),!s.isEmpty,!s.contains("\0"){
    let pb=NSPasteboard.general
    pb.clearContents()
    if pb.setString(s,forType:.string){acknowledge(url);status("已收到")}
   }
  }
 }
 func start(){
  guard server != nil, (prefs.object(forKey:"relayEnabled") as? Bool ?? true) else{return}
  guard !runningOld else{status("请退出旧版传输程序");return}
  guard paused else{return}
  paused=false
  mountedRoot=server.flatMap(resolveMount)
  nextHeartbeat = .distantPast;reconnectAt = .distantPast;reconnectTried=false
  var spec=EventTypeSpec(eventClass:OSType(kEventClassKeyboard),eventKind:UInt32(kEventHotKeyPressed))
  let h=InstallEventHandler(GetApplicationEventTarget(),{ _,event,_ in
   guard let event=event else{return OSStatus(eventNotHandledErr)}
   var id=EventHotKeyID(signature:0,id:0)
   guard GetEventParameter(event,EventParamName(kEventParamDirectObject),EventParamType(typeEventHotKeyID),nil,MemoryLayout<EventHotKeyID>.size,nil,&id)==noErr,id.signature==0x434c4950,id.id==1 else{return OSStatus(eventNotHandledErr)}
   DispatchQueue.main.async{bridge.send()}
   return noErr
  },1,&spec,nil,&handler)
  if h==noErr{_ = RegisterEventHotKey(UInt32(kVK_ANSI_S),UInt32(controlKey | optionKey),EventHotKeyID(signature:0x434c4950,id:1),GetApplicationEventTarget(),0,&key)}
  status(available() ? "已连接":"未连接")
  timer=Timer.scheduledTimer(timeInterval:0.85,target:self,selector:#selector(Bridge.tick),userInfo:nil,repeats:true)
 }
 func stop(){
  timer?.invalidate();timer=nil;paused=true
  if let k=key{UnregisterEventHotKey(k);key=nil}
  if let h=handler{RemoveEventHandler(h);handler=nil}
  mountedRoot=nil;peer=false;waiting=nil;dismissReceipt();status("未开启")
 }
 @objc func toggle(){
  prefs.set(paused,forKey:"relayEnabled")
  if paused{if server==nil{configure()}else{start()}}else{stop()}
 }
 @objc func configure(){
  let a=NSAlert();a.messageText="设置可信的 SMB 共享"
  let field=NSTextField(frame:NSRect(x:0,y:0,width:350,height:24))
  field.stringValue=server?.absoluteString ?? "";field.placeholderString="smb://host/share"
  a.accessoryView=field;a.addButton(withTitle:"连接");a.addButton(withTitle:"取消")
  guard a.runModal() == .alertFirstButtonReturn else{return}
  guard let u=URL(string:field.stringValue),u.scheme=="smb",u.user==nil,u.password==nil,u.host != nil,u.pathComponents.count==2,![".","..","/",""].contains(u.lastPathComponent) else{status("地址无效");return}
  stop();prefs.set(u.absoluteString,forKey:"relayShare");prefs.set(true,forKey:"relayEnabled");mount();start()
 }
 @objc func mount(){
  if let url=server{mountedRoot=resolveMount(url);reconnectTried=true;reconnectAt=Date().addingTimeInterval(2);NSWorkspace.shared.open(url)}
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
   add("重新连接共享",#selector(mount))
  }
  add("设置共享…",#selector(configure))
 }
}
let bridge=Bridge()
