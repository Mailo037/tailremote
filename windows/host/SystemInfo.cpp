#include "SystemInfo.h"
#include "Tailnet.h"
#include <windows.h>
#include <algorithm>
#include <cstdlib>

namespace tv::sysinfo {
namespace {
constexpr DWORD kLoadSampleMs = 250;
constexpr int kProgressTries = 10;
constexpr DWORD kProgressWaitMs = 300;

std::string registryText(const wchar_t* key, const wchar_t* field) {
    wchar_t text[256]{};
    DWORD size = sizeof(text);
    if (RegGetValueW(HKEY_LOCAL_MACHINE, key, field, RRF_RT_REG_SZ, nullptr, text, &size) != ERROR_SUCCESS) return {};
    char utf8[768]{};
    WideCharToMultiByte(CP_UTF8, 0, text, -1, utf8, sizeof(utf8), nullptr, nullptr);
    std::string out = utf8;
    out.erase(0, out.find_first_not_of(' '));
    out.erase(out.find_last_not_of(' ') + 1);
    return out;
}

std::string windowsName() {
    constexpr const wchar_t* key = L"SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion";
    std::string name = registryText(key, L"ProductName");
    const std::string build = registryText(key, L"CurrentBuildNumber");
    // Windows 11 still calls itself Windows 10 here.
    if (std::atoi(build.c_str()) >= 22000 && name.starts_with("Windows 10")) name.replace(0, 10, "Windows 11");
    const std::string release = registryText(key, L"DisplayVersion");
    if (!release.empty()) name += " " + release;
    return name;
}

uint64_t ticks(const FILETIME& t) { return (uint64_t(t.dwHighDateTime) << 32) | t.dwLowDateTime; }

// The load of all cores from 0 to 1, or -1.
double load() {
    FILETIME idle[2], kernel[2], user[2];
    if (!GetSystemTimes(&idle[0], &kernel[0], &user[0])) return -1;
    Sleep(kLoadSampleMs);
    if (!GetSystemTimes(&idle[1], &kernel[1], &user[1])) return -1;
    // The kernel time contains the idle time.
    const uint64_t total = ticks(kernel[1]) - ticks(kernel[0]) + ticks(user[1]) - ticks(user[0]);
    const uint64_t rest = ticks(idle[1]) - ticks(idle[0]);
    return total ? std::clamp(1.0 - double(rest) / double(total), 0.0, 1.0) : -1;
}

void writeDisks(MutJsonVal arr) {
    const DWORD drives = GetLogicalDrives();
    for (int i = 0; i < 26; ++i) {
        const wchar_t root[] = {wchar_t(L'A' + i), L':', L'\\', 0};
        // Other drive types can be slow or need a disc.
        if (!(drives & (1u << i)) || GetDriveTypeW(root) != DRIVE_FIXED) continue;
        ULARGE_INTEGER free{}, total{};
        if (!GetDiskFreeSpaceExW(root, &free, &total, nullptr) || !total.QuadPart) continue;
        const char name[] = {char('A' + i), ':', 0};
        arr.pushObj().set("name", name).set("total", uint64_t(total.QuadPart)).set("free", uint64_t(free.QuadPart));
    }
}

// The last step of a running update as Tailscale tells it, or empty.
std::string updateStep() {
    std::string raw, err, status;
    if (!tailscale(L"debug localapi GET v0/update/progress", raw, err)) return {};
    const auto doc = JsonDoc::parse(raw);
    doc.root().forEachArray([&](JsonVal step) { status = step.str("status"); });
    return status;
}

const char* stateName(TailscaleState state) {
    switch (state) {
    case TailscaleState::Missing: return "missing";
    case TailscaleState::Off: return "off";
    case TailscaleState::SignIn: return "signin";
    case TailscaleState::Starting: return "starting";
    case TailscaleState::On: return "on";
    default: return "unknown";
    }
}

void writeTailscale(MutJsonVal out) {
    const auto state = tailscaleStatus().state;
    out.set("state", stateName(state));
    if (state == TailscaleState::Missing) return;
    std::string raw, err;
    // Without internet only the installed version is known.
    if (!tailscale(L"version --json --upstream", raw, err) && !tailscale(L"version --json", raw, err)) return;
    const auto doc = JsonDoc::parse(raw);
    out.set("version", doc.root().str("majorMinorPatch")).set("latest", doc.root().str("upstream"));
    const std::string step = updateStep();
    out.set("canUpdate", true).set("updating", step == "UpdateInProgress").set("updateFailed", step == "UpdateFailed");
}
} // namespace

void write(MutJsonVal out) {
    out.set("os", windowsName());
    out.set("uptime", uint64_t(GetTickCount64() / 1000));

    MEMORYSTATUSEX memory{sizeof(memory)};
    if (GlobalMemoryStatusEx(&memory))
        out.addObj("memory").set("total", uint64_t(memory.ullTotalPhys)).set("free", uint64_t(memory.ullAvailPhys));

    auto cpu = out.addObj("cpu");
    cpu.set("name", registryText(L"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0", L"ProcessorNameString"));
    if (const double now = load(); now >= 0) cpu.set("load", now);

    SYSTEM_POWER_STATUS power{};
    // 128: no battery, 255: unknown.
    if (GetSystemPowerStatus(&power) && !(power.BatteryFlag & 128) && power.BatteryLifePercent <= 100)
        out.addObj("battery").set("percent", int(power.BatteryLifePercent)).set("charging", power.ACLineStatus == 1);

    writeDisks(out.addArr("disks"));
    writeTailscale(out.addObj("tailscale"));
}

Result updateTailscale() {
    if (!isTailscaleInstalled()) return {409, "unsupported", "Tailscale is not installed."};
    if (updateStep() == "UpdateInProgress") return {};
    std::string raw, err;
    // Older versions do not know this request. The progress tells whether the update started.
    if (!tailscale(L"debug localapi POST v0/update/install", raw, err))
        return {409, "unsupported", "This version of Tailscale cannot update itself."};
    for (int i = 0; i < kProgressTries; ++i) {
        const std::string step = updateStep();
        if (step == "UpdateFailed") return {500, "update-failed", "Tailscale could not install the update."};
        if (!step.empty()) return {};
        Sleep(kProgressWaitMs);
    }
    return {409, "unsupported", "Tailscale did not start the update."};
}

} // namespace tv::sysinfo
