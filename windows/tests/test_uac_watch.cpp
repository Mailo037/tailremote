#include <winsock2.h>
#include <ws2tcpip.h>
#include "HostInternal.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <thread>

using namespace tv;
using namespace tv::host_detail;

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::fprintf(stderr, "FAIL: %s (%s:%d)\n", #cond, __FILE__, __LINE__); \
            std::exit(1);                                                        \
        }                                                                        \
    } while (0)

namespace {

constexpr const char* kLaptop = "100.64.0.20";
constexpr const char* kPhone = "100.64.0.30";

int g_captures = 0;
std::string fakeCapture(DWORD) {
    ++g_captures;
    return "jpg";
}

struct Reply {
    int status = 0;
    JsonDoc json;
};

Reply ask(int port, const std::string& method, const std::string& path, const char* from, const std::string& body = {},
          const std::string& host = "win.ts.net:7443") {
    Reply out;
    SOCKET fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(port));
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
    CHECK(connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0);
    const std::string request = method + " " + path + " HTTP/1.1\r\nHost: " + host + "\r\nOrigin: https://" + host +
                                "\r\nX-Forwarded-For: " + from + "\r\nConnection: close\r\nContent-Length: " +
                                std::to_string(body.size()) + "\r\n\r\n" + body;
    CHECK(send(fd, request.data(), static_cast<int>(request.size()), 0) == static_cast<int>(request.size()));
    std::string raw;
    char buf[4096];
    for (int n; (n = recv(fd, buf, sizeof(buf), 0)) > 0;) raw.append(buf, static_cast<size_t>(n));
    closesocket(fd);
    const size_t end = raw.find("\r\n\r\n");
    if (end == std::string::npos) return out;
    out.status = std::atoi(raw.c_str() + raw.find(' ') + 1);
    out.json = JsonDoc::parse(raw.substr(end + 4));
    return out;
}

void testWatch() {
    UacWatch watch;
    CHECK(!watch.watched());
    UacAsk seen;
    CHECK(watch.wait(0, std::chrono::seconds(5), nullptr, seen));
    CHECK(watch.watched() && seen.prompt == UacPrompt::None && seen.id == 0 && seen.revision != 0);

    // One call lets the prompt fade in, the next one announces it.
    g_captures = 0;
    watch.update(UacPrompt::Confirm, 7, fakeCapture);
    CHECK(watch.current().prompt == UacPrompt::None && g_captures == 0);
    watch.update(UacPrompt::Confirm, 7, fakeCapture);
    const UacAsk first = watch.current();
    CHECK(first.prompt == UacPrompt::Confirm && first.id && first.revision != seen.revision && first.image == "jpg");
    watch.update(UacPrompt::Confirm, 7, fakeCapture);
    CHECK(watch.current().revision == first.revision && g_captures == 1);

    // A second prompt right after the first one gets another id.
    watch.update(UacPrompt::Credentials, 8, fakeCapture);
    CHECK(watch.current().prompt == UacPrompt::None && !watch.current().id);
    watch.update(UacPrompt::Credentials, 8, fakeCapture);
    const UacAsk second = watch.current();
    CHECK(second.id && second.id != first.id);

    // Windows refused the reply: same prompt, new revision.
    watch.answered();
    watch.update(UacPrompt::Credentials, 8, fakeCapture);
    CHECK(watch.current().revision == second.revision);
    Sleep(2600);
    watch.update(UacPrompt::Credentials, 8, fakeCapture);
    CHECK(watch.current().id == second.id && watch.current().revision != second.revision);

    watch.update(UacPrompt::None, 0, fakeCapture);
    CHECK(watch.current().prompt == UacPrompt::None && !watch.current().id && watch.current().image.empty());

    // A prompt the host cannot read is announced without a picture.
    g_captures = 0;
    watch.update(UacPrompt::Unreachable, 9, fakeCapture);
    watch.update(UacPrompt::Unreachable, 9, fakeCapture);
    CHECK(watch.current().prompt == UacPrompt::Unreachable && g_captures == 0);
}

void testRoutes() {
    HostState state;
    state.net.authority = "win.ts.net:7443";
    for (const auto& [id, ip] : {std::pair{"laptop", kLaptop}, std::pair{"phone", kPhone}}) {
        TailnetPeer peer;
        peer.id = id;
        peer.ips = {ip};
        peer.os = peer.id == "phone" ? "android" : "windows";
        state.net.peers.push_back(peer);
    }
    state.tailscaleProxyVerifier = [](int, int) { return true; };
    state.local = [](const Req&) { return false; };

    http::Server srv;
    const int port = srv.bind_to_any_port("127.0.0.1");
    CHECK(port > 0);
    registerTailnetAuth(srv, state);
    registerAccessRoutes(srv, false, state);
    registerUacRoutes(srv, state);
    registerPhoneRoutes(srv, state);
    std::thread serving([&] { srv.listen_after_bind(); });

    // Full control over sessions is not enough. The device has to be on the list.
    CHECK(state.access.mode == TR_CONTROL);
    const Reply refused = ask(port, "GET", "/api/uac", kLaptop);
    CHECK(refused.status == 403 && refused.json.root().str("code") == "uac-not-allowed");
    CHECK(ask(port, "POST", "/api/uac", kLaptop, "{\"id\":\"1\",\"allow\":true}").status == 403);
    CHECK(!state.uacWatch.watched());

    {
        std::lock_guard lock(state.mutex);
        state.uacPeers = {"laptop"};
    }
    CHECK(ask(port, "GET", "/api/uac", kPhone).status == 403);
    const Reply idle = ask(port, "GET", "/api/uac", kLaptop);
    CHECK(idle.status == 200 && idle.json.root().str("prompt") == "none" && idle.json.root().str("id").empty());
    CHECK(state.uacWatch.watched());

    // The waiting request answers as soon as the prompt opens.
    const std::string seen = idle.json.root().str("revision");
    std::thread opener([&] {
        Sleep(300);
        state.uacWatch.update(UacPrompt::Credentials, 7, fakeCapture);
        state.uacWatch.update(UacPrompt::Credentials, 7, fakeCapture);
    });
    const uint64_t started = GetTickCount64();
    const Reply opened = ask(port, "GET", "/api/uac?seen=" + seen, kLaptop);
    opener.join();
    CHECK(opened.status == 200 && GetTickCount64() - started < 5000);
    CHECK(opened.json.root().str("prompt") == "credentials" && opened.json.root().str("image") == "anBn");

    // A device may choose how long the answer can take, and counts as waiting for all of it.
    const std::string held = "/api/uac?hold=1&seen=" + std::to_string(state.uacWatch.current().revision);
    const uint64_t holding = GetTickCount64();
    CHECK(ask(port, "GET", held, kLaptop).status == 200);
    CHECK(GetTickCount64() - holding >= 900 && GetTickCount64() - holding < 5000);
    CHECK(state.uacWatch.watched());

    CHECK(ask(port, "POST", "/api/uac", kLaptop, "{\"id\":\"1\",\"allow\":true}").status == 409);
    CHECK(ask(port, "POST", "/api/uac", kLaptop, "{\"id\":\"1\"}").status == 400);
    CHECK(ask(port, "POST", "/api/uac", kLaptop, "{\"id\":\"1\",\"allow\":true,\"code\":\"a\\tb\"}").status == 400);

    // Blocking a device also takes this away.
    {
        std::lock_guard lock(state.mutex);
        CHECK(tr_access_block(&state.access, kLaptop, "", 0));
    }
    CHECK(ask(port, "GET", "/api/uac", kLaptop).status == 403);
    CHECK(tr_access_unblock(&state.access, kLaptop));

    // The user of this PC asks the phone for its screen, also when viewers have to ask for access.
    state.access.mode = TR_ASK;
    CHECK(ask(port, "GET", "/api/phone/asks", kLaptop).status == 403);
    CHECK(ask(port, "POST", "/api/phone/ask", kPhone, "{\"id\":\"phone\"}").status == 403);
    CHECK(ask(port, "GET", "/api/phone/ask?ask=1", kPhone).status == 403);
    const std::string question = std::to_string(state.phoneAsks.ask("phone"));
    const Reply heard = ask(port, "GET", "/api/phone/asks?hold=20", kPhone);
    CHECK(heard.status == 200 && heard.json.root().str("ask") == question);
    CHECK(ask(port, "POST", "/api/phone/share", kPhone, "{\"port\":7444,\"code\":\"A3K9M7\"}").status == 200);
    CHECK(state.phoneAsks.state(std::stoull(question)) == PhoneAskState::Sharing);
    const std::string again = std::to_string(state.phoneAsks.ask("phone"));
    CHECK(ask(port, "POST", "/api/phone/decline", kPhone, "{\"ask\":\"" + again + "\"}").status == 200);
    CHECK(state.phoneAsks.state(std::stoull(again)) == PhoneAskState::Declined);

    // A waiting device must not hold up the shutdown.
    std::thread waiting([&] {
        ask(port, "GET", "/api/uac?seen=" + std::to_string(state.uacWatch.current().revision), kLaptop);
    });
    Sleep(300);
    const uint64_t stopping = GetTickCount64();
    srv.stop();
    serving.join();
    waiting.join();
    CHECK(GetTickCount64() - stopping < 3000);
}

void testCapture() {
    HWND window = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, L"STATIC", L"", WS_POPUP, 0, 0, 300, 200, nullptr,
                                  nullptr, nullptr, nullptr);
    CHECK(window);
    CHECK(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)));
    const std::string image = captureWindowJpeg(window);
    DestroyWindow(window);
    CHECK(image.size() > 100 && image.starts_with("\xFF\xD8\xFF"));
    CHECK(captureUacPrompt(0xFFFFFFFC).empty());
    CoUninitialize();
}

} // namespace

int main() {
    testWatch();
    testRoutes();
    testCapture();
    std::puts("test_uac_watch: OK");
    return 0;
}
