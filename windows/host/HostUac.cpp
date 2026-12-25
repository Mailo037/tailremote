#include "HostInternal.h"
#include "SettingsStore.h"
#include <algorithm>
#include <charconv>

// Lets chosen devices of the tailnet answer this PC's approval prompts without opening a session.
namespace tv::host_detail {
namespace {
constexpr auto kLongPoll = std::chrono::seconds(25);
// Phones ask for a longer wait, because every request wakes their radio.
constexpr auto kMaxLongPoll = std::chrono::seconds(120);

const char* promptName(UacPrompt prompt) {
    switch (prompt) {
    case UacPrompt::Confirm: return "confirm";
    case UacPrompt::Credentials: return "credentials";
    case UacPrompt::Unreachable: return "unreachable";
    case UacPrompt::None: break;
    }
    return "none";
}

std::string base64(const std::string& data) {
    static constexpr char digits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((data.size() + 2) / 3 * 4);
    for (size_t i = 0; i < data.size(); i += 3) {
        const auto byte = [&](size_t n) -> uint32_t { return i + n < data.size() ? static_cast<uint8_t>(data[i + n]) : 0; };
        const uint32_t group = byte(0) << 16 | byte(1) << 8 | byte(2);
        out += digits[group >> 18];
        out += digits[group >> 12 & 63];
        out += i + 1 < data.size() ? digits[group >> 6 & 63] : '=';
        out += i + 2 < data.size() ? digits[group & 63] : '=';
    }
    return out;
}

// The device must be on the user's list. The general viewer access does not count here.
bool mayAnswer(HostState& state, const Req& req) {
    const std::string address = peerIP(req);
    if (address.empty()) return false;
    std::lock_guard lock(state.mutex);
    if (tr_access_blocked(&state.access, address.c_str())) return false;
    for (const auto& peer : state.net.peers) {
        if (std::find(peer.ips.begin(), peer.ips.end(), address) == peer.ips.end()) continue;
        return std::find(state.uacPeers.begin(), state.uacPeers.end(), peer.id) != state.uacPeers.end();
    }
    return false;
}

uint64_t number(const Req& req, const char* name) {
    uint64_t out = 0;
    const std::string value = req.get_param_value(name);
    std::from_chars(value.data(), value.data() + value.size(), out);
    return out;
}

Outcome refusal() {
    Outcome out{403};
    out.doc.root().set("error", "This device may not answer approval prompts").set("code", "uac-not-allowed");
    return out;
}

Outcome failure(const char* error, int status) {
    Outcome out{status};
    out.doc.root().set("error", error);
    return out;
}

void send(Res& res, const Outcome& out) {
    res.set_header("Cache-Control", "no-store");
    reply(res, out.doc, out.status);
}
} // namespace

void loadUacPeers(HostState& state) {
    std::vector<std::string> peers;
    const auto doc = settings::read();
    doc.root()["uacPeers"].forEachArray([&](JsonVal id) {
        if (id.isString()) peers.push_back(id.str());
    });
    std::lock_guard lock(state.mutex);
    state.uacPeers = std::move(peers);
}

Outcome waitForUac(HostState& state, uint64_t seen, uint64_t holdSeconds, const std::atomic<bool>* stop,
                   const std::function<bool()>& allowed) {
    if (!allowed()) return refusal();
    const auto most = static_cast<uint64_t>(kMaxLongPoll.count());
    const auto hold = holdSeconds ? std::chrono::seconds(std::min(holdSeconds, most)) : kLongPoll;
    UacAsk ask;
    if (!state.uacWatch.wait(seen, hold, stop, ask)) return failure("Too many devices are waiting", 503);
    // The user may have removed the device in the meantime.
    if (!allowed()) return refusal();
    Outcome out;
    out.doc.root().set("revision", std::to_string(ask.revision))
        .set("id", ask.id ? std::to_string(ask.id) : std::string())
        .set("prompt", promptName(ask.prompt))
        .set("image", base64(ask.image));
    return out;
}

Outcome answerUac(HostState& state, JsonVal body) {
    if (!body.isObject() || !body["allow"].isBool()) return failure("Invalid reply", 400);
    UacReply answer;
    answer.answer = body.boolean("allow") ? UacAnswer::Allow : UacAnswer::Deny;
    std::string code = body.str("code");
    const bool readable = answer.answer == UacAnswer::Deny || decodeUacSecret(code, answer.secret);
    SecureZeroMemory(code.data(), code.size());
    if (!readable) return failure("Invalid code", 400);
    const UacAsk ask = state.uacWatch.current();
    if (!ask.id || body.str("id") != std::to_string(ask.id)) return failure("The prompt is closed", 409);
    if (ask.prompt == UacPrompt::Unreachable) return failure("Turn on Remote Unlock on this PC", 409);
    if (!answerUacPrompt(std::move(answer), ask.pid)) return failure("Another reply is being typed", 409);
    state.uacWatch.answered();
    Outcome out;
    out.doc.root().set("ok", true);
    return out;
}

void registerUacRoutes(http::Server& srv, HostState& state) {
    srv.Get("/api/uac", [&state](const Req& req, Res& res) {
        send(res, waitForUac(state, number(req, "seen"), number(req, "hold"), res.stopFlag,
                             [&] { return mayAnswer(state, req); }));
    });
    srv.Post("/api/uac", [&state](const Req& req, Res& res) {
        if (!mayAnswer(state, req)) return send(res, refusal());
        send(res, answerUac(state, parseBody(req.body).root()));
    });
}
} // namespace tv::host_detail
