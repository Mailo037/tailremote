#include "HostInternal.h"
#include "SettingsStore.h"
#include <algorithm>
#include <charconv>

// The Android app in the local network, without Tailscale. HostLink.h describes the encryption.
// Every request needs the passcode. Answering prompts, updating and turning off also need the user's consent in the Hub.
namespace tv::host_detail {
namespace {
constexpr size_t kMaxPhones = 16;
constexpr size_t kMaxName = 64;
constexpr uint64_t kShareLifetimeMs = 75'000; // the phone repeats itself every 25 seconds
constexpr uint64_t kMaxHoldSeconds = 120;
constexpr const char* kBinary = "application/octet-stream";

std::string phoneName(std::string name) {
    std::erase_if(name, [](char c) { return static_cast<unsigned char>(c) < 0x20 || c == 0x7f; });
    if (name.size() > kMaxName) {
        size_t end = kMaxName;
        while (end && (static_cast<unsigned char>(name[end]) & 0xc0) == 0x80) --end;
        name.resize(end);
    }
    return name.empty() ? "Android" : name;
}

bool allowedLocked(const HostState& state, const std::string& id) {
    return std::find(state.uacPeers.begin(), state.uacPeers.end(), id) != state.uacPeers.end();
}

// Lets the Hub offer the phone in its list of devices that may answer.
void remember(HostState& state, const std::string& id, std::string name) {
    std::vector<LanPhone> phones;
    {
        std::lock_guard lock(state.mutex);
        auto& known = state.lanPhones;
        const auto it = std::find_if(known.begin(), known.end(), [&](const LanPhone& p) { return p.id == id; });
        if (it != known.end()) {
            if (it->name == name) return;
            it->name = std::move(name);
        } else {
            if (known.size() >= kMaxPhones) {
                const auto old = std::find_if(known.begin(), known.end(),
                                              [&](const LanPhone& p) { return !allowedLocked(state, p.id); });
                if (old == known.end()) return;
                known.erase(old);
            }
            known.push_back({id, std::move(name)});
        }
        phones = known;
    }
    if (state.test) return;
    settings::update([&](MutJsonVal root) {
        auto rows = root.addArr("lanPhones");
        for (const auto& phone : phones) rows.pushObj().set("id", phone.id).set("name", phone.name);
    });
}

Outcome refusal(int status, const char* code, const char* error) {
    Outcome out{status};
    out.doc.root().set("error", error).set("code", code);
    return out;
}

bool isIPv4(const std::string& address) {
    return !address.empty() && address.find('.') != std::string::npos &&
           address.find_first_not_of("0123456789.") == std::string::npos;
}

std::string shareUrl(const SharedPhone& phone) {
    return "http://" + phone.address + ":" + std::to_string(phone.port) + "/t/" + phone.code;
}

// The phone says that it shares its screen, or with port 0 that it stopped. The address is the one the
// request came from, so nobody can send the user of this PC somewhere else.
Outcome noteShare(HostState& state, const std::string& id, std::string name, const std::string& address, JsonVal body) {
    const int64_t port = body.i64("port");
    const std::string code = body.str("code");
    const bool codeOk = code.size() >= 4 && code.size() <= 32 &&
                        std::all_of(code.begin(), code.end(), [](char c) { return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z'); });
    if (port && (port < 1024 || port > 65535 || !codeOk || !isIPv4(address))) return refusal(400, "invalid", "Invalid request");
    const uint64_t now = GetTickCount64();
    std::lock_guard lock(state.mutex);
    std::erase_if(state.sharedPhones, [&](const SharedPhone& p) { return p.id == id || now - p.seenAtMs > kShareLifetimeMs; });
    if (port) {
        if (state.sharedPhones.size() >= kMaxPhones) return refusal(429, "too-many", "Too many phones");
        state.sharedPhones.push_back({id, std::move(name), address, code, static_cast<int>(port), now});
        state.phoneAsks.sharing(id);
    }
    Outcome out;
    out.doc.root().set("ok", true);
    return out;
}

// Numbers travel as strings, because JSON numbers lose digits on the way.
uint64_t numberOf(const std::string& text) {
    uint64_t out = 0;
    std::from_chars(text.data(), text.data() + text.size(), out);
    return out;
}

// The phone waits here until the user of this PC wants to see its screen.
Outcome waitForAsk(HostState& state, const std::string& id, uint64_t seen, uint64_t holdSeconds,
                   const std::atomic<bool>* stop, const std::function<bool()>& allowed) {
    uint64_t open = 0;
    if (!state.phoneAsks.wait(id, seen, std::chrono::seconds(std::min(holdSeconds, kMaxHoldSeconds)), stop, open))
        return refusal(503, "too-many", "Too many devices are waiting");
    if (!allowed()) return refusal(403, "not-allowed", "This device may not ask this PC");
    Outcome out;
    out.doc.root().set("ask", open ? std::to_string(open) : std::string());
    return out;
}

Outcome declineAsk(HostState& state, const std::string& id, JsonVal body) {
    state.phoneAsks.decline(id, numberOf(body.str("ask")));
    Outcome out;
    out.doc.root().set("ok", true);
    return out;
}

const char* askStateName(PhoneAskState state) {
    switch (state) {
    case PhoneAskState::Waiting: return "waiting";
    case PhoneAskState::Seen: return "seen";
    case PhoneAskState::Declined: return "declined";
    case PhoneAskState::Sharing: return "sharing";
    case PhoneAskState::Gone: break;
    }
    return "gone";
}

struct TailnetPhone {
    std::string id, name, address;
};

// Tailscale proves which device asks. An empty id for everything that is not an Android device.
TailnetPhone tailnetPhone(HostState& state, const Req& req) {
    const std::string from = peerIP(req);
    TailnetPhone out;
    std::lock_guard lock(state.mutex);
    if (from.empty() || tr_access_blocked(&state.access, from.c_str())) return out;
    for (const auto& peer : state.net.peers) {
        if (std::find(peer.ips.begin(), peer.ips.end(), from) == peer.ips.end()) continue;
        if (_stricmp(peer.os.c_str(), "android") != 0) break;
        out.id = peer.id;
        out.name = peer.name;
        const auto ip = std::find_if(peer.ips.begin(), peer.ips.end(), isIPv4);
        if (ip != peer.ips.end()) out.address = *ip;
        break;
    }
    return out;
}

bool knownPhone(HostState& state, const std::string& id) {
    std::lock_guard lock(state.mutex);
    return std::any_of(state.lanPhones.begin(), state.lanPhones.end(), [&](const LanPhone& p) { return p.id == id; }) ||
           std::any_of(state.net.peers.begin(), state.net.peers.end(), [&](const TailnetPeer& p) {
               return p.id == id && _stricmp(p.os.c_str(), "android") == 0;
           });
}

Outcome hostStatus(HostState& state, const std::string& phone) {
    Outcome out;
    out.doc.root().set("name", deviceName()).set("platform", "windows");
    writeUpdateStatus(out.doc.root().addObj("update"), state.updaterMgr.snapshot());
    // Lets the phone wake this PC later.
    writeLanList(out.doc.root().addArr("lan"), wol::activeLanInterfaces());
    writePowerActions(out.doc.root().addArr("power"));
    writeSharedPhones(state, out.doc.root().addArr("phones"), phone);
    return out;
}

Outcome checkForUpdate(HostState& state) {
    const auto check = state.updaterMgr.checkNow(resolvedLanguage(), true, skippedUpdateVersion());
    Outcome out;
    out.doc.root().set("ok", check.ok).set("updateAvailable", check.updateAvailable).set("error", check.error);
    writeUpdateStatus(out.doc.root().addObj("update"), state.updaterMgr.snapshot());
    return out;
}

Outcome installUpdate(HostState& state) {
    if (!state.updaterMgr.installAvailable()) return refusal(409, "no-update", "No update available.");
    Outcome out;
    writeUpdateStatus(out.doc.root().addObj("update"), state.updaterMgr.snapshot());
    return out;
}

Outcome dispatch(HostState& state, const Req& req, const std::atomic<bool>* stop, const HostLink::Message& message) {
    const auto doc = JsonDoc::parse(message.text);
    const auto body = doc.root();
    if (!body.isObject()) return refusal(400, "invalid", "Invalid request");
    std::string token;
    {
        std::lock_guard lock(state.mutex);
        const std::string address = directPeerIP(req);
        if (tr_access_blocked(&state.access, address.c_str())) return refusal(403, "blocked", "This device is blocked");
        token = state.directCfg.token;
    }
    if (const int status = checkDirectToken(state, req, body.str("token")); status != 200)
        return refusal(status, "wrong-passcode", "Wrong passcode");
    state.link.trust(message);

    const std::string action = body.str("action");
    const std::string id = "lan:" + message.device;
    // Presence is an explicit, low-cost announcement from the beta phone app. It is kept
    // separate from status so an ordinary host check does not add a phone by accident.
    if (action == "presence") {
        remember(state, id, phoneName(body.str("name")));
        return hostStatus(state, id);
    }
    if (action == "status") return hostStatus(state, id);
    if (action == "system") return systemInfo();
    if (action == "share") return noteShare(state, id, phoneName(body.str("name")), directPeerIP(req), body);

    // Showing its own screen gives the phone no power over this PC, so the passcode is enough.
    if (action == "asks") {
        return waitForAsk(state, id, numberOf(body.str("seen")),
                          static_cast<uint64_t>(std::max<int64_t>(0, body.i64("hold"))), stop, [&] {
            std::lock_guard lock(state.mutex);
            return state.directCfg.enabled && state.directCfg.token == token;
        });
    }
    if (action == "decline") return declineAsk(state, id, body);

    const auto allowed = [&] {
        std::lock_guard lock(state.mutex);
        // A new passcode or switching off Direct Network also ends requests that already wait.
        return allowedLocked(state, id) && state.directCfg.enabled && state.directCfg.token == token;
    };
    remember(state, id, phoneName(body.str("name")));
    if (action == "uac") {
        return waitForUac(state, numberOf(body.str("seen")), static_cast<uint64_t>(std::max<int64_t>(0, body.i64("hold"))), stop, allowed);
    }
    if (!allowed()) return refusal(403, "uac-not-allowed", "This device may not control this PC");
    if (action == "answer") return answerUac(state, body);
    if (action == "check") return checkForUpdate(state);
    if (action == "install") return installUpdate(state);
    if (action == "awake") return changeAwake(state, body);
    if (action == "tailscale") return updateTailscale(state);
    if (action == "power") return changePower(state, body["power"]);
    return refusal(400, "invalid", "Invalid request");
}
} // namespace

void writeSharedPhones(HostState& state, MutJsonVal arr, const std::string& except) {
    const uint64_t now = GetTickCount64();
    std::lock_guard lock(state.mutex);
    for (const auto& phone : state.sharedPhones) {
        if (phone.id == except || now - phone.seenAtMs > kShareLifetimeMs) continue;
        arr.pushObj().set("id", phone.id).set("name", phone.name).set("lan", phone.id.starts_with("lan:"))
            .set("url", shareUrl(phone));
    }
}

// The same for phones that reach this PC through Tailscale, which proves who is asking.
void registerPhoneRoutes(http::Server& srv, HostState& state) {
    srv.Post("/api/phone/share", [&state](const Req& req, Res& res) {
        const TailnetPhone phone = tailnetPhone(state, req);
        if (phone.id.empty()) return replyError(res, "Only for phones", 403);
        const auto body = parseBody(req.body);
        if (!body || !body.root().isObject()) return replyError(res, "Invalid request", 400);
        Outcome out = noteShare(state, phone.id, phoneName(phone.name), phone.address, body.root());
        reply(res, out.doc, out.status);
    });
    srv.Get("/api/phone/asks", [&state](const Req& req, Res& res) {
        const TailnetPhone phone = tailnetPhone(state, req);
        if (phone.id.empty()) return replyError(res, "Only for phones", 403);
        Outcome out = waitForAsk(state, phone.id, numberOf(req.get_param_value("seen")),
                                 numberOf(req.get_param_value("hold")), res.stopFlag,
                                 [&] { return tailnetPhone(state, req).id == phone.id; });
        res.set_header("Cache-Control", "no-store");
        reply(res, out.doc, out.status);
    });
    srv.Post("/api/phone/decline", [&state](const Req& req, Res& res) {
        const TailnetPhone phone = tailnetPhone(state, req);
        if (phone.id.empty()) return replyError(res, "Only for phones", 403);
        const auto body = parseBody(req.body);
        if (!body || !body.root().isObject()) return replyError(res, "Invalid request", 400);
        Outcome out = declineAsk(state, phone.id, body.root());
        reply(res, out.doc, out.status);
    });

    // For the Hub: asks a phone to share its screen, and tells how that goes.
    srv.Post("/api/phone/ask", [&state](const Req& req, Res& res) {
        if (!state.local(req)) return replyError(res, "Local access required", 403);
        const auto body = parseBody(req.body);
        if (!body || !body.root().isObject()) return replyError(res, "Invalid request", 400);
        auto doc = MutJsonDoc::object();
        if (const uint64_t cancelled = numberOf(body.root().str("cancel"))) {
            state.phoneAsks.cancel(cancelled);
            doc.root().set("ok", true);
            return reply(res, doc);
        }
        const std::string id = body.root().str("id");
        if (!knownPhone(state, id)) return replyError(res, "Unknown phone", 404);
        const uint64_t ask = state.phoneAsks.ask(id);
        if (!ask) return replyError(res, "Too many open questions", 429);
        doc.root().set("ask", std::to_string(ask));
        reply(res, doc);
    });
    srv.Get("/api/phone/ask", [&state](const Req& req, Res& res) {
        if (!state.local(req)) return replyError(res, "Local access required", 403);
        std::string id;
        const PhoneAskState now = state.phoneAsks.state(numberOf(req.get_param_value("ask")), &id);
        auto doc = MutJsonDoc::object();
        doc.root().set("state", askStateName(now));
        if (now == PhoneAskState::Sharing) {
            std::lock_guard lock(state.mutex);
            for (const auto& phone : state.sharedPhones)
                if (phone.id == id) doc.root().set("url", shareUrl(phone));
        }
        reply(res, doc);
    });
}

void loadLink(HostState& state) {
    const auto doc = settings::read();
    std::string key = doc.root().str("linkKey");
    bool created = false;
    if (!state.link.load(key, created)) return;
    if (created) settings::update([&](MutJsonVal root) { root.set("linkKey", key); });
    SecureZeroMemory(key.data(), key.size());
    std::lock_guard lock(state.mutex);
    state.lanPhones.clear();
    doc.root()["lanPhones"].forEachArray([&](JsonVal phone) {
        if (state.lanPhones.size() < kMaxPhones && phone.isObject() && phone.str("id").starts_with("lan:"))
            state.lanPhones.push_back({phone.str("id"), phoneName(phone.str("name"))});
    });
}

void registerLinkRoutes(http::Server& srv, HostState& state) {
    srv.Post("/api/link/hello", [&state](const Req& req, Res& res) {
        std::string answer = state.link.hello(req.body);
        if (answer.empty()) return replyError(res, "Invalid request", 400);
        res.set_header("Cache-Control", "no-store");
        res.set_content(std::move(answer), kBinary);
    });
    srv.Post("/api/link", [&state](const Req& req, Res& res) {
        HostLink::Message message;
        std::string answer;
        if (state.link.open(req.body, message)) {
            Outcome out = dispatch(state, req, res.stopFlag, message);
            SecureZeroMemory(message.text.data(), message.text.size());
            answer = state.link.seal(message, "{\"status\":" + std::to_string(out.status) + ",\"body\":" +
                                                  out.doc.dump() + "}");
        }
        if (answer.empty()) {
            // After a restart of this PC, or for a repeated request. The phone says hello again.
            auto doc = MutJsonDoc::object();
            doc.root().set("error", "Unknown session").set("code", "link-expired");
            return reply(res, doc, 401);
        }
        res.set_header("Cache-Control", "no-store");
        res.set_content(std::move(answer), kBinary);
    });
}
} // namespace tv::host_detail
