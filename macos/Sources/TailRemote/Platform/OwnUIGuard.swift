import AppKit
import CoreGraphics

/// Keeps remote viewers from operating TailRemote itself, where they could change their own access.
@MainActor
enum OwnUIGuard {
    /// With a point in global CG coordinates, checks the window a click there would hit.
    /// Without one, checks whether TailRemote has the keyboard.
    static func blocks(_ point: CGPoint?) -> Bool {
        guard let point else { return ownsKeyboard }
        // AppKit measures from the bottom of the main display, CoreGraphics from its top.
        let cocoa = NSPoint(x: point.x, y: CGDisplayBounds(CGMainDisplayID()).height - point.y)
        let number = NSWindow.windowNumber(at: cocoa, belowWindowWithWindowNumber: 0)
        guard number > 0,
              let info = CGWindowListCopyWindowInfo([.optionIncludingWindow], CGWindowID(number)) as? [[String: Any]],
              let owner = info.first?[kCGWindowOwnerPID as String] as? Int32 else { return false }
        return owner == getpid()
    }

    private static var ownsKeyboard: Bool {
        // The menu bar menu takes keys without making the app active.
        if RunLoop.main.currentMode == .eventTracking { return true }
        guard NSApplication.shared.isActive, NSApplication.shared.keyWindow != nil else { return false }
        // The lock screen has the keyboard then, whatever app was active before.
        let session = CGSessionCopyCurrentDictionary() as? [String: Any]
        return session?["CGSSessionScreenIsLocked"] as? Bool != true
    }
}
