import AppKit

@main struct FloatingTests {
    @MainActor static func main(){
        _ = NSApplication.shared
        var entry:[String:Any]=["Label":"local.holdshot.login","RunAtLoad":true,"ProgramArguments":["/usr/bin/open","-g","/Applications/HoldShot.app","--args","--login"]]
        precondition(LoginSupport.matches(entry))
        entry["ProgramArguments"]=["other"]
        precondition(!LoginSupport.matches(entry))
        print("Legacy login identity checks passed")
        let b=FloatingButton()
        let r=NSRect(x:-1200,y:42,width:1200,height:750)
        precondition(FloatingButton.placement(NSPoint(x:-1120,y:-30),in:r,snap:true)==NSPoint(x:-1192,y:50))
        precondition(FloatingButton.placement(NSPoint(x:-300,y:950),in:r,snap:true)==NSPoint(x:-44,y:748))
        b.displayButton(true)
        precondition(b.window?.isVisible==true && b.window?.isKeyWindow==false)
        var actions=[Bool]()
        b.action={b.standby.toggle(); actions.append(b.standby)}
        func mouse(_ type:NSEvent.EventType,_ t:Double)->NSEvent {
            NSEvent.mouseEvent(with:type,location:.zero,modifierFlags:[],timestamp:t,windowNumber:b.window!.windowNumber,context:nil,eventNumber:1,clickCount:1,pressure:1)!
        }
        for t in [0.1,0.54,0.56,1.2] {
            b.mouseDown(with:mouse(.leftMouseDown,10))
            b.mouseUp(with:mouse(.leftMouseUp,10+t))
        }
        precondition(actions==[false,true,false,true])
        precondition(b.accessibilityPerformPress() && !b.standby)
        precondition(b.accessibilityPerformPress() && b.standby)
        b.action=nil
        b.displayButton(false)
        precondition(b.window?.isVisible==false)
        print("Mac floating panel: nonactivating, alternating tap/hold toggles, hide, both edges and negative coordinates passed")
    }
}
