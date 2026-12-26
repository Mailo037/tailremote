import Darwin
import Foundation
import IOKit.ps
import IOKit.pwr_mgt

/// Keeps this Mac from going to sleep by itself. The display may still turn off, and Sleep still works.
@MainActor
final class AwakeKeeper {
    static let shared = AwakeKeeper()
    static let settingKey = "KeepAwake"
    private var assertion: IOPMAssertionID?

    var isOn: Bool { assertion != nil }

    func set(_ on: Bool) throws {
        if on, assertion == nil {
            var id = IOPMAssertionID(0)
            let result = IOPMAssertionCreateWithName(
                kIOPMAssertPreventUserIdleSystemSleep as CFString, IOPMAssertionLevel(kIOPMAssertionLevelOn),
                "Kept awake in TailRemote" as CFString, &id
            )
            guard result == kIOReturnSuccess else {
                throw PlatformError("macOS does not let TailRemote keep this Mac awake.", status: 500)
            }
            assertion = id
        } else if !on, let id = assertion {
            IOPMAssertionRelease(id)
            assertion = nil
        }
    }

    /// Turns it on again after the app was restarted.
    func restore() {
        if UserDefaults.standard.bool(forKey: Self.settingKey) { try? set(true) }
    }
}

/// Memory, storage and Tailscale version of this Mac, for a device with full control.
enum SystemInfo {
    private static let loadSampleSeconds = 0.25

    /// Takes a moment, so it must not run on the main thread.
    static func read() -> [String: Any] {
        let version = ProcessInfo.processInfo.operatingSystemVersion
        var info: [String: Any] = [
            "os": "macOS \(version.majorVersion).\(version.minorVersion).\(version.patchVersion)",
            "disks": disks(),
            "tailscale": tailscale()
        ]
        if let uptime { info["uptime"] = uptime }
        if let memory { info["memory"] = memory }
        if let battery { info["battery"] = battery }
        var cpu: [String: Any] = [:]
        if let name = text("machdep.cpu.brand_string") { cpu["name"] = name }
        if let load { cpu["load"] = load }
        info["cpu"] = cpu
        return info
    }

    private static func text(_ name: String) -> String? {
        var size = 0
        guard sysctlbyname(name, nil, &size, nil, 0) == 0, size > 1 else { return nil }
        var buffer = [CChar](repeating: 0, count: size)
        guard sysctlbyname(name, &buffer, &size, nil, 0) == 0 else { return nil }
        return String(cString: buffer)
    }

    /// Seconds since the start, including the time asleep.
    private static var uptime: Int? {
        var started = timeval()
        var size = MemoryLayout<timeval>.stride
        guard sysctlbyname("kern.boottime", &started, &size, nil, 0) == 0, started.tv_sec > 0 else { return nil }
        return max(0, Int(Date().timeIntervalSince1970) - Int(started.tv_sec))
    }

    private static var memory: [String: Any]? {
        var stats = vm_statistics64()
        var count = mach_msg_type_number_t(MemoryLayout<vm_statistics64>.stride / MemoryLayout<integer_t>.stride)
        let host = mach_host_self()
        defer { mach_port_deallocate(mach_task_self_, host) }
        let result = withUnsafeMutablePointer(to: &stats) { pointer in
            pointer.withMemoryRebound(to: integer_t.self, capacity: Int(count)) {
                host_statistics64(host, HOST_VM_INFO64, $0, &count)
            }
        }
        guard result == KERN_SUCCESS else { return nil }
        // Like "Memory Used" in Activity Monitor. Caches count as free.
        let used = UInt64(stats.internal_page_count) - min(UInt64(stats.internal_page_count), UInt64(stats.purgeable_count))
            + UInt64(stats.wire_count) + UInt64(stats.compressor_page_count)
        let total = ProcessInfo.processInfo.physicalMemory
        let usedBytes = min(total, used * UInt64(getpagesize()))
        return ["total": total, "free": total - usedBytes]
    }

    private static func ticks() -> (busy: UInt64, total: UInt64)? {
        var info = host_cpu_load_info()
        var count = mach_msg_type_number_t(MemoryLayout<host_cpu_load_info>.stride / MemoryLayout<integer_t>.stride)
        let host = mach_host_self()
        defer { mach_port_deallocate(mach_task_self_, host) }
        let result = withUnsafeMutablePointer(to: &info) { pointer in
            pointer.withMemoryRebound(to: integer_t.self, capacity: Int(count)) {
                host_statistics(host, HOST_CPU_LOAD_INFO, $0, &count)
            }
        }
        guard result == KERN_SUCCESS else { return nil }
        let (user, system, idle, nice) = info.cpu_ticks
        let busy = UInt64(user) + UInt64(system) + UInt64(nice)
        return (busy, busy + UInt64(idle))
    }

    /// The load of all cores from 0 to 1.
    private static var load: Double? {
        guard let before = ticks() else { return nil }
        Thread.sleep(forTimeInterval: loadSampleSeconds)
        guard let after = ticks(), after.total > before.total, after.busy >= before.busy else { return nil }
        return Double(after.busy - before.busy) / Double(after.total - before.total)
    }

    private static func disks() -> [[String: Any]] {
        let keys: Set<URLResourceKey> = [
            .volumeNameKey, .volumeTotalCapacityKey, .volumeAvailableCapacityForImportantUsageKey
        ]
        guard let values = try? URL(fileURLWithPath: "/").resourceValues(forKeys: keys),
              let total = values.volumeTotalCapacity, total > 0,
              let free = values.volumeAvailableCapacityForImportantUsage else { return [] }
        return [["name": values.volumeName ?? "/", "total": total, "free": free]]
    }

    private static var battery: [String: Any]? {
        guard let blob = IOPSCopyPowerSourcesInfo()?.takeRetainedValue(),
              let sources = IOPSCopyPowerSourcesList(blob)?.takeRetainedValue() as? [CFTypeRef] else { return nil }
        for source in sources {
            guard let details = IOPSGetPowerSourceDescription(blob, source)?.takeUnretainedValue() as? [String: Any],
                  details[kIOPSTypeKey] as? String == kIOPSInternalBatteryType,
                  let current = details[kIOPSCurrentCapacityKey] as? Int,
                  let full = details[kIOPSMaxCapacityKey] as? Int, full > 0 else { continue }
            return [
                "percent": min(100, current * 100 / full),
                "charging": details[kIOPSPowerSourceStateKey] as? String == kIOPSACPowerValue
            ]
        }
        return nil
    }

    private static func tailscale() -> [String: Any] {
        guard TSAccess.isInstalled() else { return ["state": "missing"] }
        // The App Store, Homebrew or Tailscale's own app installs updates on a Mac, not the CLI.
        var out: [String: Any] = ["state": TSAccess.stateName(), "canUpdate": false]
        if let versions = TSAccess.versions() {
            out["version"] = versions.installed
            out["latest"] = versions.latest
        }
        return out
    }
}

/// Tests replace this so they do not depend on the Mac they run on.
struct SystemHooks {
    var read: @Sendable () -> [String: Any] = { SystemInfo.read() }
    var isAwake: @MainActor () -> Bool = { AwakeKeeper.shared.isOn }
    var setAwake: @MainActor (Bool) throws -> Void = { on in
        try AwakeKeeper.shared.set(on)
        UserDefaults.standard.set(on, forKey: AwakeKeeper.settingKey)
    }
}

private struct InfoBox: @unchecked Sendable {
    let value: [String: Any]
}

extension HostController {
    func handleSystemInfo() async -> Any {
        let read = systemHooks.read
        let box = await withCheckedContinuation { (cont: CheckedContinuation<InfoBox, Never>) in
            DispatchQueue.global(qos: .userInitiated).async { cont.resume(returning: InfoBox(value: read())) }
        }
        var info = box.value
        info["awake"] = systemHooks.isAwake()
        return info
    }

    func handleAwake(_ req: HostRequest) throws -> Any {
        guard let on = JSONObject.bool(try JSONObject.decode(req.body), "on") else {
            throw PlatformError("Expected on.", status: 400)
        }
        try systemHooks.setAwake(on)
        return ["ok": true, "awake": on]
    }

    func handleTailscaleUpdate() throws -> Any {
        throw PlatformError("Update Tailscale on this Mac itself.", status: 409)
    }
}
