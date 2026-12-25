#pragma once
#include <optional>
#include <string>
#include <string_view>

// Puts this PC to sleep or shuts it down for a device with full control.
namespace tv::power {

enum class Action { Sleep, Shutdown };

struct Result {
    int status = 200;
    std::string code;
    std::string error;
};

std::optional<Action> parse(std::string_view name);
bool canSleep();

// Sleep starts a moment later, so the answer still leaves this PC. A shutdown lets open programs
// object and stops when other users are signed in. `force` closes everything instead.
Result request(Action action, bool force);

} // namespace tv::power
