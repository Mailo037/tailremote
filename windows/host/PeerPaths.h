#pragma once
#include "Json.h"
#include "Tailnet.h"
#include <chrono>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace tv {

// How long another computer takes to answer this one, in milliseconds.
struct PeerPath {
    std::string dns;
    std::optional<double> tailscale;
    std::optional<double> lan;
    // The local network also carries TailRemote: Direct Network is on there and answers.
    bool direct = false;
};

struct LanWay {
    std::vector<std::string> addresses;
    uint16_t port = 0; // 0 while Direct Network is off
};

// The addresses of a computer in a network this one is in as well, from its public status.
LanWay lanWay(JsonVal status, const std::vector<LanInterface>& local);

// An address in a network of this computer, but not its own. Virtual networks often have the same one everywhere.
bool isSharedLanAddress(const std::string& ip, const std::vector<LanInterface>& local);
// The best of a few connections in milliseconds, or nothing without an answer.
std::optional<double> answerTime(const std::string& ip, uint16_t port);

// Measures the ways to the other computers of the tailnet, so that the map of a third one can show them.
// Whoever asks cannot choose what is measured, and many questions share one measurement.
class PeerPaths {
public:
    std::vector<PeerPath> measure(const std::vector<TailnetPeer>& peers);

private:
    struct KnownWay {
        std::string dns;
        LanWay way;
        std::chrono::steady_clock::time_point until;
    };
    std::mutex mutex_;
    std::vector<PeerPath> last_;
    std::vector<KnownWay> ways_;
    std::chrono::steady_clock::time_point until_{};
};

} // namespace tv
