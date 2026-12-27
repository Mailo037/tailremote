#include "HostInternal.h"
#include "SettingsStore.h"

namespace tv::host_detail {
namespace {
void expireLocked(HostState& state) {
    const auto now = GetTickCount64();
    for (const auto& [_, active] : state.sessions)
        tr_access_live(&state.access, active.viewerId, now);
    tr_access_expire(&state.access, now);
}

std::string viewerKey(const Req& req) {
    auto key = req.get_header_value(TR_VIEWER_HEADER);
    // A native browser download cannot attach a custom request header.
    if (key.empty() && withoutVia(req.path) == "/api/files/download") {
        std::string cookies = "; " + req.get_header_value("Cookie");
        const std::string marker = "; tr_download=";
        auto pos = cookies.find(marker);
        if (pos != std::string::npos) {
            pos += marker.size();
            key = cookies.substr(pos, cookies.find(';', pos) - pos);
        }
    }
    return key;
}

// The other Tailscale address of the same device, or empty.
std::string aliasLocked(const HostState& state, const std::string& address) {
    for (const auto& peer : state.net.peers) {
        if (std::find(peer.ips.begin(), peer.ips.end(), address) == peer.ips.end()) continue;
        for (const auto& ip : peer.ips)
            if (ip != address) return ip;
    }
    return {};
}

bool saveBlocked(const HostState& state, const tr_access& access) {
    return state.test || settings::update([&](MutJsonVal root) {
        auto rows = root.addArr("blockedDevices");
        for (const auto& b : access.blocked)
            if (*b.address) rows.pushObj().set("address", b.address).set("alias", b.alias);
    });
}
}

tr_viewer* viewerLocked(HostState& state, const Req& req, bool direct) {
    expireLocked(state);
    return tr_access_find(&state.access, (direct ? directPeerIP(req) : peerIP(req)).c_str(),
                          direct, viewerKey(req).c_str());
}

void loadAccessSettings(HostState& state) {
    auto doc = settings::read();
    const auto mode = tr_parse_role(doc.root().str("viewerAccess", "control").c_str());
    state.access.mode = tr_admitted(mode) ? mode : TR_ASK;
    doc.root()["blockedDevices"].forEachArray([&](JsonVal row) {
        tr_access_block(&state.access, row.str("address").c_str(), row.str("alias").c_str(), 0);
    });
}

void writeAccessStatusLocked(HostState& state, MutJsonVal payload) {
    expireLocked(state);
    payload.set("accessMode", tr_role_name(state.access.mode));
    auto rows = payload.addArr("viewers");
    for (const auto& v : state.access.entries) {
        if (!v.id || v.role == TR_DENIED) continue;
        rows.pushObj().set("id", v.id).set("address", v.address)
            .set("direct", v.direct).set("role", tr_role_name(v.role));
    }
    auto blocked = payload.addArr("blocked");
    for (const auto& b : state.access.blocked)
        if (*b.address) blocked.push(b.address);
}

void registerAccessRoutes(http::Server& srv, bool direct, HostState& state) {
    using Result = http::Server::HandlerResponse;
    srv.set_request_guard([&state, direct](const Req& req, Res& res) {
        if (!req.path.starts_with("/api/") || (!direct && state.local(req)) ||
            tr_access_public(req.method.c_str(), req.path.c_str()) ||
            tr_peer_switch(direct, req.method.c_str(), req.path.c_str(), req.get_header_value(TR_VIEWER_HEADER).c_str()) ||
            // Has its own, stricter list of devices.
            (!direct && req.path == "/api/uac") ||
            // Only for Android devices of the tailnet, which prove who they are.
            (!direct && req.path.starts_with("/api/phone/")) ||
            (direct && req.path.starts_with("/api/link")) ||
            req.path == "/api/access/request" || (direct && req.path == "/api/auth"))
            return Result::Unhandled;
        std::lock_guard lock(state.mutex);
        auto* v = viewerLocked(state, req, direct);
        if (v && tr_access_permits(v->role, req.path.c_str())) {
            if (req.path == "/api/files/upload" || req.path == "/api/files/download") {
                res.transferAllowed = [&state, id = v->id] {
                    std::lock_guard transferLock(state.mutex);
                    auto* current = tr_viewer_by_id(&state.access, id);
                    return current && current->role == TR_CONTROL;
                };
            }
            return Result::Unhandled;
        }
        auto doc = MutJsonDoc::object();
        doc.root().set("error", "Viewer access required").set("code", "access-denied");
        reply(res, doc, 403);
        return Result::Handled;
    });
    auto request = [&state, direct](const Req& req, Res& res) {
        std::lock_guard lock(state.mutex);
        auto* v = viewerLocked(state, req, direct);
        if (!v && req.method == "POST") {
            auto owner = direct ? directPeerIP(req) : peerIP(req);
            v = tr_access_request(&state.access, owner.c_str(), direct, viewerKey(req).c_str(), GetTickCount64());
            if (!v) return replyError(res, "Invalid request or viewer limit reached", 429);
        }
        auto doc = MutJsonDoc::object();
        doc.root().set("role", v ? tr_role_name(v->role) : "denied");
        if (v) doc.root().set("id", v->id);
        reply(res, doc);
    };
    srv.Get("/api/access/request", request);
    srv.Post("/api/access/request", request);
    if (direct) return;
    srv.Post("/api/access", [&state](const Req& req, Res& res) {
        if (!state.local(req)) return replyError(res, "Local access required", 403);
        auto doc = parseBody(req.body);
        auto body = doc.root();
        if (!body.isObject()) return replyError(res, "Invalid access request", 400);
        std::vector<std::shared_ptr<Session>> removed;
        std::unique_lock lock(state.mutex);
        if (body["mode"].isString()) {
            auto mode = tr_parse_role(body.str("mode").c_str());
            if (!tr_admitted(mode) && mode != TR_ASK) return replyError(res, "Invalid access mode", 400);
            if (!state.test && !settings::update([mode](MutJsonVal root) {
                root.set("viewerAccess", tr_role_name(mode));
            })) return replyError(res, "Could not save access settings", 500);
            state.access.mode = mode;
        } else if (body["unblock"].isString()) {
            auto next = state.access;
            if (!tr_access_unblock(&next, body.str("unblock").c_str())) return replyError(res, "Unknown device", 400);
            if (!saveBlocked(state, next)) return replyError(res, "Could not save access settings", 500);
            state.access = next;
        } else if (body.str("role") == "blocked") {
            expireLocked(state);
            auto next = state.access;
            const auto* v = tr_viewer_by_id(&next, static_cast<uint64_t>(body.i64("id", 0)));
            if (!v) return replyError(res, "Unknown viewer or invalid role", 400);
            const std::string address = v->address;
            if (!tr_access_block(&next, address.c_str(), aliasLocked(state, address).c_str(), GetTickCount64()))
                return replyError(res, "Too many blocked devices", 409);
            if (!saveBlocked(state, next)) return replyError(res, "Could not save access settings", 500);
            state.access = next;
            for (auto it = state.sessions.begin(); it != state.sessions.end();) {
                const auto* owner = tr_viewer_by_id(&state.access, it->second.viewerId);
                if (!owner || owner->role != TR_DENIED) { ++it; continue; }
                it->second.session->disconnect();
                removed.push_back(std::move(it->second.session));
                it = state.sessions.erase(it);
            }
        } else {
            expireLocked(state);
            auto role = tr_parse_role(body.str("role").c_str());
            const auto id = static_cast<uint64_t>(body.i64("id", 0));
            if (!tr_access_decide(&state.access, id, role, GetTickCount64()))
                return replyError(res, "Unknown viewer or invalid role", 400);
            for (auto it = state.sessions.begin(); it != state.sessions.end();) {
                auto& active = it->second;
                if (active.viewerId != id) { ++it; continue; }
                if (role == TR_DENIED) {
                    active.session->disconnect();
                    removed.push_back(std::move(active.session));
                    it = state.sessions.erase(it);
                } else {
                    active.session->setViewOnly(role == TR_VIEW);
                    active.session->sendMessage(role == TR_VIEW ? "access-view" : "access-control");
                    ++it;
                }
            }
        }
        lock.unlock();
        replyEmpty(res);
    });
}
} // namespace tv::host_detail
