#pragma once
#include <windows.h>
#include <algorithm>
#include <cstdint>
#include <cwchar>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace installer {
extern std::wstring gVersion;
extern std::wstring gSetupExe;
extern std::wstring gPayloadDir;
extern DWORD gSetupUiPid;

struct DeferredUninstallCleanup {
    std::wstring commandLine;
    std::vector<wchar_t> environmentBlock;
};

inline std::vector<wchar_t> buildChildEnvironmentBlock(
    const wchar_t *parentEnvStrings,
    const std::vector<std::pair<std::wstring, std::wstring>> &overrides) {
    std::vector<std::wstring> entries;
    if (parentEnvStrings) {
        for (const wchar_t *p = parentEnvStrings; *p != L'\0'; p += wcslen(p) + 1) {
            std::wstring entry(p);
            bool overridden = false;
            if (!entry.empty() && entry[0] != L'=') {
                size_t eq = entry.find(L'=');
                if (eq != std::wstring::npos) {
                    std::wstring key = entry.substr(0, eq);
                    for (const auto &ov : overrides) {
                        if (_wcsicmp(key.c_str(), ov.first.c_str()) == 0) {
                            overridden = true;
                            break;
                        }
                    }
                }
            }
            if (!overridden) entries.push_back(std::move(entry));
        }
    }
    for (const auto &ov : overrides) {
        if (ov.first.empty()) continue;
        if (ov.first.find(L'=') != std::wstring::npos || ov.first.find(L'\0') != std::wstring::npos) continue;
        if (ov.second.find(L'\0') != std::wstring::npos) continue;
        entries.push_back(ov.first + L"=" + ov.second);
    }
    std::sort(entries.begin(), entries.end(), [](const std::wstring &a, const std::wstring &b) {
        size_t aEq = (!a.empty() && a[0] == L'=') ? a.size() : a.find(L'=');
        size_t bEq = (!b.empty() && b[0] == L'=') ? b.size() : b.find(L'=');
        int aLen = static_cast<int>(aEq == std::wstring::npos ? a.size() : aEq);
        int bLen = static_cast<int>(bEq == std::wstring::npos ? b.size() : bEq);
        int cmp = CompareStringOrdinal(a.c_str(), aLen, b.c_str(), bLen, TRUE);
        if (cmp != CSTR_EQUAL) return cmp == CSTR_LESS_THAN;
        return CompareStringOrdinal(a.c_str(), -1, b.c_str(), -1, TRUE) == CSTR_LESS_THAN;
    });
    std::vector<wchar_t> block;
    for (const auto &e : entries) {
        block.insert(block.end(), e.begin(), e.end());
        block.push_back(L'\0');
    }
    if (block.empty()) block.push_back(L'\0');
    block.push_back(L'\0');
    return block;
}

inline DeferredUninstallCleanup buildDeferredUninstallCleanup(
    const std::wstring &psExe,
    DWORD waitPid,
    const std::wstring &hostExe,
    const std::wstring &legacyUninstall,
    const std::wstring &targetDir,
    const wchar_t *parentEnvStrings,
    DWORD delayMs = 300) {
    std::wstring script;
    if (waitPid != 0) {
        script += L"Wait-Process -Id " + std::to_wstring(waitPid) + L" -ErrorAction SilentlyContinue; ";
    }
    if (delayMs > 0) {
        script += L"Start-Sleep -Milliseconds " + std::to_wstring(delayMs) + L"; ";
    }
    script +=
        L"if ($env:TR_UNINSTALL_HOST) { Remove-Item -LiteralPath $env:TR_UNINSTALL_HOST -Force -ErrorAction SilentlyContinue }; "
        L"if ($env:TR_UNINSTALL_LEGACY) { Remove-Item -LiteralPath $env:TR_UNINSTALL_LEGACY -Force -ErrorAction SilentlyContinue }; "
        L"if ($env:TR_UNINSTALL_DIR) { try { [System.IO.Directory]::Delete($env:TR_UNINSTALL_DIR, $false) } catch {} }";
    DeferredUninstallCleanup out;
    out.commandLine = L"\"" + psExe + L"\" -NoProfile -NonInteractive -WindowStyle Hidden -Command \"" + script + L"\"";
    out.environmentBlock = buildChildEnvironmentBlock(
        parentEnvStrings,
        {
            {L"TR_UNINSTALL_HOST", hostExe},
            {L"TR_UNINSTALL_LEGACY", legacyUninstall},
            {L"TR_UNINSTALL_DIR", targetDir},
        });
    return out;
}

// PowerShell needs a console, even a hidden one. With DETACHED_PROCESS it ends at once without doing anything.
inline constexpr DWORD kDeferredCleanupFlags = CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT;

// Files an uninstall can leave behind until the cleanup or the next restart.
inline bool isUninstallLeftover(const std::wstring &name) {
    constexpr const wchar_t *kRemoved = L"TailRemote.exe.removed-";
    return _wcsicmp(name.c_str(), L"TailRemote.exe") == 0 || _wcsicmp(name.c_str(), L"Uninstall.exe") == 0 ||
           _wcsnicmp(name.c_str(), kRemoved, wcslen(kRemoved)) == 0;
}

// Takes the raw data of the PendingFileRenameOperations registry value (pairs of source and destination,
// where an empty destination means "delete at the next restart") and drops the deletions of `paths`.
// Everything else stays as it is. Returns nothing if there is nothing to drop or the data looks odd.
inline std::optional<std::vector<wchar_t>> withoutPendingDeletes(const std::vector<wchar_t> &data,
                                                                 const std::vector<std::wstring> &paths) {
    std::vector<std::wstring> items;
    std::wstring current;
    for (wchar_t c : data) {
        if (c) {
            current.push_back(c);
        } else {
            items.push_back(std::move(current));
            current.clear();
        }
    }
    // The list itself ends with one more empty string.
    if (!current.empty() || items.empty() || !items.back().empty()) return std::nullopt;
    items.pop_back();
    if (items.size() % 2 != 0) return std::nullopt;

    std::vector<wchar_t> out;
    bool dropped = false;
    for (size_t i = 0; i < items.size(); i += 2) {
        const wchar_t *source = items[i].c_str();
        // Newer Windows versions write "*1\??\C:\..." instead of "\??\C:\...".
        if (*source == L'*') {
            ++source;
            while (*source >= L'0' && *source <= L'9') ++source;
        }
        if (wcsncmp(source, L"\\??\\", 4) == 0) source += 4;
        const bool drop = items[i + 1].empty() && std::any_of(paths.begin(), paths.end(), [&](const auto &path) {
            return !path.empty() && _wcsicmp(source, path.c_str()) == 0;
        });
        if (drop) {
            dropped = true;
            continue;
        }
        for (size_t k = i; k < i + 2; ++k) {
            out.insert(out.end(), items[k].begin(), items[k].end());
            out.push_back(L'\0');
        }
    }
    if (!dropped) return std::nullopt;
    if (!out.empty()) out.push_back(L'\0');
    return out;
}

struct InstallerLaunchArgs {
    bool uninstall = false;
    bool silent = false;
    bool openPanelAfterSilent = false;
    std::optional<bool> silentRemoteUnlock;
    bool runInstallWorker = false;
    bool runUninstallWorker = false;
    std::wstring workerDir;
    bool workerSvc = true;
    bool workerDesk = false;
};

bool isElevated();
bool isServiceInstalled();
bool isSafeInstallDir(const std::wstring &dir, std::wstring &errOut);
std::wstring selfPath();
std::wstring defaultInstallDir();
bool hardenInstallDirAcl(const std::wstring &targetDir, std::wstring &errOut, DWORD *winErrOut = nullptr);
bool extractProtectedPayloadFromSetupExe(const std::wstring &setupExePath, std::wstring &stageDirOut,
                                         std::wstring &errOut, DWORD *winErrOut = nullptr);
bool performInstall(const std::wstring &targetDirStr, bool installService, bool desktopShortcut,
                    std::wstring &errOut, uint32_t *codeOut = nullptr);
bool performUninstall(std::wstring &errOut, uint32_t *codeOut = nullptr);
InstallerLaunchArgs parseInstallerCommandLine(const std::wstring &defaultDir, std::string &langOut);
std::optional<int> runInstallerWorkerOrSilent(const InstallerLaunchArgs &args, const std::wstring &installDir);
bool runElevatedSetupWorker(HWND owner, bool uninstall, const std::wstring &dir, bool svc, bool desk,
                            std::wstring &errOut);
int runInstaller(HINSTANCE instance, int show);
} // namespace installer
