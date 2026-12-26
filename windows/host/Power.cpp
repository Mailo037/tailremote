#include "Power.h"
#include <windows.h>
#include <powrprof.h>
#include <mutex>
#include <thread>

namespace tv::power {
namespace {
constexpr DWORD kSleepDelayMs = 1500;
constexpr DWORD kStandbyMs = 30000;

std::mutex awakeMutex;
HANDLE awakeRequest = nullptr;
bool awake = false;

bool applyAwake(bool on) {
    if (!awakeRequest) {
        if (!on) return true;
        REASON_CONTEXT reason{};
        reason.Version = POWER_REQUEST_CONTEXT_VERSION;
        reason.Flags = POWER_REQUEST_CONTEXT_SIMPLE_STRING;
        wchar_t text[] = L"Kept awake in TailRemote";
        reason.Reason.SimpleReasonString = text;
        const HANDLE request = PowerCreateRequest(&reason);
        if (request == INVALID_HANDLE_VALUE) return false;
        awakeRequest = request;
    }
    return (on ? PowerSetRequest : PowerClearRequest)(awakeRequest, PowerRequestSystemRequired) != FALSE;
}

bool enableShutdownPrivilege() {
    HANDLE token = nullptr;
    if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token)) return false;
    TOKEN_PRIVILEGES wanted{};
    wanted.PrivilegeCount = 1;
    wanted.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;
    const bool ok = LookupPrivilegeValueW(nullptr, SE_SHUTDOWN_NAME, &wanted.Privileges[0].Luid) &&
                    AdjustTokenPrivileges(token, FALSE, &wanted, sizeof(wanted), nullptr, nullptr) &&
                    GetLastError() == ERROR_SUCCESS;
    CloseHandle(token);
    return ok;
}

struct SleepStates {
    bool classic = false; // S1 to S3
    bool modern = false;  // Modern Standby, which starts when the display turns off
};

SleepStates sleepStates() {
    SYSTEM_POWER_CAPABILITIES caps{};
    if (!GetPwrCapabilities(&caps)) return {};
    return {caps.SystemS1 || caps.SystemS2 || caps.SystemS3, caps.AoAc != FALSE};
}

Result sleep() {
    const SleepStates states = sleepStates();
    if (!states.classic && !states.modern) return {409, "unsupported", "This PC has no sleep mode."};
    if (!enableShutdownPrivilege()) return {500, "", "Windows does not let TailRemote change the power state."};
    std::thread([states] {
        Sleep(kSleepDelayMs);
        if (states.classic) {
            SetSuspendState(FALSE, FALSE, FALSE);
            return;
        }
        // Windows refuses SetSuspendState with Modern Standby, and Modern Standby waits for power requests.
        std::unique_lock lock(awakeMutex);
        const bool paused = awake && applyAwake(false);
        lock.unlock();
        PostMessageW(HWND_BROADCAST, WM_SYSCOMMAND, SC_MONITORPOWER, 2);
        if (!paused) return;
        Sleep(kStandbyMs);
        lock.lock();
        if (awake) applyAwake(true);
    }).detach();
    return {};
}

Result shutdown(bool force) {
    if (!enableShutdownPrivilege()) return {500, "", "Windows does not let TailRemote change the power state."};
    // Without SHUTDOWN_HYBRID Windows turns off completely. After a fast-startup shutdown it blocks Wake-on-LAN.
    DWORD flags = SHUTDOWN_POWEROFF;
    if (force) flags |= SHUTDOWN_FORCE_SELF | SHUTDOWN_FORCE_OTHERS;
    const DWORD error = InitiateShutdownW(nullptr, nullptr, 0, flags,
                                          SHTDN_REASON_MAJOR_OTHER | SHTDN_REASON_MINOR_OTHER | SHTDN_REASON_FLAG_PLANNED);
    switch (error) {
    case ERROR_SUCCESS:
        return {};
    case ERROR_SHUTDOWN_USERS_LOGGED_ON:
    case ERROR_MACHINE_LOCKED:
        return {409, "force-needed", "This PC is still in use."};
    case ERROR_SHUTDOWN_IN_PROGRESS:
        return {409, "", "This PC is already shutting down."};
    default:
        return {500, "", "Windows could not shut down (error " + std::to_string(error) + ")."};
    }
}
} // namespace

std::optional<Action> parse(std::string_view name) {
    if (name == "sleep") return Action::Sleep;
    if (name == "shutdown") return Action::Shutdown;
    return std::nullopt;
}

bool canSleep() {
    const SleepStates states = sleepStates();
    return states.classic || states.modern;
}

bool keepsAwake() {
    std::lock_guard lock(awakeMutex);
    return awake;
}

bool keepAwake(bool on) {
    std::lock_guard lock(awakeMutex);
    if (on == awake) return true;
    if (!applyAwake(on)) return false;
    awake = on;
    return true;
}

Result request(Action action, bool force) { return action == Action::Sleep ? sleep() : shutdown(force); }

} // namespace tv::power
