import AppKit
import IOKit
import IOKit.pwr_mgt

/// Puts this Mac to sleep or shuts it down. Tests replace these so they do not turn off the Mac.
struct PowerHooks {
    var sleep: @MainActor () -> Void = {
        // The answer has to leave this Mac first.
        DispatchQueue.main.asyncAfter(deadline: .now() + 1.5) {
            let manager = IOPMFindPowerManagement(mach_port_t(MACH_PORT_NULL))
            guard manager != 0 else { return }
            _ = IOPMSleepSystem(manager)
            _ = IOServiceClose(manager)
        }
    }
    var shutDown: @MainActor () throws -> Void = PowerHooks.askLoginWindowToShutDown

    /// The same request as Shut Down in the Apple menu, so open apps can still ask about unsaved work.
    @MainActor
    private static func askLoginWindowToShutDown() throws {
        let eventClass = AEEventClass(0x6165_7674) // 'aevt', kCoreEventClass
        let eventID = AEEventID(0x7368_7574) // 'shut', kAEShutDown
        let target = NSAppleEventDescriptor(bundleIdentifier: "com.apple.loginwindow")
        let permission = AEDeterminePermissionToAutomateTarget(target.aeDesc, eventClass, eventID, false)
        if permission == OSStatus(errAEEventWouldRequireUserConsent) {
            // macOS shows its question on this Mac and waits for the answer.
            DispatchQueue.global(qos: .userInitiated).async {
                let asked = NSAppleEventDescriptor(bundleIdentifier: "com.apple.loginwindow")
                _ = AEDeterminePermissionToAutomateTarget(asked.aeDesc, eventClass, eventID, true)
            }
            throw PlatformError("Allow TailRemote to control loginwindow on this Mac, then try again.", status: 409)
        }
        guard permission == noErr else {
            throw PlatformError(
                "Turn on loginwindow for TailRemote on this Mac in System Settings > Privacy & Security > Automation.",
                status: 409
            )
        }
        let event = NSAppleEventDescriptor(
            eventClass: eventClass, eventID: eventID, targetDescriptor: target,
            returnID: AEReturnID(kAutoGenerateReturnID), transactionID: AETransactionID(kAnyTransactionID)
        )
        _ = try event.sendEvent(options: [.noReply], timeout: 5)
    }
}

extension HostController {
    static let powerActions = ["sleep", "shutdown"]

    func handlePower(_ req: HostRequest) throws -> Any {
        let body = try JSONObject.decode(req.body)
        switch try JSONObject.optString(body, "action") {
        case "sleep": power.sleep()
        case "shutdown": try power.shutDown()
        default: throw PlatformError("Expected sleep or shutdown.", status: 400)
        }
        return ["ok": true]
    }
}
