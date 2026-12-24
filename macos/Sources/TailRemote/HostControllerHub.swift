import CTailRTC
import Foundation
import ServiceManagement

/// Login item and Remote Unlock. Tests replace these so they do not change the Mac.
struct ServiceHooks {
    var launchAtLoginStatus: @MainActor () -> SMAppService.Status = { SMAppService.mainApp.status }
    var setLaunchAtLogin: @MainActor (Bool) async throws -> Void = { enabled in
        if enabled { try SMAppService.mainApp.register() }
        else { try await SMAppService.mainApp.unregister() }
    }
    var lockScreenStatus: @MainActor () -> SMAppService.Status = { PrivilegedDaemonService.service.status }
    var setLockScreen: @MainActor (Bool) throws -> Void = { try PrivilegedDaemonService.setEnabled($0) }
    var openLoginItemsSettings: @MainActor () -> Void = { SMAppService.openSystemSettingsLoginItems() }
}

/// Actions of the Hub window. Only this Mac may use them.
extension HostController {
    private static let hubPaths: Set<String> = ["/api/access", "/api/settings", "/api/permissions", "/api/peers/open"]

    /// Returns nil for every other route.
    func handleHubRoute(_ req: HostRequest) async throws -> Any? {
        guard req.method == "POST", Self.hubPaths.contains(req.path) else { return nil }
        guard req.local else { throw PlatformError("Local access required.", status: 403) }
        let body = try JSONObject.decode(req.body)
        switch req.path {
        case "/api/access":
            try changeAccess(body)
            return [:] as [String: String]
        case "/api/settings":
            return try await changeSettings(body)
        case "/api/permissions":
            guard let name = try JSONObject.optString(body, "request"), name == "screen" || name == "control" else {
                throw PlatformError("Unknown permission.", status: 400)
            }
            return ["granted": requestPermission(name)]
        default:
            guard let id = try JSONObject.optString(body, "id"), !id.isEmpty else {
                throw PlatformError("Supply a device id.", status: 400)
            }
            guard let onOpenPeer else { throw PlatformError("Unknown endpoint.", status: 404) }
            onOpenPeer(id, try JSONObject.optString(body, "name") ?? "")
            return ["ok": true]
        }
    }

    /// What the Hub shows about viewers. Remote pages never get this.
    func localAccessPayload() -> [String: Any] {
        [
            "accessMode": viewerMode,
            "viewers": viewerRows.map { row -> [String: Any] in
                ["id": row.id, "role": row.role, "address": row.address, "direct": row.direct]
            },
            "blocked": blockedDevices
        ]
    }

    private func changeAccess(_ body: [String: Any]) throws {
        if let mode = try JSONObject.optString(body, "mode") {
            let role = tr_parse_role(mode)
            guard tr_admitted(role) || role == TR_ASK else {
                throw PlatformError("Invalid access mode", status: 400)
            }
            changeViewerAccess(id: nil, role: mode)
            return
        }
        if let address = try JSONObject.optString(body, "unblock") {
            guard blockedDevices.contains(address) else { throw PlatformError("Unknown device", status: 400) }
            unblockDevice(address)
            return
        }
        guard let id = JSONObject.int(body, "id").flatMap({ UInt64(exactly: $0) }),
              let role = try JSONObject.optString(body, "role"),
              viewerRows.contains(where: { $0.id == id }) else {
            throw PlatformError("Unknown viewer or invalid role", status: 400)
        }
        if role == "blocked" {
            guard blockedDevices.count < Int(TR_BLOCKED_CAPACITY) else {
                throw PlatformError("Too many blocked devices", status: 409)
            }
            blockViewer(id: id)
            return
        }
        let parsed = tr_parse_role(role)
        guard tr_admitted(parsed) || parsed == TR_DENIED else {
            throw PlatformError("Unknown viewer or invalid role", status: 400)
        }
        changeViewerAccess(id: id, role: role)
    }

    private func changeSettings(_ body: [String: Any]) async throws -> [String: Any] {
        let name: String
        let enabled: Bool
        if let value = try JSONObject.optBool(body, "launchAtLogin") {
            name = "launchAtLogin"
            enabled = value
        } else if let value = try JSONObject.optBool(body, "remoteUnlock") {
            name = "remoteUnlock"
            enabled = value
        } else {
            throw PlatformError("Supply launchAtLogin or remoteUnlock.", status: 400)
        }

        var failure: Error?
        do {
            if name == "launchAtLogin" { try await services.setLaunchAtLogin(enabled) }
            else { try services.setLockScreen(enabled) }
        } catch {
            NSLog("TailRemote %@: %@", name, error.localizedDescription)
            failure = error
        }
        PlatformStatusCache.shared.invalidate()

        let status = name == "launchAtLogin" ? services.launchAtLoginStatus() : services.lockScreenStatus()
        // macOS can throw and still wait for the user, so check this before the error.
        if enabled && status == .requiresApproval {
            services.openLoginItemsSettings()
            return [name: false, "needsApproval": true]
        }
        if let failure { throw PlatformError(failure.localizedDescription, status: 500) }
        return [name: status == .enabled]
    }
}
