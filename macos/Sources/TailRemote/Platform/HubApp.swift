import AppKit

/// The TailRemote window: the Hub that ships inside this app and runs as its own process.
@MainActor
enum HubApp {
    nonisolated static let bundleID = "com.tailremote.hub"

    /// Receives why the Hub did not open, or nil if it did.
    typealias Opener = @MainActor (URL, @escaping @MainActor (String?) -> Void) -> Void

    /// Nil if the app is incomplete.
    nonisolated static let bundledURL: URL? = {
        let url = Bundle.main.bundleURL.appendingPathComponent("Contents/Helpers/TailRemoteHub.app")
        let executable = url.appendingPathComponent("Contents/MacOS/TailRemoteHub")
        return FileManager.default.isExecutableFile(atPath: executable.path) ? url : nil
    }()

    /// Opens the Hub or brings the open one to the front, and checks that it is still running shortly after.
    static func open(_ url: URL, completion: @escaping @MainActor (String?) -> Void) {
        let config = NSWorkspace.OpenConfiguration()
        config.activates = true
        NSWorkspace.shared.openApplication(at: url, configuration: config) { app, error in
            let failure = app == nil ? error?.localizedDescription ?? "macOS did not start the Hub" : nil
            DispatchQueue.main.asyncAfter(deadline: .now() + (failure == nil ? 1 : 0)) {
                MainActor.assumeIsolated {
                    completion(failure ?? (running.isEmpty ? "The Hub quit right after it started" : nil))
                }
            }
        }
    }

    static func quit() {
        for app in running { app.terminate() }
    }

    private static var running: [NSRunningApplication] {
        NSRunningApplication.runningApplications(withBundleIdentifier: bundleID).filter { !$0.isTerminated }
    }

    nonisolated static func isHub(_ app: NSRunningApplication?) -> Bool {
        isHub(bundleID: app?.bundleIdentifier, executable: app?.executableURL?.lastPathComponent)
    }

    /// Development builds run without a bundle, so the executable name counts too.
    nonisolated static func isHub(bundleID: String?, executable: String?) -> Bool {
        bundleID == Self.bundleID || executable == "TailRemoteHub" || executable == "tailremote-hub"
    }
}
