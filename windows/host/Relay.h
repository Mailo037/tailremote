#pragma once
#include "PeerPaths.h"
#include "mdns/DirectMdnsBrowser.h"
#include <winsock2.h>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

// A computer without Tailscale can be reached through this one: its page and its requests go through
// HostRelay.cpp, its picture, sound and input through UdpRelays. Both only for viewers with full
// control of this computer, who could open it here anyway. It still asks for its own passcode, and
// WebRTC stays encrypted between the viewer and that computer.
namespace tv {

// A computer in the local network that has Direct Network on, but no Tailscale.
struct NearbyDevice {
    std::string id;
    std::string name;
    std::string os;
    std::string ip;
    uint16_t port = 0;
    std::optional<double> ms;
};

// Only what is in a network of this computer counts, and never this computer itself.
std::optional<NearbyDevice> readNearby(const MdnsHost& host, const std::vector<LanInterface>& local);

class NearbyDevices {
public:
    // The ones that answer right now. Many questions share one search.
    std::vector<NearbyDevice> list();
    std::optional<NearbyDevice> find(const std::string& id);
    void setForTest(std::vector<NearbyDevice> devices);

private:
    std::mutex mutex_;
    std::vector<NearbyDevice> known_;
    std::chrono::steady_clock::time_point searchAgain_{};
    std::chrono::steady_clock::time_point measureAgain_{};
    bool fixed_ = false;
};

class UdpRelays {
public:
    UdpRelays();
    ~UdpRelays();
    // A port on `listenIp` that leads to `ip:port` for packets from `callers`. The same question gets the
    // same port while it is in use. 0 without a free one. It closes when nobody uses it any more, or when
    // `allowed` says so.
    uint16_t open(const std::string& listenIp, const std::vector<std::string>& callers, const std::string& ip,
                  uint16_t port, std::function<bool()> allowed);

private:
    struct Relay;
    std::mutex mutex_;
    std::vector<std::unique_ptr<Relay>> relays_;
};

// Puts the port of the relay into the answer of the other computer. Leaves everything else as it is.
std::string relayCandidates(const std::string& body, const std::string& ip,
                            const std::function<uint16_t(uint16_t port)>& open, const std::string& publicIp);

} // namespace tv
