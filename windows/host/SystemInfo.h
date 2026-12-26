#pragma once
#include "Json.h"

// What the Android app shows on the info page of this PC: Windows, memory, drives, load and Tailscale.
namespace tv::sysinfo {

// Takes up to a few seconds, because Tailscale asks its server for the newest version.
void write(MutJsonVal out);

struct Result {
    int status = 200;
    const char* code = "";
    std::string error;
};

// Tailscale's own service installs the update, so this needs no administrator prompt. The connection
// drops for a moment while Tailscale restarts.
Result updateTailscale();

} // namespace tv::sysinfo
