#pragma once
#include <windows.h>
#include <string_view>

namespace tv {
// True for the executables that own TailRemote's UI: panel, tray menu, installer, and Hub.
bool isTailRemoteImage(std::wstring_view imagePath);

// True when the window, or the window that owns it, belongs to one of those executables.
bool isTailRemoteWindow(HWND window);

// Remote viewers must not operate TailRemote itself, or they could change their own access.
// With a point, checks the window under it. Without one, checks the window that has the keyboard.
bool ownWindowBlocksInput(const POINT* point);
}
