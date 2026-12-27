// A viewer in the tailnet reaches a computer without Tailscale through this one.
#include <winsock2.h>
#include <ws2tcpip.h>
#include "HostInternal.h"
#include <cstdio>
#include <string>
#include <thread>
#include <vector>

using namespace tv;
using namespace tv::host_detail;

#define CHECK(cond)                                                                  \
    do {                                                                             \
        if (!(cond)) {                                                               \
            std::fprintf(stderr, "FAIL: %s (%s:%d)\n", #cond, __FILE__, __LINE__);   \
            return false;                                                            \
        }                                                                            \
    } while (0)

namespace {
constexpr const char* kViewer = "100.64.0.99";
const std::string kKey(32, 'a');
const std::string kTheirKey(32, 'b');

struct Reply {
    int status = 0;
    std::string head, body;
    bool has(const std::string& text) const { return head.find(text) != std::string::npos; }
};

Reply ask(int port, const std::string& method, const std::string& path,
          std::vector<std::pair<std::string, std::string>> headers = {}, const std::string& body = {}) {
    Reply out;
    SOCKET fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    sockaddr_in to{};
    to.sin_family = AF_INET;
    to.sin_port = htons(static_cast<uint16_t>(port));
    inet_pton(AF_INET, "127.0.0.1", &to.sin_addr);
    if (connect(fd, reinterpret_cast<sockaddr*>(&to), sizeof(to)) != 0) { closesocket(fd); return out; }
    std::string request = method + " " + path + " HTTP/1.1\r\nHost: win.ts.net:7443\r\nConnection: close\r\nX-Forwarded-For: " + kViewer + "\r\n";
    if (method != "GET") request += "Origin: https://win.ts.net:7443\r\nContent-Length: " + std::to_string(body.size()) + "\r\n";
    for (const auto& [name, value] : headers) request += name + ": " + value + "\r\n";
    request += "\r\n" + body;
    for (size_t sent = 0; sent < request.size();) {
        const int n = send(fd, request.data() + sent, static_cast<int>(request.size() - sent), 0);
        if (n <= 0) break;
        sent += static_cast<size_t>(n);
    }
    std::string raw;
    char buffer[16384];
    for (int n; (n = recv(fd, buffer, sizeof(buffer), 0)) > 0;) raw.append(buffer, static_cast<size_t>(n));
    closesocket(fd);
    const auto split = raw.find("\r\n\r\n");
    if (split == std::string::npos || raw.size() < 12) return out;
    out.status = std::atoi(raw.c_str() + 9);
    out.head = raw.substr(0, split);
    out.body = raw.substr(split + 4);
    return out;
}

bool pureTests() {
    const std::vector<LanInterface> mine{{"", "", "192.168.178.20", "192.168.178.255", "192.168.178.0/24"}};
    auto host = [](std::string ip, std::string port, std::string scheme = "http", std::string url = "") {
        MdnsHost out;
        out.instance = "Studio._tailremote._tcp.local";
        out.properties = {{"name", "Studio"}, {"os", "Windows"}, {"host", std::move(ip)}, {"port", std::move(port)}, {"scheme", std::move(scheme)}};
        if (!url.empty()) out.properties.emplace_back("url", std::move(url));
        return out;
    };
    const auto good = readNearby(host("192.168.178.83", "7444"), mine);
    CHECK(good && good->name == "Studio" && good->os == "windows" && good->port == 7444 && good->id.size() == 16);
    CHECK(!readNearby(host("192.168.178.20", "7444"), mine)); // this computer
    CHECK(!readNearby(host("192.168.5.4", "7444"), mine));    // another network
    CHECK(!readNearby(host("8.8.8.8", "7444"), mine));
    CHECK(!readNearby(host("192.168.178.1", "80"), mine));
    CHECK(!readNearby(host("192.168.178.83", "7444x"), mine));
    CHECK(!readNearby(host("192.168.178.83", "7443", "http", "https://studio.ts.net:7443"), mine));

    std::vector<uint16_t> asked;
    auto open = [&](uint16_t port) { asked.push_back(port); return static_cast<uint16_t>(6000); };
    const std::string sdp = R"({"sdp":"m=video\r\na=candidate:1 1 udp 2122260223 192.168.178.83 50000 typ host generation 0\r\na=candidate:2 1 udp 1 10.0.0.9 50000 typ host\r\na=candidate:x"})";
    const auto changed = relayCandidates(sdp, "192.168.178.83", open, "100.64.0.1");
    CHECK(changed.find("2122260223 100.64.0.1 6000 typ host generation 0") != std::string::npos);
    CHECK(changed.find("192.168.178.83") == std::string::npos && changed.find("10.0.0.9 50000") != std::string::npos);
    CHECK(changed.ends_with("a=candidate:x\"}") && asked == std::vector<uint16_t>{50000});
    CHECK(withoutVia("/api/via/abc/files/upload") == "/api/files/upload" && withoutVia("/api/via/abc") == "/api/via/abc" && withoutVia("/api/x") == "/api/x");
    return true;
}

bool udpTest() {
    auto bound = [](uint16_t& port) {
        SOCKET fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        sockaddr_in at{};
        at.sin_family = AF_INET;
        inet_pton(AF_INET, "127.0.0.1", &at.sin_addr);
        bind(fd, reinterpret_cast<sockaddr*>(&at), sizeof(at));
        int size = sizeof(at);
        getsockname(fd, reinterpret_cast<sockaddr*>(&at), &size);
        port = ntohs(at.sin_port);
        DWORD ms = 1500;
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<char*>(&ms), sizeof(ms));
        return fd;
    };
    uint16_t farPort = 0, port1 = 0, port2 = 0;
    const SOCKET far_ = bound(farPort), one = bound(port1), two = bound(port2);
    std::atomic<bool> allowed{true};
    UdpRelays relays;
    const uint16_t relay = relays.open("127.0.0.1", {"127.0.0.1"}, "127.0.0.1", farPort, [&] { return allowed.load(); });
    CHECK(relay != 0);
    CHECK(relays.open("127.0.0.1", {"127.0.0.1"}, "127.0.0.1", farPort, [] { return true; }) == relay);
    sockaddr_in to{};
    to.sin_family = AF_INET;
    to.sin_port = htons(relay);
    inet_pton(AF_INET, "127.0.0.1", &to.sin_addr);
    auto exchange = [&](SOCKET from, const std::string& text) {
        sendto(from, text.data(), static_cast<int>(text.size()), 0, reinterpret_cast<sockaddr*>(&to), sizeof(to));
        char data[2048];
        sockaddr_in sender{};
        int size = sizeof(sender);
        int n = recvfrom(far_, data, sizeof(data), 0, reinterpret_cast<sockaddr*>(&sender), &size);
        if (n < 0 || std::string(data, static_cast<size_t>(n)) != text) return false;
        const std::string back = "re:" + text;
        sendto(far_, back.data(), static_cast<int>(back.size()), 0, reinterpret_cast<sockaddr*>(&sender), sizeof(sender));
        n = recv(from, data, sizeof(data), 0);
        return n > 0 && std::string(data, static_cast<size_t>(n)) == back;
    };
    // Two sockets of a browser do not get each other's answers.
    CHECK(exchange(one, "a") && exchange(two, "b") && exchange(one, std::string(1400, 'c')));
    // Somebody else in the tailnet cannot use it.
    const uint16_t foreign = relays.open("127.0.0.1", {"100.64.0.5"}, "127.0.0.1", farPort, [] { return true; });
    CHECK(foreign && foreign != relay);
    to.sin_port = htons(foreign);
    CHECK(!exchange(two, "d"));
    // Taking away the access ends it.
    to.sin_port = htons(relay);
    allowed = false;
    Sleep(1600);
    CHECK(!exchange(one, "e"));
    closesocket(far_);
    closesocket(one);
    closesocket(two);
    return true;
}

bool httpTest() {
    HostState between, other;
    between.net.authority = "win.ts.net:7443";
    between.net.ip = "127.0.0.1";
    between.net.selfIps = {"127.0.0.1"};
    TailnetPeer viewer;
    viewer.id = "viewer";
    viewer.dns = "viewer.ts.net";
    viewer.os = "windows";
    viewer.ips = {kViewer};
    between.net.peers = {viewer};
    between.local = [](const Req&) { return false; };
    between.tailscaleProxyVerifier = [](int, int) { return true; };
    between.test = false;
    other.local = [](const Req&) { return false; };
    other.directCfg.enabled = true;
    other.directCfg.token = "A3K9M7";

    http::Server here, there;
    const int port = here.bind_to_any_port("127.0.0.1"), farPort = there.bind_to_any_port("127.0.0.1");
    CHECK(port > 0 && farPort > 0);
    registerTailnetAuth(here, between);
    registerAccessRoutes(here, false, between);
    registerRelayRoutes(here, between);
    registerDirectAuth(there, other);
    registerAccessRoutes(there, true, other);
    std::string seen;
    there.Get("/api/status", [&](const Req& r, Res& res) {
        seen = r.get_header_value("Cookie") + "|" + r.get_header_value("X-Forwarded-For") + "|" + r.get_header_value(TR_VIEWER_HEADER) + "|" + r.get_param_value("a b");
        auto doc = MutJsonDoc::object();
        doc.root().set("name", "Studio");
        reply(res, doc);
    });
    there.Get("/api/displays/{id}/modes", [&](const Req& r, Res& res) { res.set_content(r.segment, "text/plain"); });
    const std::string big(300000, 'x');
    there.Get("/api/files/download", [&](const Req&, Res& res) {
        res.set_header("Content-Disposition", "attachment; filename=\"a.bin\"");
        res.set_content(big, "application/octet-stream");
    });
    there.Post("/api/files/upload", http::Server::StreamHandler([&](const Req& r, Res& res, const http::ContentReader& read) {
        size_t size = 0;
        read([&](const char*, size_t n) { size += n; return true; });
        res.set_content(std::to_string(size) + r.get_header_value("X-Filename"), "text/plain");
    }));
    there.Post("/api/offer", [&](const Req&, Res& res) {
        res.set_content(R"({"sdp":"a=candidate:1 1 udp 9 127.0.0.1 50000 typ host\r\n"})", "application/json");
    });
    std::thread a([&] { here.listen_after_bind(); }), b([&] { there.listen_after_bind(); });
    struct Stop {
        http::Server &one, &two;
        std::thread &a, &b;
        ~Stop() { one.stop(); two.stop(); a.join(); b.join(); }
    } stop{here, there, a, b};

    NearbyDevice device;
    device.id = "0123456789abcdef";
    device.name = "Studio";
    device.ip = "127.0.0.1";
    device.port = static_cast<uint16_t>(farPort);
    device.ms = 1;
    between.nearby.setForTest({device});
    const std::string via = "/api/via/" + device.id;
    using Headers = std::vector<std::pair<std::string, std::string>>;
    const Headers mine{{"X-TailRemote-Viewer", kKey}};

    // Nobody gets through without full control of the computer in between.
    CHECK(ask(port, "GET", via + "/status", mine).status == 403);
    between.access.mode = TR_VIEW;
    CHECK(ask(port, "POST", "/api/access/request", mine).body.find("\"view\"") != std::string::npos);
    auto refused = ask(port, "GET", via + "/status", mine);
    CHECK(refused.status == 403 && !refused.has("X-TailRemote-Relayed"));
    between.access = {};
    between.access.mode = TR_CONTROL;
    CHECK(ask(port, "POST", "/api/access/request", mine).body.find("\"control\"") != std::string::npos);

    // The other computer still wants its own passcode.
    auto locked = ask(port, "GET", via + "/status", mine);
    CHECK(locked.status == 401 && locked.has("X-TailRemote-Relayed: 1") && locked.body.find("authRequired") != std::string::npos);
    Headers json = mine;
    json.emplace_back("Content-Type", "application/json");
    CHECK(ask(port, "POST", via + "/auth", json, R"({"token":"WRONG1"})").status == 401);
    auto signedIn = ask(port, "POST", via + "/auth", json, R"({"token":"A3K9M7"})");
    CHECK(signedIn.status == 200 && signedIn.has("Set-Cookie: tr_via=") && signedIn.has("Path=" + via + "/;") && !signedIn.has("tr_direct"));
    const auto from = signedIn.head.find("tr_via=");
    const std::string cookie = signedIn.head.substr(from, signedIn.head.find(';', from) - from);

    Headers full{{"X-TailRemote-Viewer", kKey}, {"X-TailRemote-Via", kTheirKey}, {"Cookie", "secret=1; " + cookie}};
    CHECK(ask(port, "POST", via + "/access/request", full).body.find("\"control\"") != std::string::npos);
    CHECK(ask(port, "GET", via + "/status?a+b=c%26d", full).body.find("Studio") != std::string::npos);
    CHECK(seen == "tr_direct=A3K9M7||" + kTheirKey + "|c&d");
    CHECK(ask(port, "GET", via + "/displays/%5C%5C.%5CDISPLAY1/modes", full).body == "\\\\.\\DISPLAY1");

    // Large files are streamed in both directions, a download only with cookies.
    Headers download{{"Cookie", cookie + "; tr_download=" + kKey + "; tr_via_download=" + kTheirKey}};
    auto file = ask(port, "GET", via + "/files/download?token=1", download);
    CHECK(file.status == 200 && file.body == big && file.has("a.bin"));
    Headers upload = full;
    upload.emplace_back("X-Filename", "b.bin");
    CHECK(ask(port, "POST", via + "/files/upload", upload, std::string(2000000, 'y')).body == "2000000b.bin");
    Headers offer = full;
    offer.emplace_back("Content-Type", "application/json");
    CHECK(ask(port, "POST", via + "/clipboard", offer, std::string(5 * 1024 * 1024, 'z')).status == 413);

    // The picture goes through a port of the computer in between.
    const auto answer = ask(port, "POST", via + "/offer", offer, "{}");
    CHECK(answer.status == 200 && answer.body.find("127.0.0.1") != std::string::npos && answer.body.find(" 50000 ") == std::string::npos);

    CHECK(ask(port, "GET", "/api/via/ffffffffffffffff/status", full).status == 502);
    CHECK(ask(port, "GET", "/api/via/" + device.id, full).status == 404);
    // Without the access here the way is closed again.
    CHECK(tr_access_block(&between.access, kViewer, "", GetTickCount64()));
    CHECK(ask(port, "GET", via + "/status", full).status == 403);
    return true;
}
} // namespace

int main() {
    WSADATA data{};
    WSAStartup(MAKEWORD(2, 2), &data);
    if (!pureTests() || !udpTest() || !httpTest()) return 1;
    std::puts("test_relay: PASS");
    return 0;
}
