import Foundation
import CoreGraphics
@main struct Tests {
    static func main() {
        var g = HoldGesture()
        let start = CGPoint(x:100,y:100)
        func press() { precondition(g.begin(at:start,in:CGRect(x:0,y:0,width:1200,height:800),now:0,delay:0.4) == .withhold) }
        func point(_ x:Int,_ y:Int)->CGPoint { CGPoint(x:x,y:y) }
        press()
        precondition(g.move(to:start,now:80_000_000,releasing:true) == .replay)
        press()
        precondition(g.move(to:point(104,100),now:90_000_000) == .replay)
        precondition(g.move(to:point(130,110),now:600_000_000) == .pass)
        precondition(g.move(to:start,now:900_000_000,releasing:true) == .pass)
        press()
        precondition(g.move(to:point(101,102),now:280_000_000) == .withhold)
        precondition(g.tick(399_999_999) == .pass)
        precondition(g.tick(400_000_000) == .show)
        precondition(g.move(to:point(220,190),now:500_000_000) == .update)
        precondition(g.move(to:point(20,40),now:600_000_000,releasing:true) == .capture(CGRect(x:20,y:40,width:80,height:60)))
        press()
        precondition(g.move(to:start,now:550_000_000,releasing:true) == .cancel)
        press()
        precondition(g.move(to:point(101,400),now:550_000_000,releasing:true) == .cancel)
        press()
        precondition(g.move(to:point(2000,2000),now:500_000_000,releasing:true) == .capture(CGRect(x:100,y:100,width:1100,height:700)))
        precondition(browser("com.google.Chrome") && browser("com.apple.Safari") && !browser("com.apple.finder"))
        press()
        precondition(g.tick(400_000_000) == .show)
        precondition(g.move(to:point(121,101),now:700_000_000) == .update)
        precondition(g.tick(1_200_000_000) == .pass && g.locked && !g.movie)
        precondition(g.move(to:point(190,160),now:4_000_000_000,releasing:true) == .capture(CGRect(x:100,y:100,width:90,height:60)))
        press()
        precondition(g.tick(400_000_000) == .show)
        precondition(g.move(to:point(101,100),now:990_000_000) == .update)
        precondition(g.tick(1_199_999_999) == .pass)
        precondition(g.tick(1_200_000_000) == .show && g.movie)
        precondition(g.move(to:point(80,40),now:1_990_000_000,releasing:true) == .record(CGRect(x:80,y:40,width:20,height:60)))
        press()
        precondition(g.move(to:start,now:2_100_000_000,releasing:true) == .cancel)
        press()
        precondition(g.move(to:point(450,350),now:1_260_000_000) == .show && g.movie)
        precondition(g.move(to:start,now:1_690_000_000,releasing:true) == .cancel)
        for delay in [0.3,0.4,0.5,0.7] {
            _ = g.begin(at:start,in:CGRect(x:0,y:0,width:1200,height:800),now:1,delay:delay)
            precondition(g.tick(1 + UInt64(delay * 1_000_000_000)) == .show && !g.movie)
            precondition(g.tick(1_200_000_001) == .show && g.movie)
        }
        print("Gesture checks passed")
    }
}
