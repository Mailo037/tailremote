#pragma once
#include "Json.h"
#include <optional>
#include <string>

namespace tv::cli {
int fail(const std::string& msg);
std::optional<JsonDoc> fetchStatus();
int emitStatus(const JsonDoc& statusDoc, bool includePeers);
int runStatus();
int runStart();
int runStop();
// Commands about devices and updates. The Hub runs them, so they are the same on every system.
bool isHubCommand(const std::string& cmd);
// Starts the Hub with these arguments on this terminal and returns its exit code.
int runHub(const std::wstring& args);
} // namespace tv::cli
