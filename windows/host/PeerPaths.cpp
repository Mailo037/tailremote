#include <winsock2.h>
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <icmpapi.h>
#include "PeerPaths.h"
#include "SmallContainers.h"
#include <algorithm>
#include <cmath>
#include <thread>

namespace tv {
namespace {
using Clock = std::chrono::steady_clock;
constexpr auto kFresh = std::chrono::seconds(4);
constexpr auto kWayFresh = std::chrono::minutes(1);
constexpr DWORD kTimeoutMs = 1200;
constexpr size_t kMaxPeers = 16;
constexpr size_t kMaxAddresses = 4;
// The first connection also wakes the path up, so the best of a few counts.
constexpr int kSamples = 3;

double since(Clock::time_point start) {
    return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

std::optional<double> connectOnce(const std::string& ip, uint16_t port) {
    sockaddr_in to{};
    to.sin_family = AF_INET;
    to.sin_port = htons(port);
    if (inet_pton(AF_INET, ip.c_str(), &to.sin_addr) != 1) return std::nullopt;
    const SOCKET fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (fd == INVALID_SOCKET) return std::nullopt;
    u_long nonBlocking = 1;
    ioctlsocket(fd, FIONBIO, &nonBlocking);
    const auto start = Clock::now();
    bool open = connect(fd, reinterpret_cast<sockaddr*>(&to), sizeof(to)) == 0;
    if (!open && WSAGetLastError() == WSAEWOULDBLOCK) {
        fd_set done, failed;
        FD_ZERO(&done);
        FD_ZERO(&failed);
        FD_SET(fd, &done);
        FD_SET(fd, &failed);
        timeval limit{static_cast<long>(kTimeoutMs / 1000), static_cast<long>(kTimeoutMs % 1000) * 1000};
        open = select(0, nullptr, &done, &failed, &limit) > 0 && FD_ISSET(fd, &done);
    }
    const double ms = since(start);
    closesocket(fd);
    return open ? std::optional(ms) : std::nullopt;
}

std::optional<double> pingOnce(const std::string& ip) {
    in_addr to{};
    if (inet_pton(AF_INET, ip.c_str(), &to) != 1) return std::nullopt;
    const HANDLE icmp = IcmpCreateFile();
    if (icmp == INVALID_HANDLE_VALUE) return std::nullopt;
    char data[8] = {};
    alignas(ICMP_ECHO_REPLY) char answer[sizeof(ICMP_ECHO_REPLY) + sizeof(data) + 64];
    const auto start = Clock::now();
    const DWORD count = IcmpSendEcho(icmp, to.s_addr, data, sizeof(data), nullptr, answer, sizeof(answer), kTimeoutMs);
    const double ms = since(start);
    const bool ok = count > 0 && reinterpret_cast<ICMP_ECHO_REPLY*>(answer)->Status == IP_SUCCESS;
    IcmpCloseHandle(icmp);
    return ok ? std::optional(ms) : std::nullopt;
}

template <class Once>
std::optional<double> best(Once once) {
    std::optional<double> fastest;
    for (int i = 0; i < kSamples; ++i) {
        const auto ms = once();
        if (!ms) break;
        fastest = fastest ? std::min(*fastest, *ms) : *ms;
    }
    if (fastest) fastest = std::max(0.1, std::round(*fastest * 10) / 10);
    return fastest;
}

void measureLan(const LanWay& way, PeerPath& path) {
    for (const auto& ip : way.addresses) {
        if (!way.port) break;
        path.lan = answerTime(ip, way.port);
        path.direct = path.lan.has_value();
        if (path.lan) return;
    }
    // Without Direct Network nothing of TailRemote listens there, but the computer may answer a ping.
    for (const auto& ip : way.addresses) {
        path.lan = best([&] { return pingOnce(ip); });
        if (path.lan) return;
    }
}
} // namespace

std::optional<double> answerTime(const std::string& ip, uint16_t port) {
    return best([&] { return connectOnce(ip, port); });
}

bool isSharedLanAddress(const std::string& ip, const std::vector<LanInterface>& local) {
    uint32_t value = 0;
    if (!wol::parseIPv4(ip, value)) return false;
    const bool isPrivate = (value >> 24) == 10 || (value >> 20) == 0xAC1 || (value >> 16) == 0xC0A8;
    return isPrivate && std::none_of(local.begin(), local.end(), [&](const auto& mine) { return mine.ip == ip; }) &&
           std::any_of(local.begin(), local.end(), [&](const auto& mine) { return wol::ipInSubnet(ip, mine.subnet); });
}

LanWay lanWay(JsonVal status, const std::vector<LanInterface>& local) {
    LanWay way;
    status["lan"].forEachArray([&](JsonVal card) {
        const std::string ip = card.str("ip"), subnet = card.str("subnet");
        const bool sameNetwork = std::any_of(local.begin(), local.end(), [&](const auto& mine) { return wol::subnetsMatch(mine.subnet, subnet); });
        if (sameNetwork && way.addresses.size() < kMaxAddresses && isSharedLanAddress(ip, local)) way.addresses.push_back(ip);
    });
    const auto direct = status["direct"];
    const int port = direct["port"].isInt() ? direct["port"].i32() : 0;
    if (direct.boolean("enabled", false) && port >= 1024 && port <= 65535) way.port = static_cast<uint16_t>(port);
    return way;
}

std::vector<PeerPath> PeerPaths::measure(const std::vector<TailnetPeer>& peers) {
    // Others wait here and then find the fresh result.
    std::lock_guard lock(mutex_);
    if (Clock::now() < until_) return last_;

    struct Job {
        TailnetPeer peer;
        PeerPath path;
        LanWay way;
        bool known = false;
    };
    std::vector<Job> jobs;
    const auto now = Clock::now();
    for (const auto& peer : peers) {
        if (!peer.online || !isDesktopPeer(peer) || jobs.size() >= kMaxPeers) continue;
        Job job;
        job.peer = peer;
        job.path.dns = peer.dns;
        for (const auto& known : ways_) {
            if (known.dns != peer.dns || now >= known.until) continue;
            job.way = known.way;
            job.known = true;
        }
        jobs.push_back(std::move(job));
    }
    const auto local = wol::activeLanInterfaces();
    std::vector<std::thread> workers;
    workers.reserve(jobs.size());
    for (auto& job : jobs) {
        workers.emplace_back([&job, &local] {
            for (const auto& ip : job.peer.ips) {
                if (ip.find(':') != std::string::npos) continue;
                job.path.tailscale = answerTime(ip, 7443);
                break;
            }
            if (!job.path.tailscale) return;
            if (!job.known) {
                const auto status = peerStatus(job.peer.dns);
                if (!status.isObject()) return;
                job.way = lanWay(status.root(), local);
                job.known = true;
            }
            measureLan(job.way, job.path);
        });
    }
    for (auto& worker : workers) worker.join();

    std::vector<KnownWay> ways;
    last_.clear();
    for (auto& job : jobs) {
        if (job.known) {
            auto until = now + kWayFresh;
            for (const auto& old : ways_)
                if (old.dns == job.peer.dns && now < old.until) until = old.until;
            // Ask again at once if it stopped answering there. It may have another address now.
            if (job.path.lan || job.way.addresses.empty()) ways.push_back({job.peer.dns, std::move(job.way), until});
        }
        last_.push_back(std::move(job.path));
    }
    ways_ = std::move(ways);
    until_ = Clock::now() + kFresh;
    return last_;
}
} // namespace tv
