import CTailRTC
import Foundation
import ServiceManagement
import XCTest
@testable import TailRemote

final class HubRoutesTests: XCTestCase {
    private let key = String(repeating: "a", count: 32)

    @MainActor
    private func post(_ host: HostController, _ path: String, _ body: [String: Any], local: Bool = true) async throws
        -> (status: Int, json: [String: Any]) {
        let response = await host.handle(HostRequest(
            method: "POST", path: path, body: try JSONSerialization.data(withJSONObject: body),
            local: local, direct: false, directToken: nil,
            clientIP: local ? "127.0.0.1" : "100.64.0.2", hostHeader: "127.0.0.1:17581", viewerKey: local ? "" : key
        ))
        let json = try JSONSerialization.jsonObject(with: response.body) as? [String: Any]
        return (response.status, json ?? [:])
    }

    @MainActor
    private func addViewer(_ host: HostController, address: String) throws -> UInt64 {
        let request = HostRequest(
            method: "POST", path: "/api/access/request", body: Data(), local: false, direct: false,
            directToken: nil, clientIP: address, hostHeader: "mac.ts.net:7443", viewerKey: key
        )
        return try XCTUnwrap(host.viewer(for: request, create: true)?.id)
    }

    @MainActor
    func testHubRoutesAreLocalOnlyEvenForControllers() async throws {
        let host = HostController()
        host.viewerAccess.mode = TR_CONTROL
        var called = false
        host.requestPermission = { _ in called = true; return true }
        host.onOpenPeer = { _, _ in called = true }
        host.services.setLaunchAtLogin = { _ in called = true }
        _ = try addViewer(host, address: "100.64.0.2")
        for (path, body) in [
            ("/api/access", ["mode": "ask"]), ("/api/settings", ["launchAtLogin": true]),
            ("/api/permissions", ["request": "screen"]), ("/api/peers/open", ["id": "peer-1"])
        ] as [(String, [String: Any])] {
            let reply = try await post(host, path, body, local: false)
            XCTAssertEqual(reply.status, 403, path)
        }
        XCTAssertFalse(called)
        XCTAssertEqual(host.viewerMode, "control")
    }

    @MainActor
    func testPowerNeedsFullControl() async throws {
        let host = HostController()
        var calls: [String] = []
        host.power.sleep = { calls.append("sleep") }
        host.power.shutDown = { calls.append("shutdown") }
        for mode in [TR_ASK, TR_VIEW] {
            host.viewerAccess = tr_access()
            host.viewerAccess.mode = mode
            _ = try addViewer(host, address: "100.64.0.2")
            let refused = try await post(host, "/api/power", ["action": "sleep"], local: false)
            XCTAssertEqual(refused.status, 403)
        }
        XCTAssertEqual(calls, [])
        host.viewerAccess = tr_access()
        host.viewerAccess.mode = TR_CONTROL
        _ = try addViewer(host, address: "100.64.0.2")
        for (action, status) in [("sleep", 200), ("shutdown", 200), ("restart", 400)] {
            let reply = try await post(host, "/api/power", ["action": action], local: false)
            XCTAssertEqual(reply.status, status, action)
        }
        XCTAssertEqual(calls, ["sleep", "shutdown"])
    }

    @MainActor
    func testSystemInfoAndStayAwakeNeedFullControl() async throws {
        let host = HostController()
        var awake = false
        host.systemHooks.read = { ["os": "macOS 15.0.0"] }
        host.systemHooks.isAwake = { awake }
        host.systemHooks.setAwake = { awake = $0 }
        func info() async throws -> (status: Int, json: [String: Any]) {
            let response = await host.handle(HostRequest(
                method: "GET", path: "/api/system", body: Data(), local: false, direct: false, directToken: nil,
                clientIP: "100.64.0.2", hostHeader: "127.0.0.1:17581", viewerKey: key
            ))
            let json = try JSONSerialization.jsonObject(with: response.body) as? [String: Any]
            return (response.status, json ?? [:])
        }
        host.viewerAccess = tr_access()
        host.viewerAccess.mode = TR_VIEW
        _ = try addViewer(host, address: "100.64.0.2")
        for path in ["/api/awake", "/api/tailscale/update"] {
            let refused = try await post(host, path, ["on": true], local: false)
            XCTAssertEqual(refused.status, 403, path)
        }
        let hidden = try await info()
        XCTAssertEqual(hidden.status, 403)
        XCTAssertFalse(awake)

        host.viewerAccess = tr_access()
        host.viewerAccess.mode = TR_CONTROL
        _ = try addViewer(host, address: "100.64.0.2")
        for (body, status) in [(["on": true], 200), ([:], 400), (["on": "yes"], 400)] as [([String: Any], Int)] {
            let reply = try await post(host, "/api/awake", body, local: false)
            XCTAssertEqual(reply.status, status)
        }
        let shown = try await info()
        XCTAssertEqual(shown.status, 200)
        XCTAssertEqual(shown.json["os"] as? String, "macOS 15.0.0")
        XCTAssertEqual(shown.json["awake"] as? Bool, true)
        let update = try await post(host, "/api/tailscale/update", [:], local: false)
        XCTAssertEqual(update.status, 409)
    }

    @MainActor
    func testAccessChanges() async throws {
        let defaults = UserDefaults.standard
        let savedMode = defaults.string(forKey: "ViewerAccess")
        let savedBlocked = defaults.array(forKey: "BlockedDevices")
        defer {
            defaults.set(savedMode, forKey: "ViewerAccess")
            defaults.set(savedBlocked, forKey: "BlockedDevices")
        }
        let host = HostController()
        host.viewerAccess = tr_access()

        var reply = try await post(host, "/api/access", ["mode": "ask"])
        XCTAssertEqual(reply.status, 200)
        XCTAssertEqual(host.viewerMode, "ask")
        for body in [["mode": "denied"], ["mode": "root"], ["unblock": "100.64.0.9"], [:]] as [[String: Any]] {
            reply = try await post(host, "/api/access", body)
            XCTAssertEqual(reply.status, 400, "\(body)")
        }

        let id = try addViewer(host, address: "100.64.0.78")
        XCTAssertEqual(host.localAccessPayload()["accessMode"] as? String, "ask")
        let row = try XCTUnwrap((host.localAccessPayload()["viewers"] as? [[String: Any]])?.first)
        XCTAssertEqual(row["id"] as? UInt64, id)
        XCTAssertEqual(row["role"] as? String, "ask")
        XCTAssertEqual(row["address"] as? String, "100.64.0.78")

        reply = try await post(host, "/api/access", ["id": id, "role": "view"])
        XCTAssertEqual(reply.status, 200)
        XCTAssertEqual(host.viewerRows.first?.role, "view")
        reply = try await post(host, "/api/access", ["id": id, "role": "root"])
        XCTAssertEqual(reply.status, 400)
        reply = try await post(host, "/api/access", ["id": id + 1, "role": "control"])
        XCTAssertEqual(reply.status, 400)

        reply = try await post(host, "/api/access", ["id": id, "role": "blocked"])
        XCTAssertEqual(reply.status, 200)
        XCTAssertEqual(host.localAccessPayload()["blocked"] as? [String], ["100.64.0.78"])
        XCTAssertTrue(host.viewerRows.isEmpty)
        reply = try await post(host, "/api/access", ["unblock": "100.64.0.78"])
        XCTAssertEqual(reply.status, 200)
        XCTAssertTrue(host.blockedDevices.isEmpty)
    }

    @MainActor
    func testSettings() async throws {
        let host = HostController()
        var status = SMAppService.Status.notRegistered
        var openedSettings = 0
        host.services.launchAtLoginStatus = { status }
        host.services.setLaunchAtLogin = { status = $0 ? .enabled : .notRegistered }
        host.services.openLoginItemsSettings = { openedSettings += 1 }

        var reply = try await post(host, "/api/settings", ["launchAtLogin": true])
        XCTAssertEqual(reply.status, 200)
        XCTAssertEqual(reply.json["launchAtLogin"] as? Bool, true)
        reply = try await post(host, "/api/settings", ["launchAtLogin": false])
        XCTAssertEqual(reply.json["launchAtLogin"] as? Bool, false)
        XCTAssertEqual(openedSettings, 0)

        host.services.lockScreenStatus = { .requiresApproval }
        host.services.setLockScreen = { _ in throw PlatformError("Operation not permitted", status: 500) }
        reply = try await post(host, "/api/settings", ["remoteUnlock": true])
        XCTAssertEqual(reply.status, 200)
        XCTAssertEqual(reply.json["needsApproval"] as? Bool, true)
        XCTAssertEqual(reply.json["remoteUnlock"] as? Bool, false)
        XCTAssertEqual(openedSettings, 1)

        host.services.lockScreenStatus = { .notFound }
        reply = try await post(host, "/api/settings", ["remoteUnlock": true])
        XCTAssertEqual(reply.status, 500)
        XCTAssertEqual(reply.json["error"] as? String, "Operation not permitted")
        reply = try await post(host, "/api/settings", ["other": true])
        XCTAssertEqual(reply.status, 400)
    }

    @MainActor
    func testPermissionsAndOpenPeer() async throws {
        let host = HostController()
        var asked: [String] = []
        var opened: [String] = []
        host.requestPermission = { asked.append($0); return false }
        var reply = try await post(host, "/api/permissions", ["request": "screen"])
        XCTAssertEqual(reply.json["granted"] as? Bool, false)
        reply = try await post(host, "/api/permissions", ["request": "camera"])
        XCTAssertEqual(reply.status, 400)
        XCTAssertEqual(asked, ["screen"])

        reply = try await post(host, "/api/peers/open", ["id": "peer-1"])
        XCTAssertEqual(reply.status, 404)
        host.onOpenPeer = { opened.append("\($0) \($1)") }
        reply = try await post(host, "/api/peers/open", ["id": "peer-1", "name": "Studio"])
        XCTAssertEqual(reply.status, 200)
        reply = try await post(host, "/api/peers/open", ["id": ""])
        XCTAssertEqual(reply.status, 400)
        XCTAssertEqual(opened, ["peer-1 Studio"])
    }

    @MainActor
    func testStatusKeepsViewerDetailsLocal() async throws {
        let host = HostController()
        func status(local: Bool) async throws -> [String: Any] {
            let response = await host.handle(HostRequest(
                method: "GET", path: "/api/status", body: Data(), local: local, direct: false, directToken: nil,
                clientIP: local ? "127.0.0.1" : "100.64.0.2", hostHeader: "127.0.0.1:17581"
            ))
            return try XCTUnwrap(JSONSerialization.jsonObject(with: response.body) as? [String: Any])
        }
        let local = try await status(local: true)
        for field in ["viewers", "accessMode", "blocked", "remoteUnlock", "launchAtLogin", "deviceType"] {
            XCTAssertNotNil(local[field], field)
        }
        let remote = try await status(local: false)
        for field in ["viewers", "accessMode", "blocked"] { XCTAssertNil(remote[field], field) }
    }

    func testInputGuardKnowsTheHub() {
        XCTAssertTrue(HubApp.isHub(bundleID: "com.tailremote.hub", executable: nil))
        XCTAssertTrue(HubApp.isHub(bundleID: nil, executable: "tailremote-hub"))
        XCTAssertFalse(HubApp.isHub(bundleID: "com.apple.finder", executable: "Finder"))
        XCTAssertFalse(HubApp.isHub(bundleID: nil, executable: nil))
        XCTAssertFalse(HubApp.isHub(nil))
    }
}
