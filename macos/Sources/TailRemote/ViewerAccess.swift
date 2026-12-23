import CTailRTC
import Foundation

struct ViewerRow: Equatable {
    let id: UInt64
    let address: String
    let direct: Bool
    let role: String
}

extension HostController {
    private func expireViewers() -> UInt64 {
        let now = DispatchTime.now().uptimeNanoseconds / 1_000_000
        for id in media.viewerIDs { tr_access_live(&viewerAccess, id, now) }
        tr_access_expire(&viewerAccess, now)
        return now
    }

    func viewer(for req: HostRequest, create: Bool = false) -> tr_viewer? {
        guard let address = Self.normalizeClientIP(req.clientIP) else { return nil }
        let now = expireViewers()
        return withUnsafeMutablePointer(to: &viewerAccess) { access in
            if create {
                return tr_access_request(access, address, req.direct, req.viewerKey, now)?.pointee
            }
            return tr_access_find(access, address, req.direct, req.viewerKey)?.pointee
        }
    }

    func permitsViewer(_ req: HostRequest) -> Bool {
        guard let v = viewer(for: req) else { return false }
        return tr_access_permits(v.role, req.path)
    }

    var viewerRows: [ViewerRow] {
        _ = expireViewers()
        var rows: [ViewerRow] = []
        for i in 0..<TR_ACCESS_CAPACITY {
            var v = tr_access_entry(&viewerAccess, Int32(i))
            guard v.id != 0, v.role != TR_DENIED else { continue }
            let address = withUnsafePointer(to: &v) { String(cString: tr_viewer_address($0)) }
            rows.append(ViewerRow(id: v.id, address: address, direct: v.direct,
                                  role: String(cString: tr_role_name(v.role))))
        }
        return rows
    }

    var viewerMode: String { String(cString: tr_role_name(viewerAccess.mode)) }

    func changeViewerAccess(id: UInt64?, role: String) {
        let next = tr_parse_role(role)
        if let id {
            let now = expireViewers()
            if tr_access_decide(&viewerAccess, id, next, now) {
                media.changeAccess(viewerID: id, role: role)
            }
        } else if tr_admitted(next) || next == TR_ASK {
            viewerAccess.mode = next
            UserDefaults.standard.set(role, forKey: "ViewerAccess")
        }
    }

    private var blockedPairs: [[String]] {
        withUnsafePointer(to: &viewerAccess) { access in
            (0..<Int32(TR_BLOCKED_CAPACITY)).compactMap { i in
                let address = String(cString: tr_blocked_address(access, i))
                return address.isEmpty ? nil : [address, String(cString: tr_blocked_alias(access, i))]
            }
        }
    }

    var blockedDevices: [String] { blockedPairs.map { $0[0] } }

    /// Blocks a device permanently and closes everything it has open.
    func blockViewer(id: UInt64) {
        guard let address = viewerRows.first(where: { $0.id == id })?.address else { return }
        block(address: address, alias: nil)
        // Also block the device's other Tailscale address, so switching between IPv4 and IPv6 does not help.
        TSAccess.peers { result in
            guard let ips = (try? result.get())?.compactMap(\.TailscaleIPs).first(where: { $0.contains(address) }),
                  let alias = ips.first(where: { $0 != address }) else { return }
            Task { @MainActor [weak self] in
                guard let self, self.blockedDevices.contains(address) else { return }
                self.block(address: address, alias: alias)
            }
        }
    }

    func unblockDevice(_ address: String) {
        guard tr_access_unblock(&viewerAccess, address) else { return }
        UserDefaults.standard.set(blockedPairs, forKey: "BlockedDevices")
    }

    private func block(address: String, alias: String?) {
        let before = viewerRows.map(\.id)
        guard tr_access_block(&viewerAccess, address, alias, expireViewers()) else { return }
        UserDefaults.standard.set(blockedPairs, forKey: "BlockedDevices")
        let remaining = Set(viewerRows.map(\.id))
        for id in before where !remaining.contains(id) {
            media.changeAccess(viewerID: id, role: "denied")
        }
    }
}
