#include "OwnWindowGuard.h"

#include <iterator>

namespace tv {
bool isTailRemoteImage(std::wstring_view imagePath) {
    const size_t slash = imagePath.find_last_of(L"\\/");
    const std::wstring_view name = slash == std::wstring_view::npos ? imagePath : imagePath.substr(slash + 1);
    // tailremote-hub.exe is the Hub's cargo name before packaging.
    for (const std::wstring_view own : {L"TailRemote.exe", L"TailRemoteHub.exe", L"tailremote-hub.exe"}) {
        if (CompareStringOrdinal(name.data(), static_cast<int>(name.size()),
                                 own.data(), static_cast<int>(own.size()), TRUE) == CSTR_EQUAL) return true;
    }
    return false;
}

static bool ownedByTailRemote(HWND window) {
    DWORD pid = 0;
    if (!window || !GetWindowThreadProcessId(window, &pid) || !pid) return false;
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) return false;
    wchar_t path[MAX_PATH * 2]{};
    DWORD size = static_cast<DWORD>(std::size(path));
    const BOOL ok = QueryFullProcessImageNameW(process, 0, path, &size);
    CloseHandle(process);
    return ok && isTailRemoteImage({path, size});
}

bool isTailRemoteWindow(HWND window) {
    if (!window) return false;
    // The Hub's content is a child window of the WebView2 process, so look at the top-level window.
    const HWND root = GetAncestor(window, GA_ROOT);
    if (ownedByTailRemote(root ? root : window)) return true;
    const HWND owner = GetAncestor(window, GA_ROOTOWNER);
    return owner && owner != root && ownedByTailRemote(owner);
}

bool ownWindowBlocksInput(const POINT* point) {
    return isTailRemoteWindow(point ? WindowFromPoint(*point) : GetForegroundWindow());
}
}
