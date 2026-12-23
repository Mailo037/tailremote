import Foundation
import os
import XCTest
@testable import TailRemote

final class TailscaleControlTests: XCTestCase {
    /// Scripted stand-in for the Tailscale CLI and app; the real Tailscale is never touched.
    private final class FakeTailscale: @unchecked Sendable {
        private let lock = NSLock()
        private var statuses: [TailscaleStatus]
        private let upSucceeds: Bool
        private let hasApp: Bool
        private(set) var upCount = 0
        private(set) var statusCount = 0
        private(set) var opened: [URL] = []

        init(_ statuses: [TailscaleStatus], upSucceeds: Bool = true, hasApp: Bool = true) {
            self.statuses = statuses
            self.upSucceeds = upSucceeds
            self.hasApp = hasApp
        }

        var environment: TailscaleEnvironment {
            TailscaleEnvironment(
                status: { self.nextStatus() },
                launchApp: { self.hasApp },
                up: { self.runUp() },
                openURL: { self.open($0) },
                sleep: { _ in try await Task.sleep(for: .milliseconds(2)) }
            )
        }

        /// The last scripted status repeats.
        private func nextStatus() -> TailscaleStatus {
            lock.withLock {
                statusCount += 1
                return statuses.count > 1 ? statuses.removeFirst() : statuses[0]
            }
        }
        private func runUp() -> Bool { lock.withLock { upCount += 1; return upSucceeds } }
        private func open(_ url: URL) -> Bool { lock.withLock { opened.append(url); return true } }
    }

    private func status(_ state: TailscaleState, reachable: Bool = true, url: String? = nil) -> TailscaleStatus {
        TailscaleStatus(state: state, authURL: url.flatMap(URL.init(string:)), reachable: reachable)
    }

    func testBackendStateMapping() {
        let expected: [(String, TailscaleState)] = [
            ("Running", .on), ("Starting", .starting), ("Stopped", .off), ("NoState", .off),
            ("NeedsLogin", .signIn), ("NeedsMachineAuth", .unknown), ("", .unknown)
        ]
        for (backend, state) in expected { XCTAssertEqual(TailscaleState(backend: backend), state, backend) }
    }

    func testStatusParsingAcceptsOnlyHTTPSSignInURLs() {
        let login = #"{"BackendState":"NeedsLogin","AuthURL":"https://login.tailscale.com/a/123"}"#
        XCTAssertEqual(TailscaleStatus(json: Data(login.utf8)), status(.signIn, url: "https://login.tailscale.com/a/123"))
        let unsafe = #"{"BackendState":"NeedsLogin","AuthURL":"file:///etc/passwd"}"#
        XCTAssertNil(TailscaleStatus(json: Data(unsafe.utf8)).authURL)
        XCTAssertEqual(TailscaleStatus(json: Data("oops".utf8)).state, .unknown)
        XCTAssertEqual(TailscaleStatus(failure: "failed to connect to local Tailscale service; is Tailscale running?").state, .off)
        XCTAssertEqual(TailscaleStatus(failure: "permission denied").state, .unknown)
    }

    func testPanelStateTexts() {
        let url = "https://mac.example.ts.net:7443"
        func panel(_ state: TailscaleState, turningOn: Bool = false, failed: Bool = false) -> TailscalePanelState {
            TailscalePanelState(state: state, turningOn: turningOn, failed: failed)
        }
        XCTAssertNil(panel(.unknown).stateKey(remoteURL: nil))
        XCTAssertEqual(panel(.unknown).stateKey(remoteURL: url), "ts.on")
        XCTAssertTrue(panel(.unknown).isOn(remoteURL: url))
        XCTAssertFalse(panel(.off).isOn(remoteURL: url))
        XCTAssertFalse(panel(.on).needsAction)
        XCTAssertFalse(panel(.starting).needsAction)
        for (state, button) in [(TailscaleState.off, "ts.turnOn"), (.signIn, "ts.signIn"), (.missing, "ts.install")] {
            XCTAssertTrue(panel(state).needsAction)
            XCTAssertEqual(panel(state).buttonKey, button)
            XCTAssertEqual(panel(state).hintKey, "ts.offHint")
        }
        XCTAssertEqual(panel(.off, turningOn: true).buttonKey, "ts.turningOn")
        XCTAssertEqual(panel(.off, turningOn: true).stateKey(remoteURL: nil), "ts.starting")
        XCTAssertEqual(panel(.off, failed: true).hintKey, "ts.turnOnFailed")
        XCTAssertFalse(panel(.on, failed: true).showsFailure)
    }

    func testTitleBarStatus() {
        func resolve(_ tailscale: Bool, _ lan: Bool, ready: Bool = true, connections: Int = 0) -> HubStatus {
            .resolve(tailscale: tailscale, lan: lan, permissionsReady: ready, connections: connections)
        }
        XCTAssertEqual(resolve(true, false), .ready)
        XCTAssertEqual(resolve(true, true), .ready)
        XCTAssertEqual(resolve(false, true), .lanOnly)
        XCTAssertEqual(resolve(false, false), .offline)
        XCTAssertEqual(resolve(false, true, connections: 2), .connected(2))
        XCTAssertEqual(resolve(true, true, ready: false, connections: 2), .setupNeeded)
    }

    func testTurnOnWaitsForTheServiceThenRunsUpOnce() async {
        let fake = FakeTailscale([status(.off, reachable: false), status(.off), status(.off), status(.starting), status(.on)])
        let outcome = await TailscaleControl.turnOn(fake.environment)
        XCTAssertEqual(outcome, .init(state: .on))
        XCTAssertEqual(fake.upCount, 1)
        XCTAssertEqual(fake.opened, [])
    }

    func testTurnOnOpensTheSignInPage() async {
        let link = "https://login.tailscale.com/a/123"
        let fake = FakeTailscale([status(.signIn), status(.signIn), status(.signIn, url: link)])
        let outcome = await TailscaleControl.turnOn(fake.environment)
        XCTAssertEqual(outcome, .init(state: .signIn, signInOpened: true))
        XCTAssertEqual(fake.opened.map(\.absoluteString), [link])
    }

    func testTurnOnStopsSoonAfterUpFails() async {
        let fake = FakeTailscale([status(.off)], upSucceeds: false, hasApp: false)
        let outcome = await TailscaleControl.turnOn(fake.environment, polls: 5000)
        XCTAssertEqual(outcome, .init(state: .off))
        XCTAssertEqual(fake.upCount, 1)
        XCTAssertLessThan(fake.statusCount, 1000)
    }

    @MainActor
    private func wait(_ condition: () -> Bool) async throws {
        for _ in 0..<1000 where !condition() { try await Task.sleep(for: .milliseconds(5)) }
        XCTAssertTrue(condition())
    }

    @MainActor
    func testControlReportsProgressFailureAndConnection() async throws {
        let failing = TailscaleControl(environment: FakeTailscale([status(.off)], upSucceeds: false).environment)
        failing.probe()
        try await wait { failing.panelState.state == .off }
        failing.activate()
        XCTAssertTrue(failing.panelState.turningOn)
        try await wait { !failing.panelState.turningOn }
        XCTAssertTrue(failing.panelState.showsFailure)

        let working = TailscaleControl(environment: FakeTailscale([status(.off), status(.on)]).environment)
        var connectionChanges = 0
        working.onConnectionChange = { connectionChanges += 1 }
        working.probe()
        try await wait { working.panelState.state == .off }
        working.activate()
        try await wait { working.panelState == TailscalePanelState(state: .on) }
        XCTAssertEqual(connectionChanges, 1)
    }

    @MainActor
    func testCancelStopsTurningOnAndMissingOpensTheDownloadPage() async throws {
        let stuck = TailscaleControl(environment: FakeTailscale([status(.off, reachable: false)]).environment)
        stuck.probe()
        try await wait { stuck.panelState.state == .off }
        stuck.activate()
        stuck.cancel()
        XCTAssertEqual(stuck.panelState, TailscalePanelState(state: .off))

        let fake = FakeTailscale([status(.missing)])
        let missing = TailscaleControl(environment: fake.environment)
        missing.probe()
        try await wait { missing.panelState.state == .missing }
        missing.activate()
        XCTAssertFalse(missing.panelState.turningOn)
        XCTAssertEqual(fake.opened, [TailscaleControl.installURL])
        XCTAssertEqual(fake.upCount, 0)
    }

    func testCommandReturnsOutputAndStopsOnTimeoutAndCancel() async {
        let output = await TailscaleCommand.run("/bin/sh", ["-c", "echo out; echo err >&2; exit 3"], timeout: 10)
        XCTAssertEqual(output?.status, 3)
        XCTAssertEqual(output.map { String(decoding: $0.stdout, as: UTF8.self) }, "out\n")
        XCTAssertEqual(output.map { String(decoding: $0.stderr, as: UTF8.self) }, "err\n")

        let started = Date()
        let timedOut = await TailscaleCommand.run("/bin/sleep", ["30"], timeout: 0.3)
        XCTAssertNil(timedOut)
        let task = Task { await TailscaleCommand.run("/bin/sleep", ["30"], timeout: 30) }
        try? await Task.sleep(for: .milliseconds(200))
        task.cancel()
        let cancelled = await task.value
        XCTAssertNil(cancelled)
        XCTAssertLessThan(Date().timeIntervalSince(started), 10)
    }
}
