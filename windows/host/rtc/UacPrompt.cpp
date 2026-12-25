#include "UacPrompt.h"
#include "media/DesktopSync.h"

#include <tlhelp32.h>
#include <atomic>
#include <iterator>
#include <thread>
#include <utility>

namespace tv {
namespace {

constexpr uint8_t kReplyTag = 0x09;
constexpr size_t kMaxSecretBytes = 512;
constexpr WORD kScanEnter = 0x1C;
constexpr WORD kScanEscape = 0x01;
constexpr WORD kScanLeft = 0x4B;

DWORD policyValue(const wchar_t* name, DWORD fallback) {
    DWORD value = 0;
    DWORD size = sizeof(value);
    const LSTATUS st = RegGetValueW(HKEY_LOCAL_MACHINE, L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\Policies\\System",
                                    name, RRF_RT_REG_DWORD, nullptr, &value, &size);
    return st == ERROR_SUCCESS ? value : fallback;
}

bool sessionUserHasSplitToken(DWORD sessionId) {
    HANDLE token = nullptr;
    // Only the service may ask for the session's token. Otherwise the host runs as the user.
    if (!WTSQueryUserToken(sessionId, &token) && !OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token))
        return false;
    TOKEN_ELEVATION_TYPE type = TokenElevationTypeDefault;
    DWORD size = sizeof(type);
    const bool ok = GetTokenInformation(token, TokenElevationType, &type, sizeof(type), &size) != FALSE;
    CloseHandle(token);
    return ok && type != TokenElevationTypeDefault;
}

// consent.exe shows the prompt. Any program can use that name, so the path decides.
bool isWindowsConsent(DWORD pid) {
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) return false;
    wchar_t path[MAX_PATH * 2]{};
    DWORD size = static_cast<DWORD>(std::size(path));
    const BOOL ok = QueryFullProcessImageNameW(process, 0, path, &size);
    CloseHandle(process);
    wchar_t system[MAX_PATH]{};
    const UINT len = GetSystemDirectoryW(system, static_cast<UINT>(std::size(system)));
    if (!ok || len == 0 || len >= std::size(system)) return false;
    return CompareStringOrdinal(path, -1, (std::wstring(system) + L"\\consent.exe").c_str(), -1, TRUE) == CSTR_EQUAL;
}

struct Consent {
    DWORD pid = 0;
    bool verified = false;
};

Consent findConsent(DWORD sessionId) {
    Consent found;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return found;
    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    for (BOOL more = Process32FirstW(snapshot, &entry); more && !found.verified; more = Process32NextW(snapshot, &entry)) {
        DWORD session = 0;
        if (CompareStringOrdinal(entry.szExeFile, -1, L"consent.exe", -1, TRUE) != CSTR_EQUAL ||
            !ProcessIdToSessionId(entry.th32ProcessID, &session) || session != sessionId) continue;
        found = {entry.th32ProcessID, isWindowsConsent(entry.th32ProcessID)};
    }
    CloseHandle(snapshot);
    return found;
}

// Where the prompt is right now, if one is on screen.
enum class Place { None, Reachable, Unreachable };

Place locatePrompt(DWORD* pid = nullptr) {
    if (pid) *pid = 0;
    DWORD sessionId = 0;
    if (!ProcessIdToSessionId(GetCurrentProcessId(), &sessionId)) return Place::None;
    const Consent consent = findConsent(sessionId);
    if (!consent.pid || isCurrentProcessSessionLocked()) return Place::None;
    if (pid) *pid = consent.pid;

    const DesktopSyncState desktop = checkThreadInputDesktop();
    // Windows does not let a host without system rights open the secure desktop.
    if (desktop.lastError == ERROR_ACCESS_DENIED) return Place::Unreachable;
    if (desktop.isSecure) return consent.verified ? Place::Reachable : Place::Unreachable;

    // Without the secure desktop the prompt is a window among others, so it must be the active one.
    DWORD foreground = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &foreground);
    if (foreground != consent.pid) return Place::None;
    return consent.verified ? Place::Reachable : Place::Unreachable;
}

INPUT keyEvent(WORD scan, DWORD flags) {
    INPUT e{};
    e.type = INPUT_KEYBOARD;
    e.ki.wScan = scan;
    e.ki.dwFlags = flags;
    return e;
}

std::vector<INPUT> keyPress(WORD scan, bool extended = false) {
    const DWORD flags = KEYEVENTF_SCANCODE | (extended ? KEYEVENTF_EXTENDEDKEY : 0u);
    return {keyEvent(scan, flags), keyEvent(scan, flags | KEYEVENTF_KEYUP)};
}

} // namespace

bool uacNeedsCredentials(const UacPolicy& policy, bool splitToken) {
    if (!splitToken) return policy.user != 0;
    if (policy.approvalMode == 2) return policy.protectedAdmin != 2;
    return policy.admin == 1 || policy.admin == 3;
}

bool decodeUacSecret(std::string_view utf8, std::wstring& out) {
    out.clear();
    if (utf8.empty()) return true;
    if (utf8.size() > kMaxSecretBytes) return false;
    const int bytes = static_cast<int>(utf8.size());
    const int size = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(), bytes, nullptr, 0);
    if (size <= 0) return false;
    out.resize(static_cast<size_t>(size));
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(), bytes, out.data(), size);
    for (const wchar_t c : out) {
        // A line break or tab would press buttons in the prompt.
        if (c < 0x20 || c == 0x7F) {
            SecureZeroMemory(out.data(), out.size() * sizeof(wchar_t));
            out.clear();
            return false;
        }
    }
    return true;
}

bool parseUacReply(const uint8_t* data, size_t len, UacReply& out) {
    if (!data || len < 4 || data[0] != kReplyTag || data[1] > static_cast<uint8_t>(UacAnswer::Allow)) return false;
    const size_t bytes = static_cast<size_t>(data[2]) | (static_cast<size_t>(data[3]) << 8);
    if (len != 4 + bytes) return false;
    out.answer = static_cast<UacAnswer>(data[1]);
    return decodeUacSecret({reinterpret_cast<const char*>(data + 4), bytes}, out.secret);
}

std::vector<std::vector<INPUT>> uacReplyInput(const UacReply& reply) {
    if (reply.answer == UacAnswer::Deny) return {keyPress(kScanEscape)};
    // "Yes" is the left button, and "No" has the focus.
    if (reply.secret.empty()) return {keyPress(kScanLeft, true), keyPress(kScanEnter)};
    std::vector<INPUT> text;
    text.reserve(reply.secret.size() * 2);
    for (const wchar_t c : reply.secret) {
        text.push_back(keyEvent(c, KEYEVENTF_UNICODE));
        text.push_back(keyEvent(c, KEYEVENTF_UNICODE | KEYEVENTF_KEYUP));
    }
    std::vector<std::vector<INPUT>> steps;
    steps.push_back(std::move(text));
    steps.push_back(keyPress(kScanEnter));
    return steps;
}

UacPrompt currentUacPrompt(DWORD* pid) {
    switch (locatePrompt(pid)) {
    case Place::None: return UacPrompt::None;
    case Place::Unreachable: return UacPrompt::Unreachable;
    case Place::Reachable: break;
    }
    const UacPolicy defaults;
    const UacPolicy policy{
        policyValue(L"ConsentPromptBehaviorAdmin", defaults.admin),
        policyValue(L"ConsentPromptBehaviorUser", defaults.user),
        policyValue(L"TypeOfAdminApprovalMode", defaults.approvalMode),
        policyValue(L"ConsentPromptBehaviorEnhancedAdmin", defaults.protectedAdmin),
    };
    DWORD sessionId = 0;
    ProcessIdToSessionId(GetCurrentProcessId(), &sessionId);
    return uacNeedsCredentials(policy, sessionUserHasSplitToken(sessionId)) ? UacPrompt::Credentials : UacPrompt::Confirm;
}

bool answerUacPrompt(UacReply reply, DWORD pid) {
    static std::atomic_bool busy{false};
    auto wipe = [](std::vector<std::vector<INPUT>>& steps) {
        for (auto& step : steps) SecureZeroMemory(step.data(), step.size() * sizeof(INPUT));
    };
    auto steps = uacReplyInput(reply);
    if (!reply.secret.empty()) SecureZeroMemory(reply.secret.data(), reply.secret.size() * sizeof(wchar_t));
    if (busy.exchange(true, std::memory_order_acq_rel)) {
        wipe(steps);
        return false;
    }
    std::thread([steps = std::move(steps), wipe, pid]() mutable {
        syncThreadInputDesktop();
        for (auto& step : steps) {
            // The prompt can close at any time, and a password must never reach the window behind it.
            // On the secure desktop SendInput also fails by itself once Windows leaves that desktop.
            DWORD shown = 0;
            if (locatePrompt(&shown) != Place::Reachable || (pid && shown != pid)) break;
            if (SendInput(static_cast<UINT>(step.size()), step.data(), sizeof(INPUT)) != step.size()) break;
            Sleep(120);
        }
        wipe(steps);
        busy.store(false, std::memory_order_release);
    }).detach();
    return true;
}

} // namespace tv
