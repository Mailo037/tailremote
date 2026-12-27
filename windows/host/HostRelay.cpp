#include "HostInternal.h"
#include "WinFs.h"
#include <algorithm>

// Requests for a computer in the local network that has no Tailscale, see Relay.h.
// `/api/via/<id>/...` here is `/api/...` there.
namespace tv::host_detail {
namespace {
constexpr std::string_view kVia = "/api/via/";

bool passesOn(std::string_view name) {
    // What this computer knows about the viewer is not for the other one, and the other way round.
    static constexpr std::string_view kKeep[] = {"accept", "accept-language", "content-type", "range", "user-agent"};
    if (name == "x-tailremote-viewer" || name == "x-tailremote-via") return false;
    return std::find(std::begin(kKeep), std::end(kKeep), name) != std::end(kKeep) ||
           (name.starts_with("x-") && !name.starts_with("x-forwarded") && !name.starts_with("x-real"));
}

std::string cookieValue(const Req& req, const std::string& name) {
    const std::string cookies = "; " + req.get_header_value("Cookie");
    const std::string marker = "; " + name + "=";
    const auto start = cookies.find(marker);
    if (start == std::string::npos) return {};
    const auto from = start + marker.size();
    return cookies.substr(from, cookies.find(';', from) - from);
}

// The sign-in of the other computer, kept apart from every other one.
std::string viaCookie(const std::string& id, const std::string& theirs) {
    const std::string marker = "tr_direct=";
    if (!theirs.starts_with(marker)) return {};
    const std::string value = theirs.substr(marker.size(), theirs.find(';') - marker.size());
    if (value.find_first_of(" ,\"\\") != std::string::npos) return {};
    const bool clear = value.empty() || theirs.find("Max-Age=0") != std::string::npos;
    return "tr_via=" + value + "; Path=/api/via/" + id + "/; HttpOnly; Secure; SameSite=Strict; Max-Age=" +
           (clear ? "0" : "31536000");
}

void pass(HostState& state, const Req& req, Res& res, const http::ContentReader* body) {
    const auto slash = req.segment.find('/');
    const std::string id = req.segment.substr(0, slash);
    if (slash == std::string::npos) return replyError(res, "Not found", 404);

    std::vector<std::string> callers;
    std::string listenIp;
    uint64_t viewer = 0;
    {
        std::lock_guard lock(state.mutex);
        const auto* v = viewerLocked(state, req, false);
        if (!v || v->role != TR_CONTROL) return replyError(res, "Viewer access required", 403);
        viewer = v->id;
        tr_access_live(&state.access, viewer, GetTickCount64());
        const auto caller = peerIP(req);
        callers.push_back(caller);
        for (const auto& peer : state.net.peers)
            if (containsValue(peer.ips, caller)) callers = peer.ips;
        for (const auto& ip : state.net.selfIps)
            if (listenIp.empty() && ip.find(':') == std::string::npos) listenIp = ip;
    }
    const auto device = state.nearby.find(id);
    res.set_header("X-TailRemote-Relayed", "1");
    auto unreachable = [&] {
        auto doc = MutJsonDoc::object();
        doc.root().set("error", "The other computer does not answer").set("code", "relay-no-answer");
        reply(res, doc, 502);
    };
    if (!device) return unreachable();

    const std::string origin = device->ip + ":" + std::to_string(device->port);
    http::Upstream to;
    to.ip = device->ip;
    to.port = device->port;
    to.path = "/api" + req.segment.substr(slash);
    to.headers["Host"] = origin;
    if (req.method != "GET" && req.method != "HEAD") to.headers["Origin"] = "http://" + origin;
    for (const auto& [name, value] : req.headers)
        if (passesOn(name)) to.headers[name] = value;
    std::string cookies;
    if (const auto token = cookieValue(req, "tr_via"); !token.empty()) cookies = "tr_direct=" + token;
    if (const auto key = req.get_header_value("X-TailRemote-Via"); !key.empty()) to.headers[TR_VIEWER_HEADER] = key;
    // A download of the browser cannot send a header.
    else if (const auto download = cookieValue(req, "tr_via_download"); !download.empty() && to.path == "/api/files/download")
        cookies += (cookies.empty() ? "tr_download=" : "; tr_download=") + download;
    if (!cookies.empty()) to.headers["Cookie"] = cookies;

    http::Fields theirs;
    if (!http::forward(req, res, body, to, theirs)) return unreachable();
    for (const char* name : {"content-type", "content-disposition", "retry-after", "cache-control"})
        if (const auto it = theirs.find(name); it != theirs.end()) res.set_header(name, it->second);
    if (const auto it = theirs.find("set-cookie"); it != theirs.end())
        if (auto cookie = viaCookie(id, it->second); !cookie.empty()) res.set_header("Set-Cookie", std::move(cookie));

    if (res.provider || res.body.find("a=candidate:") == std::string::npos) return;
    auto allowed = [&state, viewer] {
        std::lock_guard lock(state.mutex);
        const auto* v = tr_viewer_by_id(&state.access, viewer);
        if (!v || v->role != TR_CONTROL) return false;
        // As long as the picture runs, the viewer is connected here as well.
        tr_access_live(&state.access, viewer, GetTickCount64());
        return true;
    };
    res.body = relayCandidates(res.body, device->ip, [&](uint16_t port) {
        return state.udpRelays.open(listenIp, callers, device->ip, port, allowed);
    }, listenIp);
}
} // namespace

std::string withoutVia(const std::string& path) {
    if (!path.starts_with(kVia)) return path;
    const auto slash = path.find('/', kVia.size());
    return slash == std::string::npos ? path : "/api" + path.substr(slash);
}

void registerRelayRoutes(http::Server& srv, HostState& state) {
    auto handler = [&state](const Req& req, Res& res) { pass(state, req, res, nullptr); };
    srv.Get("/api/via/*", handler);
    srv.Delete("/api/via/*", handler);
    srv.Post("/api/via/*", http::Server::StreamHandler([&state](const Req& req, Res& res, const http::ContentReader& body) {
        pass(state, req, res, &body);
    }));
    // The page itself comes from this computer. It must not start with the status of this one.
    srv.Get("/via/*", [web = state.web](const Req&, Res& res) {
        if (!res.file(fs::join(web, L"index.html"), "text/html; charset=utf-8")) res.status = 404;
    });
}
} // namespace tv::host_detail
