#pragma once
#include <chrono>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace tv {

// A computer that announces TailRemote in the local network, see DirectMdns.h.
struct MdnsHost {
    std::string instance;
    std::vector<std::pair<std::string, std::string>> properties;
    std::string property(const std::string& key) const;
};

// Listens for the given time. Empty where Windows is too old for it.
std::vector<MdnsHost> browseDirectMdns(std::chrono::milliseconds duration);

} // namespace tv
