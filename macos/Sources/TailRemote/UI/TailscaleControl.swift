import AppKit
import os

// Shows whether Tailscale is running on this Mac and turns it on from the share card.

enum TailscaleState: Equatable, Sendable {
    case unknown, missing, off, signIn, starting, on

    /// Maps `BackendState` from `tailscale status --json`.
    init(backend: String) {
        switch backend {
        case "Running": self = .on
        case "Starting": self = .starting
        case "Stopped", "NoState": self = .off
        case "NeedsLogin": self = .signIn
        default: self = .unknown
        }
    }
}

struct TailscaleStatus: Equatable, Sendable {
    var state: TailscaleState = .unknown
    /// Set while a sign-in is waiting for the browser; always https.
    var authURL: URL?
    /// False when the CLI could not reach the Tailscale service.
    var reachable = true

    init(state: TailscaleState = .unknown, authURL: URL? = nil, reachable: Bool = true) {
        self.state = state
        self.authURL = authURL
        self.reachable = reachable
    }

    init(json: Data) {
        guard let dict = try? JSONObject.decode(json), let backend = dict["BackendState"] as? String else {
            self.init()
            return
        }
        let url = (dict["AuthURL"] as? String).flatMap(URL.init(string:))
        self.init(state: TailscaleState(backend: backend), authURL: url?.scheme == "https" ? url : nil)
    }

    /// A failed status call. Only "the service is not running" says anything about the connection.
    init(failure message: String) {
        let text = message.lowercased()
        let stopped = text.contains("failed to connect to local") || text.contains("is tailscale running")
        self.init(state: stopped ? .off : .unknown, reachable: false)
    }
}

/// What the share card and title bar show about Tailscale.
struct TailscalePanelState: Equatable, Sendable {
    var state: TailscaleState = .unknown
    var turningOn = false
    var failed = false

    /// True when Tailscale cannot work until the user acts, so the link and QR code give way to one button.
    var needsAction: Bool {
        turningOn || state == .missing || state == .off || state == .signIn
    }

    var showsFailure: Bool { failed && needsAction && !turningOn }

    /// Before the first probe a working remote URL already proves that Tailscale runs.
    func isOn(remoteURL: String?) -> Bool {
        !turningOn && (state == .on || (state == .unknown && remoteURL != nil))
    }

    func stateKey(remoteURL: String?) -> String? {
        if turningOn { return "ts.starting" }
        switch state {
        case .missing: return "ts.missing"
        case .off: return "ts.off"
        case .signIn: return "ts.signedOut"
        case .starting: return "ts.starting"
        case .on: return "ts.on"
        case .unknown: return remoteURL == nil ? nil : "ts.on"
        }
    }

    var hintKey: String { showsFailure ? "ts.turnOnFailed" : "ts.offHint" }

    var buttonKey: String {
        if turningOn { return "ts.turningOn" }
        switch state {
        case .missing: return "ts.install"
        case .signIn: return "ts.signIn"
        default: return "ts.turnOn"
        }
    }

    var buttonGlyph: HubGlyph {
        if turningOn { return .power }
        switch state {
        case .missing: return .download
        case .signIn: return .signIn
        default: return .power
        }
    }
}

/// Title bar status next to the app name.
enum HubStatus: Equatable {
    case offline, setupNeeded, connected(Int), lanOnly, ready

    static func resolve(tailscale: Bool, lan: Bool, permissionsReady: Bool, connections: Int) -> HubStatus {
        if !tailscale && !lan { return .offline }
        if !permissionsReady { return .setupNeeded }
        if connections > 0 { return .connected(connections) }
        return tailscale ? .ready : .lanOnly
    }

    @MainActor
    func text(_ lang: AppLanguage) -> String {
        switch self {
        case .offline: return lang.t("status.offline")
        case .setupNeeded: return lang.t("status.setupNeeded")
        case .connected(let count): return lang.t("status.connected", ["count": "\(count)"])
        case .lanOnly: return lang.t("status.lanOnly")
        case .ready: return lang.t("status.ready")
        }
    }
}

/// Everything `TailscaleControl` needs from the system, replaceable in tests.
struct TailscaleEnvironment: Sendable {
    var status: @Sendable () async -> TailscaleStatus
    /// Opens the Tailscale app if it is installed but not running. Returns whether an app is installed.
    var launchApp: @Sendable () async -> Bool
    /// Runs `tailscale up` without flags, so no setting changes. Returns whether it succeeded.
    var up: @Sendable () async -> Bool
    var openURL: @MainActor @Sendable (URL) -> Bool
    var sleep: @Sendable (Duration) async throws -> Void = { try await Task.sleep(for: $0) }

    static let live = TailscaleEnvironment(
        status: { await TailscaleCommand.status() },
        launchApp: { await TailscaleCommand.launchApp() },
        up: { await TailscaleCommand.up() },
        openURL: { NSWorkspace.shared.open($0) }
    )
}

@MainActor
final class TailscaleControl {
    static let installURL = URL(string: "https://tailscale.com/download/mac")!
    private static let probeInterval: TimeInterval = 5

    struct TurnOnOutcome: Equatable, Sendable {
        var state: TailscaleState = .unknown
        var signInOpened = false
    }

    var onChange: (() -> Void)?
    /// Called when Tailscale came on or went away, so the host can sync its address and devices.
    var onConnectionChange: (() -> Void)?

    private(set) var panelState = TailscalePanelState() {
        didSet { if panelState != oldValue { onChange?() } }
    }

    private let environment: TailscaleEnvironment
    private var probeTask: Task<Void, Never>?
    private var turnOnTask: Task<Void, Never>?
    private var lastProbe: Date = .distantPast
    private var generation: UInt64 = 0

    init(environment: TailscaleEnvironment = .live) {
        self.environment = environment
    }

    deinit {
        probeTask?.cancel()
        turnOnTask?.cancel()
    }

    /// Reads the current state in the background. Calls closer together than the probe interval are ignored.
    func probe(force: Bool = false) {
        guard !panelState.turningOn, probeTask == nil,
              force || Date().timeIntervalSince(lastProbe) >= Self.probeInterval else { return }
        lastProbe = Date()
        let current = generation
        let environment = self.environment
        probeTask = Task { [weak self] in
            let status = await environment.status()
            guard let self, self.generation == current else { return }
            self.probeTask = nil
            self.apply(probed: status.state)
        }
    }

    private func apply(probed next: TailscaleState) {
        // A single failed status call says nothing about the connection; keep the last known state.
        guard next != .unknown, next != panelState.state else { return }
        let previous = panelState.state
        var updated = panelState
        updated.state = next
        if next == .on { updated.failed = false }
        panelState = updated
        if previous != .unknown, (previous == .on) != (next == .on) { onConnectionChange?() }
    }

    /// Runs the action of the share card's button: turn on, sign in, or open the download page.
    func activate() {
        guard !panelState.turningOn else { return }
        if panelState.state == .missing {
            _ = environment.openURL(Self.installURL)
            return
        }
        cancelTasks()
        let current = generation
        panelState = TailscalePanelState(state: panelState.state, turningOn: true)
        let environment = self.environment
        turnOnTask = Task { [weak self] in
            let outcome = await Self.turnOn(environment)
            guard let self, self.generation == current else { return }
            self.turnOnTask = nil
            self.finish(outcome)
        }
    }

    private func finish(_ outcome: TurnOnOutcome) {
        let state = outcome.state == .unknown ? panelState.state : outcome.state
        panelState = TailscalePanelState(state: state, failed: state != .on && !outcome.signInOpened)
        if state == .on { onConnectionChange?() }
    }

    /// Stops running commands when the window goes away.
    func cancel() {
        cancelTasks()
        if panelState.turningOn {
            panelState = TailscalePanelState(state: panelState.state)
        }
    }

    private func cancelTasks() {
        generation &+= 1
        probeTask?.cancel()
        probeTask = nil
        turnOnTask?.cancel()
        turnOnTask = nil
    }

    #if !TAILREMOTE_RELEASE_APP || TAILREMOTE_UI_TEST
    func setPanelStateForTesting(_ state: TailscalePanelState) {
        cancelTasks()
        panelState = state
    }
    #endif

    /// Never changes Tailscale settings: opens the app if needed and runs a plain `tailscale up`.
    nonisolated static func turnOn(_ environment: TailscaleEnvironment, polls: Int = 75) async -> TurnOnOutcome {
        var outcome = TurnOnOutcome()
        let hasApp = await environment.launchApp()
        let upFailed = OSAllocatedUnfairLock(initialState: false)
        var upTask: Task<Void, Never>?
        defer { upTask?.cancel() }
        var pollsAfterFailure = 0

        for _ in 0..<polls {
            if Task.isCancelled { return outcome }
            let status = await environment.status()
            outcome.state = status.state
            if status.state == .on || status.state == .missing { return outcome }
            if status.state == .signIn, let url = status.authURL {
                outcome.signInOpened = await environment.openURL(url)
                return outcome
            }
            if upTask == nil {
                // A freshly opened app needs a moment before its service accepts commands.
                if status.state == .off || status.state == .signIn, status.reachable || !hasApp {
                    // Runs alongside the polling: while signed out it blocks, and the sign-in URL shows up in status.
                    upTask = Task {
                        if !(await environment.up()) { upFailed.withLock { $0 = true } }
                    }
                }
            } else if upFailed.withLock({ $0 }) {
                pollsAfterFailure += 1
                if pollsAfterFailure >= 5 { return outcome }
            }
            try? await environment.sleep(.milliseconds(400))
        }
        return outcome
    }
}

/// Runs the Tailscale CLI with a timeout and task cancellation.
enum TailscaleCommand {
    static let appBundleIDs = ["io.tailscale.ipn.macos", "io.tailscale.ipn.macsys"]

    struct Output: Sendable {
        let status: Int32
        let stdout: Data
        let stderr: Data
    }

    @MainActor
    private static func appURL() -> URL? {
        appBundleIDs.lazy.compactMap { NSWorkspace.shared.urlForApplication(withBundleIdentifier: $0) }.first
    }

    @MainActor
    private static func isAppRunning() -> Bool {
        appBundleIDs.contains { !NSRunningApplication.runningApplications(withBundleIdentifier: $0).isEmpty }
    }

    static func status() async -> TailscaleStatus {
        let hasApp = await appURL() != nil
        let hasCLI = TSAccess.defaultCandidatePaths.contains { FileManager.default.isExecutableFile(atPath: $0) }
        guard hasApp || hasCLI else { return TailscaleStatus(state: .missing, reachable: false) }
        guard let cli = await executable() else {
            let stopped = hasApp ? !(await isAppRunning()) : false
            return TailscaleStatus(state: stopped ? .off : .unknown, reachable: false)
        }
        guard let output = await run(cli, ["status", "--json", "--peers=false"], timeout: 5) else {
            return TailscaleStatus(reachable: false)
        }
        return output.status == 0
            ? TailscaleStatus(json: output.stdout)
            : TailscaleStatus(failure: String(decoding: output.stderr + output.stdout, as: UTF8.self))
    }

    static func up() async -> Bool {
        guard let cli = await executable() else { return false }
        return await run(cli, ["up"], timeout: 30)?.status == 0
    }

    @MainActor
    static func launchApp() async -> Bool {
        guard let url = appURL() else { return false }
        if !isAppRunning() {
            let config = NSWorkspace.OpenConfiguration()
            config.activates = false
            _ = try? await NSWorkspace.shared.openApplication(at: url, configuration: config)
        }
        return true
    }

    private static func executable() async -> String? {
        await Task.detached(priority: .utility) { try? TSAccess.cachedExecutable() }.value
    }

    static func run(_ executable: String, _ arguments: [String], timeout: TimeInterval) async -> Output? {
        let running = RunningProcess()
        return await withTaskCancellationHandler {
            await withCheckedContinuation { continuation in
                DispatchQueue.global(qos: .userInitiated).async {
                    continuation.resume(returning: runBlocking(executable, arguments, timeout: timeout, running: running))
                }
            }
        } onCancel: {
            running.stop()
        }
    }

    private static func runBlocking(
        _ executable: String,
        _ arguments: [String],
        timeout: TimeInterval,
        running: RunningProcess
    ) -> Output? {
        let process = Process()
        process.executableURL = URL(fileURLWithPath: executable)
        process.arguments = arguments
        // Tailscale.app uses TERM to select its CLI when invoked by a GUI app.
        var environment = ProcessInfo.processInfo.environment
        environment["TERM"] = "dumb"
        process.environment = environment
        process.standardInput = FileHandle.nullDevice
        let stdout = Pipe()
        let stderr = Pipe()
        process.standardOutput = stdout
        process.standardError = stderr
        let exited = DispatchSemaphore(value: 0)
        process.terminationHandler = { _ in exited.signal() }
        guard running.start(process) else { return nil }

        let readers = DispatchGroup()
        let buffers = OSAllocatedUnfairLock(initialState: (out: Data(), err: Data()))
        DispatchQueue.global(qos: .userInitiated).async(group: readers) {
            let data = stdout.fileHandleForReading.readDataToEndOfFile()
            buffers.withLock { $0.out = data }
        }
        DispatchQueue.global(qos: .userInitiated).async(group: readers) {
            let data = stderr.fileHandleForReading.readDataToEndOfFile()
            buffers.withLock { $0.err = data }
        }

        if exited.wait(timeout: .now() + timeout) == .timedOut {
            running.stop()
            if exited.wait(timeout: .now() + 1) == .timedOut {
                kill(process.processIdentifier, SIGKILL)
            }
            return nil
        }
        guard !running.isStopped else { return nil }
        _ = readers.wait(timeout: .now() + 2)
        let data = buffers.withLock { $0 }
        return Output(status: process.terminationStatus, stdout: data.out, stderr: data.err)
    }

    private final class RunningProcess: @unchecked Sendable {
        private let lock = NSLock()
        private var process: Process?
        private var stopped = false

        var isStopped: Bool { lock.withLock { stopped } }

        func start(_ process: Process) -> Bool {
            lock.withLock {
                guard !stopped, (try? process.run()) != nil else { return false }
                self.process = process
                return true
            }
        }

        func stop() {
            lock.withLock {
                stopped = true
                if let process, process.isRunning { process.terminate() }
            }
        }
    }
}
