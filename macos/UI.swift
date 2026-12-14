import SwiftUI

struct SettingsView: View {
    @ObservedObject var wire=bridge
    @ObservedObject var model: Controller
    private var ready: Bool { model.screen }
    private func card<Content:View>(@ViewBuilder _ content: () -> Content) -> some View {
        VStack(spacing:0,content:content)
            .background(Color.white.opacity(0.065),in:RoundedRectangle(cornerRadius:15))
            .shadow(color:.black.opacity(0.055),radius:1,y:1)
    }
    private func row<Content:View>(_ icon:String,_ tint:Color,_ name:String,@ViewBuilder _ control: () -> Content) -> some View {
        HStack(spacing:12) {
            Image(systemName:icon).font(.system(size:19,weight:.medium)).foregroundStyle(tint).frame(width:24)
            Text(name).font(.system(size:15)).lineLimit(1).minimumScaleFactor(0.88)
            Spacer(minLength:3)
            control()
        }.padding(.horizontal,16).frame(height:53)
    }
    private var rule: some View { Divider().padding(.leading,52) }
    private var home: some View {
        VStack(spacing:10) {
            card {
                row("viewfinder.circle",.mint,tr("截图","Screenshot")) {
                    Picker(tr("长按时间","Hold time"),selection:$model.delay) {
                        ForEach([0.3,0.4,0.5,0.7],id:\.self) { d in
                            Text(String(format:"%.1f",d)+tr(" 秒"," s")).tag(d)
                        }
                    }.pickerStyle(.segmented).tint(.blue).labelsHidden().frame(width:model.english ? 206 : 238).id(model.english).disabled(model.active)
                }
                rule
                row("record.circle",.red,tr("录屏","Record")) {
                    Picker(tr("录屏方式","Record mode"),selection:$model.lockWindow) {
                        Text(tr("锁定窗口","Window")).tag(true)
                        Text(tr("屏幕区域","Screen")).tag(false)
                    }.pickerStyle(.segmented).labelsHidden().tint(.blue).frame(width:180)
                        .id(model.english).disabled(model.active)
                        .help(tr("锁定起点所在窗口，或录制屏幕上可见的区域","Lock the original window, or record a visible screen region"))
                    Text(tr("1.2 秒","1.2 s")).foregroundStyle(.secondary)
                }
            }
            card {
                row("waveform",.purple,tr("系统声音和麦克风","System audio & mic")) {
                    if model.denied { Button(tr("授权","Allow"),action:model.openMic).buttonStyle(.link) }
                    Toggle(tr("收音","Audio"),isOn:Binding(get:{model.sound},set:model.changeSound))
                        .labelsHidden().disabled(!model.canChangeAudio)
                }
                rule
                row("folder.fill",.blue,tr("文件","Files")) {
                    Button(tr("图片","Images"),action:model.openShots)
                    Button(tr("录屏","Movies"),action:model.openFolder)
                    Button(tr("收件箱","Inbox")) { bridge.openReceived() }
                }
            }
        }
    }
    private var preferences: some View {
        VStack(spacing:10) {
            card {
                row("rectangle.inset.filled.and.person.filled",.blue,tr("录屏与系统录音","Screen Recording")) {
                    if model.screen { Image(systemName:"checkmark.circle.fill").foregroundStyle(.green) }
                    Button(tr("重新检测","Check again")) { model.checkScreen() }.disabled(model.checkingScreen || model.active)
                }
                rule
                row("app",.blue,"HoldShot " + (Bundle.main.object(forInfoDictionaryKey:"CFBundleShortVersionString") as? String ?? "")) {
                    Button(tr("定位当前应用","Show in Finder"),action:model.revealApplication)
                }
            }
            card {
                row("macwindow",.indigo,tr("手势范围","Use in")) {
                    Picker("Scope",selection:$model.everywhere) {
                        Text(tr("浏览器","Browsers")).tag(false)
                        Text(tr("所有应用","All apps")).tag(true)
                    }.pickerStyle(.segmented).tint(.blue).labelsHidden().frame(width:210).disabled(model.active)
                }
                rule
                row("arrow.clockwise",.secondary,model.state) {
                    Button(tr("重启应用","Relaunch"),action:model.restart).disabled(model.active)
                }
            }
        }
    }
    private func hint(_ label:String,_ body:String) -> some View {
        HStack {
            Text(label).fontWeight(.medium).frame(width:88,alignment:.leading)
            Text(body).foregroundStyle(.secondary)
            Spacer()
        }.padding(.horizontal,18).frame(height:44)
    }
    private var help: some View {
        let d = String(format:"%.1f",model.delay)
        return card {
            hint(tr("选字","Select"),tr("按下后直接拖动。","Drag immediately."))
            Divider()
            hint(tr("截图","Screenshot"),tr("空白处按住 \(d) 秒，见绿色十字后拖动。","Hold \(d) s, then drag on green."))
            Divider()
            hint(tr("录屏","Record"),tr("按住 1.2 秒，出现红色十字后拖动。","Hold 1.2 s, then drag on red."))
            Divider()
            hint(tr("取消","Cancel"),tr("拖回起点松手，或在倒计时内取消。","Drag back or cancel the countdown."))
            Divider()
            hint(tr("查找文件","Find file"),tr("拖动缩略图，或点「定位」查看文件。","Drag the thumbnail or reveal its file."))
        }
    }
    var body: some View {
        VStack(spacing:0) {
            HStack(spacing:8) {
                Image(nsImage:NSApp.applicationIconImage).resizable().frame(width:51,height:51)
                Text(model.page == 1 ? tr("手势帮助","Gestures") : model.page == 2 ? tr("设置","Settings") : "HoldShot")
                    .font(.system(size:22,weight:.semibold))
                Spacer()
                if model.active {
                    Button(model.stopLabel,action:model.stopMovie).tint(.red).disabled(!model.canStop)
                } else if !ready {
                    if model.page == 2 { EmptyView() }
                    else { Button(tr("检测录屏","Check screen access")) { model.checkScreen() }.buttonStyle(.borderedProminent).tint(.blue).disabled(model.checkingScreen) }
                } else if !model.running && !model.paused {
                    Button(tr("重启应用","Relaunch"),action:model.restart)
                } else {
                    Toggle(model.state,isOn:Binding(get:{!model.paused},set:{model.paused = !$0})).foregroundStyle(.secondary)
                }
            }.frame(height:72).padding(.trailing,14)
            HStack(spacing:12) {
                Image(systemName:"cable.connector.horizontal").font(.title2).foregroundStyle(.mint)
                VStack(alignment:.leading,spacing:5){
                    Text(wire.device.isEmpty ? "HoldShot Wire" : "Mac  ⇄  "+wire.device).font(.headline).lineLimit(1)
                    Text(wire.summary+"  ·  "+wire.latency).minimumScaleFactor(0.75).font(.system(size:11,design:.monospaced)).foregroundStyle(.secondary).lineLimit(1)
                }
                Spacer()
                if !wire.paused{
                    Button(wire.peer ? "测速":"配对",action:wire.configure).buttonStyle(.borderedProminent).tint(.mint)
                }
                Toggle("Wire",isOn:Binding(get:{!wire.paused},set:{_ in wire.toggle()})).labelsHidden()
            }.padding(.horizontal,16).frame(height:74).background(Color.mint.opacity(0.10),in:RoundedRectangle(cornerRadius:15)).padding(.bottom,12)
            Group {
                switch model.page {
                case 1: help
                case 2: preferences
                default: home
                }
            }.frame(height:226)
            HStack(spacing:12) {
                Button { model.page = model.page == 1 ? 0 : 1 } label: {
                    Image(systemName:"questionmark.circle").font(.title2)
                }.help(tr("手势帮助","Gestures"))
                Button { model.page = model.page == 2 ? 0 : 2 } label: {
                    Image(systemName:"gearshape").font(.title2)
                }.help(tr("设置与权限","Permissions & settings"))
                Button(model.english ? "中文" : "EN",action:model.language).disabled(model.active)
                    .fontWeight(.medium).foregroundStyle(.blue)
                Spacer()
                if model.page == 0 {
                    if !model.active {
                        Button(tr("截图","Capture"),action:model.selectShot)
                            .fontWeight(.semibold).foregroundStyle(.blue).frame(width:64,height:32)
                    }
                    Button(tr("退出","Quit"),action:model.quit).frame(width:57,height:32)
                        .background(Color.white.opacity(0.065),in:Capsule())
                }
                Button {
                    if model.page == 0 { model.hide() } else { model.page = 0 }
                } label: {
                    Text(model.page == 0 ? tr("收起","Hide") : tr("返回","Back"))
                        .fontWeight(.semibold).foregroundStyle(.black).frame(width:100,height:32)
                        .background(.mint,in:Capsule())
                }
            }.buttonStyle(.plain).padding(.leading,8).frame(height:60)
        }.font(.system(size:14)).toggleStyle(.switch).tint(.green)
            .padding(.top,26).padding(.horizontal,20).frame(width:440,height:474)
            .background(Color(red:0.067,green:0.082,blue:0.106).opacity(0.82)).background(.ultraThinMaterial).preferredColorScheme(.dark).ignoresSafeArea()
    }
}
