import Foundation
import CoreGraphics

// All coordinates are Quartz global display points (origin at top left).
struct HoldGesture {
    enum Phase { case idle, waiting, drawing }
    enum Action: Equatable { case pass, withhold, replay, show, update, cancel, capture(CGRect), record(CGRect) }
    private(set) var phase = Phase.idle
    private(set) var start = CGPoint.zero
    private(set) var position = CGPoint.zero
    private(set) var limit = CGRect.zero
    static let movieDelay = 1.2
    private(set) var movie = false
    private(set) var locked = false
    private var movieDeadline: UInt64 = 0
    private var deadline: UInt64 = 0

    mutating func begin(at p: CGPoint, in bounds: CGRect, now: UInt64, delay: Double) -> Action {
        phase = .waiting
        movie = false
        locked = false
        movieDeadline = now &+ 1_200_000_000
        start = p
        position = p
        limit = bounds
        deadline = now &+ UInt64(delay * 1_000_000_000)
        return .withhold
    }
    // A manual drag starts in movie mode, independent of the hold thresholds.
    mutating func beginRecording(at p: CGPoint, in bounds: CGRect) {
        self = HoldGesture()
        phase = .drawing
        movie = true
        start = p
        position = p
        limit = bounds
    }
    mutating func tick(_ now: UInt64) -> Action {
        guard phase != .idle, !locked, now >= deadline else { return .pass }
        if !movie && now >= movieDeadline {
            movie = true
            phase = .drawing
            return .show
        }
        guard phase == .waiting else { return .pass }
        phase = .drawing
        return .show
    }
    mutating func move(to p: CGPoint, now: UInt64, releasing: Bool = false) -> Action {
        guard phase != .idle else { return .pass }
        let ready = tick(now) == .show
        position = CGPoint(x: min(max(p.x,limit.minX),limit.maxX), y: min(max(p.y,limit.minY),limit.maxY))
        if phase == .waiting {
            if releasing || hypot(p.x - start.x, p.y - start.y) >= 4 {
                phase = .idle
                return .replay
            }
            return .withhold
        }
        if hypot(p.x - start.x, p.y - start.y) >= 4 { locked = true }
        if releasing {
            phase = .idle
            let r = selection
            guard r.width >= 6 && r.height >= 6 else { return .cancel }
            return movie ? .record(r) : .capture(r)
        }
        return ready ? .show : .update
    }
    var selection: CGRect {
        CGRect(x: min(start.x,position.x), y: min(start.y,position.y),
               width: abs(start.x-position.x), height: abs(start.y-position.y)).integral.intersection(limit)
    }
}

func browser(_ id: String) -> Bool {
    let id = id.lowercased()
    return ["com.apple.safari", "com.google.chrome", "com.microsoft.edgemac", "com.brave.browser",
        "com.operasoftware.opera", "com.vivaldi.vivaldi", "org.mozilla.firefox", "company.thebrowser.browser",
        "ai.perplexity.comet", "org.chromium.chromium", "app.zen-browser.zen", "com.duckduckgo.macos.browser",
        "com.openai.atlas", "com.browsercompany.dia", "com.kagi.kagimacOS".lowercased(),
        "com.pushplaylabs.sidekick", "com.tencent.qqbrowser"].contains { id == $0 || id.hasPrefix($0 + ".") }
}

// ScreenCaptureKit can confirm an available display on an explicit recheck.
// Discard the cached result on a later transition to denied.
struct ScreenAccess {
    private var preflight = false
    private var verified = false
    mutating func refresh(_ current:Bool, displaysAvailable:Bool? = nil) -> Bool {
        if preflight && !current { verified = false }
        if let displaysAvailable { verified = displaysAvailable }
        preflight = current
        return preflight || verified
    }
}
