#include "Relay.h"
#include <ws2tcpip.h>
#include <algorithm>
#include <cctype>
#include <charconv>

namespace tv {
namespace {
using Clock = std::chrono::steady_clock;
constexpr auto kSearch = std::chrono::milliseconds(1200);
constexpr auto kSearchAgain = std::chrono::seconds(30);
constexpr auto kMeasureAgain = std::chrono::seconds(4);
constexpr size_t kMaxNearby = 16;
constexpr size_t kMaxRelays = 8;
constexpr size_t kMaxFlows = 8;
constexpr auto kIdle = std::chrono::seconds(30);

std::string idOf(const std::string& instance) {
    uint64_t hash = 14695981039346656037ull;
    for (unsigned char c : instance) hash = (hash ^ static_cast<unsigned char>(std::tolower(c))) * 1099511628211ull;
    char text[17];
    std::snprintf(text, sizeof(text), "%016llx", static_cast<unsigned long long>(hash));
    return text;
}

bool sockaddrOf(const std::string& ip, uint16_t port, sockaddr_in& out) {
    out = {};
    out.sin_family = AF_INET;
    out.sin_port = htons(port);
    return inet_pton(AF_INET, ip.c_str(), &out.sin_addr) == 1;
}

SOCKET udpSocket(const sockaddr_in& bindTo) {
    const SOCKET fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (fd == INVALID_SOCKET) return fd;
    int size = 4 * 1024 * 1024;
    setsockopt(fd, SOL_SOCKET, SO_RCVBUF, reinterpret_cast<const char*>(&size), sizeof(size));
    setsockopt(fd, SOL_SOCKET, SO_SNDBUF, reinterpret_cast<const char*>(&size), sizeof(size));
    // Otherwise one lost receiver makes the next read fail.
    BOOL report = FALSE;
    DWORD ignored = 0;
    constexpr DWORD kReportLostReceivers = _WSAIOW(IOC_VENDOR, 12); // SIO_UDP_CONNRESET
    WSAIoctl(fd, kReportLostReceivers, &report, sizeof(report), nullptr, 0, &ignored, nullptr, nullptr);
    u_long nonBlocking = 1;
    if (ioctlsocket(fd, FIONBIO, &nonBlocking) != 0 ||
        bind(fd, reinterpret_cast<const sockaddr*>(&bindTo), sizeof(bindTo)) != 0) {
        closesocket(fd);
        return INVALID_SOCKET;
    }
    return fd;
}
} // namespace

std::optional<NearbyDevice> readNearby(const MdnsHost& host, const std::vector<LanInterface>& local) {
    // A computer with Tailscale announces that address instead, and is in the list of the tailnet.
    if (host.property("scheme") != "http" || !host.property("url").empty()) return std::nullopt;
    const std::string portText = host.property("port");
    int port = 0;
    const auto [end, error] = std::from_chars(portText.data(), portText.data() + portText.size(), port);
    if (error != std::errc{} || end != portText.data() + portText.size() || port < 1024 || port > 65535) return std::nullopt;
    NearbyDevice device;
    device.ip = host.property("host");
    if (!isSharedLanAddress(device.ip, local)) return std::nullopt;
    device.port = static_cast<uint16_t>(port);
    device.id = idOf(host.instance);
    device.name = host.property("name");
    if (device.name.empty() || device.name.size() > 128) return std::nullopt;
    for (unsigned char c : device.name)
        if (c < 0x20 || c == 0x7f) return std::nullopt;
    const std::string os = host.property("os");
    device.os = os == "Windows" ? "windows" : os == "Linux" ? "linux" : os == "macOS" ? "macos" : "";
    return device;
}

std::vector<NearbyDevice> NearbyDevices::list() {
    std::lock_guard lock(mutex_);
    if (!fixed_ && Clock::now() >= measureAgain_) {
        if (Clock::now() >= searchAgain_) {
            const auto local = wol::activeLanInterfaces();
            std::vector<NearbyDevice> found;
            for (const auto& host : browseDirectMdns(kSearch)) {
                auto device = readNearby(host, local);
                if (device && found.size() < kMaxNearby) found.push_back(std::move(*device));
            }
            // One answer can get lost, so a known one stays as long as it still answers itself.
            for (auto& old : known_) {
                const bool again = std::any_of(found.begin(), found.end(), [&](const auto& d) { return d.id == old.id; });
                if (!again && old.ms && found.size() < kMaxNearby) found.push_back(std::move(old));
            }
            known_ = std::move(found);
            searchAgain_ = Clock::now() + kSearchAgain;
        }
        std::vector<std::thread> workers;
        for (auto& device : known_) workers.emplace_back([&device] { device.ms = answerTime(device.ip, device.port); });
        for (auto& worker : workers) worker.join();
        measureAgain_ = Clock::now() + kMeasureAgain;
    }
    std::vector<NearbyDevice> answering;
    for (const auto& device : known_)
        if (device.ms) answering.push_back(device);
    return answering;
}

std::optional<NearbyDevice> NearbyDevices::find(const std::string& id) {
    auto known = [&]() -> std::optional<NearbyDevice> {
        std::lock_guard lock(mutex_);
        for (const auto& device : known_)
            if (device.id == id) return device;
        return std::nullopt;
    };
    if (auto device = known()) return device;
    // After a restart nobody has searched yet.
    list();
    return known();
}

void NearbyDevices::setForTest(std::vector<NearbyDevice> devices) {
    std::lock_guard lock(mutex_);
    known_ = std::move(devices);
    fixed_ = true;
}

struct UdpRelays::Relay {
    // Each socket of the browser gets one of its own, so that answers find their way back.
    struct Flow {
        sockaddr_in from{};
        SOCKET fd = INVALID_SOCKET;
        Clock::time_point used;
    };
    std::string listenIp, ip;
    std::vector<std::string> callers;
    uint16_t targetPort = 0, port = 0;
    sockaddr_in target{};
    std::vector<in_addr> from;
    std::function<bool()> allowed;
    SOCKET front = INVALID_SOCKET;
    std::vector<Flow> flows;
    std::atomic<bool> stop{false};
    std::atomic<bool> done{false};
    std::thread thread;

    ~Relay() {
        stop = true;
        if (thread.joinable()) thread.join();
        for (auto& flow : flows) closesocket(flow.fd);
        if (front != INVALID_SOCKET) closesocket(front);
    }

    Flow* flowOf(const sockaddr_in& sender) {
        const auto now = Clock::now();
        for (auto& flow : flows)
            if (flow.from.sin_addr.s_addr == sender.sin_addr.s_addr && flow.from.sin_port == sender.sin_port) return &flow;
        const bool known = std::any_of(from.begin(), from.end(), [&](const auto& ip4) { return ip4.s_addr == sender.sin_addr.s_addr; });
        if (!known) return nullptr;
        if (flows.size() >= kMaxFlows) {
            auto oldest = std::min_element(flows.begin(), flows.end(), [](const auto& a, const auto& b) { return a.used < b.used; });
            if (now - oldest->used < std::chrono::seconds(10)) return nullptr;
            closesocket(oldest->fd);
            flows.erase(oldest);
        }
        sockaddr_in any{};
        any.sin_family = AF_INET;
        Flow flow{sender, udpSocket(any), now};
        if (flow.fd == INVALID_SOCKET) return nullptr;
        // Connected, so only the other computer can answer on it.
        if (connect(flow.fd, reinterpret_cast<const sockaddr*>(&target), sizeof(target)) != 0) {
            closesocket(flow.fd);
            return nullptr;
        }
        flows.push_back(flow);
        return &flows.back();
    }

    void run() {
        std::vector<char> packet(65536);
        auto lastUse = Clock::now();
        auto nextCheck = lastUse;
        while (!stop) {
            fd_set ready;
            FD_ZERO(&ready);
            FD_SET(front, &ready);
            for (const auto& flow : flows) FD_SET(flow.fd, &ready);
            timeval limit{0, 250000};
            const int count = select(0, &ready, nullptr, nullptr, &limit);
            const auto now = Clock::now();
            if (now >= nextCheck) {
                if (now - lastUse > kIdle || !allowed()) break;
                nextCheck = now + std::chrono::seconds(1);
            }
            if (count <= 0) continue;
            for (auto& flow : flows) {
                if (!FD_ISSET(flow.fd, &ready)) continue;
                for (int i = 0; i < 64; ++i) {
                    const int size = recv(flow.fd, packet.data(), static_cast<int>(packet.size()), 0);
                    if (size < 0) break;
                    flow.used = lastUse = now;
                    sendto(front, packet.data(), size, 0, reinterpret_cast<const sockaddr*>(&flow.from), sizeof(flow.from));
                }
            }
            if (!FD_ISSET(front, &ready)) continue;
            for (int i = 0; i < 64; ++i) {
                sockaddr_in sender{};
                int length = sizeof(sender);
                const int size = recvfrom(front, packet.data(), static_cast<int>(packet.size()), 0,
                                          reinterpret_cast<sockaddr*>(&sender), &length);
                if (size < 0) break;
                if (auto* flow = flowOf(sender)) {
                    flow->used = now;
                    send(flow->fd, packet.data(), size, 0);
                }
            }
        }
        done = true;
    }
};

UdpRelays::UdpRelays() = default;
UdpRelays::~UdpRelays() = default;

uint16_t UdpRelays::open(const std::string& listenIp, const std::vector<std::string>& callers, const std::string& ip,
                         uint16_t port, std::function<bool()> allowed) {
    std::lock_guard lock(mutex_);
    std::erase_if(relays_, [](const auto& relay) { return relay->done.load(); });
    for (const auto& relay : relays_)
        if (relay->listenIp == listenIp && relay->callers == callers && relay->ip == ip && relay->targetPort == port) return relay->port;
    if (relays_.size() >= kMaxRelays) return 0;
    auto relay = std::make_unique<Relay>();
    sockaddr_in listen{};
    if (!sockaddrOf(listenIp, 0, listen) || !sockaddrOf(ip, port, relay->target)) return 0;
    for (const auto& caller : callers) {
        in_addr address{};
        if (inet_pton(AF_INET, caller.c_str(), &address) == 1) relay->from.push_back(address);
    }
    if (relay->from.empty()) return 0;
    relay->front = udpSocket(listen);
    int length = sizeof(listen);
    if (relay->front == INVALID_SOCKET || getsockname(relay->front, reinterpret_cast<sockaddr*>(&listen), &length) != 0) return 0;
    relay->port = ntohs(listen.sin_port);
    relay->listenIp = listenIp;
    relay->callers = callers;
    relay->ip = ip;
    relay->targetPort = port;
    relay->allowed = std::move(allowed);
    relay->thread = std::thread([raw = relay.get()] { raw->run(); });
    relays_.push_back(std::move(relay));
    return relays_.back()->port;
}

std::string relayCandidates(const std::string& body, const std::string& ip,
                            const std::function<uint16_t(uint16_t port)>& open, const std::string& publicIp) {
    static constexpr std::string_view kMark = "a=candidate:";
    std::string out;
    size_t at = 0;
    for (;;) {
        const size_t start = body.find(kMark, at);
        if (start == std::string::npos) break;
        // foundation component transport priority address port ...
        size_t field = start;
        for (int i = 0; i < 4 && field != std::string::npos; ++i) {
            field = body.find(' ', field);
            if (field != std::string::npos) ++field;
        }
        const size_t addressEnd = field == std::string::npos ? field : body.find(' ', field);
        const size_t portEnd = addressEnd == std::string::npos ? addressEnd : body.find(' ', addressEnd + 1);
        if (portEnd == std::string::npos || portEnd - start > 200) {
            out += body.substr(at, start + kMark.size() - at);
            at = start + kMark.size();
            continue;
        }
        const std::string address = body.substr(field, addressEnd - field);
        int port = 0;
        const char* text = body.data() + addressEnd + 1;
        const auto [end, error] = std::from_chars(text, body.data() + portEnd, port);
        const bool good = error == std::errc{} && end == body.data() + portEnd && port > 0 && port <= 65535;
        const uint16_t relayed = good && address == ip ? open(static_cast<uint16_t>(port)) : 0;
        if (relayed) out += body.substr(at, field - at) + publicIp + " " + std::to_string(relayed);
        else out += body.substr(at, portEnd - at);
        at = portEnd;
    }
    return out + body.substr(at);
}
} // namespace tv
