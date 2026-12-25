#pragma once
#include <windows.h>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace tv {

// What Windows' own approval prompt (User Account Control) wants. Sent to viewers as is.
enum class UacPrompt : uint8_t {
    None = 0,
    Confirm = 1,     // only Yes or No
    Credentials = 2, // a password or PIN
    Unreachable = 3, // open, but this host may not type into it
};

enum class UacAnswer : uint8_t { Deny = 0, Allow = 1 };

// Prompt settings from HKLM\...\Policies\System, with the defaults Windows uses for missing values.
struct UacPolicy {
    DWORD admin = 5;
    DWORD user = 3;
    DWORD approvalMode = 1; // 2 = Administrator protection
    DWORD protectedAdmin = 1;
};

// Whether the prompt asks for a password or PIN. `splitToken` is true for an administrator account
// that normally runs without its administrator rights.
bool uacNeedsCredentials(const UacPolicy& policy, bool splitToken);

struct UacReply {
    UacAnswer answer = UacAnswer::Deny;
    std::wstring secret;
};

// Turns a code from the network into the text to type. False if it is too long or holds control keys.
bool decodeUacSecret(std::string_view utf8, std::wstring& out);

// Reads a viewer's reply: type(u8=9), answer(u8), byteLen(u16le), utf8(secret).
bool parseUacReply(const uint8_t* data, size_t len, UacReply& out);

// The key events for a reply. Each inner list is sent in one go, with a short pause after it.
std::vector<std::vector<INPUT>> uacReplyInput(const UacReply& reply);

// `pid` receives the process that shows the prompt.
UacPrompt currentUacPrompt(DWORD* pid = nullptr);

// Types the reply on a worker thread, as long as the prompt is still open. With a `pid`, only into
// the prompt of that process. False if another reply is being typed.
bool answerUacPrompt(UacReply reply, DWORD pid = 0);

// A picture of the prompt, so the user sees what asks. Empty if Windows does not allow it.
std::string captureUacPrompt(DWORD pid);
std::string captureWindowJpeg(HWND window);

} // namespace tv
