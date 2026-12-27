#pragma once
#include "HostLink.h"
#include "../../shared/viewer_access.h"
#include "DirectNetwork.h"
#include "rtc/Session.h"
#include "Tailnet.h"
#include "transfer/Transfer.h"
#include "updater/Updater.h"
#include "TailHTTP.h"
#include "SmallContainers.h"
#include "PeerPaths.h"
#include "PhoneAsks.h"
#include "Relay.h"
#include "UacWatch.h"
#include "WakeOnLAN.h"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace tv::host_detail {
using Req = http::Request;
using Res = http::Response;
struct Active {
    std::string owner, hostIP;
    uint64_t viewerId;
    std::vector<std::string> hostIPs;
    bool direct = false;
    std::shared_ptr<Session> session;
};
using SessionMap = tv::FlatMap<std::string, Active>;
struct AuthFailures {
    tv::FlatMap<std::string, std::vector<std::chrono::steady_clock::time_point>> byPeer;
    void clear() {
        byPeer.clear();
    }
};
struct LanPhone {
    std::string id;
    std::string name;
};
// A phone that shares its screen right now. Only in memory, and gone soon after the phone falls silent.
struct SharedPhone {
    std::string id;
    std::string name;
    std::string address;
    std::string code;
    int port = 0;
    uint64_t seenAtMs = 0;
};
struct HostState {
    bool test = false;
    bool physicalModes = false;
    int port = 0;
    std::string localHost;
    std::string localKey;
    std::wstring web;
    std::mutex mutex;
    std::mutex displayModeMutex;
    Tailnet net;
    DirectConfig directCfg;
    std::string directError;
    std::string lastSessionError;
    std::string lastSessionErrorCode;
    uint64_t lastSessionErrorAtMs = 0;
    std::string lastVddInstallError;
    AuthFailures authFailures;
    Rtc rtc;
    Transfer transfer;
    updater::RemoteManager updaterMgr;
    SessionMap sessions;
    tr_access access{};
    bool restorePending = false;
    UacWatch uacWatch;
    // Tailscale ids of the devices that may answer approval prompts of this PC.
    // Phones in the local network have "lan:" and the fingerprint of their key instead.
    std::vector<std::string> uacPeers;
    // Phones that used the passcode of this PC, so the Hub can offer them.
    std::vector<LanPhone> lanPhones;
    std::vector<SharedPhone> sharedPhones;
    PhoneAsks phoneAsks;
    PeerPaths peerPaths;
    NearbyDevices nearby;
    HostLink link;
    // Last time the Hub asked for the status, so an automatic update can open it again.
    std::atomic<uint64_t> hubSeenAtMs{0};
    std::optional<std::chrono::steady_clock::time_point> idleSince;
    std::function<bool(const Req&)> local;
    std::function<bool(int, int)> tailscaleProxyVerifier;
    std::function<std::vector<Display>()> available;

    // Last, so that it ends before everything it asks for.
    UdpRelays udpRelays;

    explicit HostState(std::wstring transferDir = {}) : transfer(std::move(transferDir)) {}
};
// The answer of a route, before it is written to a response.
struct Outcome {
    int status = 200;
    MutJsonDoc doc = MutJsonDoc::object();
};
struct ProgressiveDiscovery {
    std::mutex mu;
    std::condition_variable cv;
    bool running = false;
    bool finished = false;
    std::vector<TailnetPeer> partial;
    std::thread worker;
};
struct PeerNetworkInfo {
    std::string peerId;
    std::string networkPath;
};
inline PeerNetworkInfo lookupPeerNetworkInfo(const std::vector<TailnetPeer>& peers, std::string_view owner) {
    PeerNetworkInfo out;
    for (const auto& peer : peers) {
        for (const auto& ip : peer.ips) {
            if (ip == owner) {
                out.peerId = peer.id;
                if (!peer.curAddr.empty()) out.networkPath = "direct";
                else if (!peer.relay.empty()) out.networkPath = "relay:" + peer.relay;
                return out;
            }
        }
    }
    return out;
}
inline void recordSessionDiagLocked(HostState& state, const SessionDiag& d) {
    if (!d.error.empty()) {
        state.lastSessionError = d.error;
        state.lastSessionErrorCode = d.errorCode;
        state.lastSessionErrorAtMs = GetTickCount64();
    } else if (d.connectedAtMs > state.lastSessionErrorAtMs) {
        state.lastSessionError.clear();
        state.lastSessionErrorCode.clear();
    }
}
void reply(Res& res, const MutJsonDoc& body, int status = 200);
void replyEmpty(Res& res, int status = 200);
void replyError(Res& res, std::string_view msg, int status = 400);
void writeUpdateStatus(MutJsonVal out, const updater::RemoteSnapshot& s);
JsonDoc parseBody(const std::string& text);
std::string peerIP(const Req& req);
std::string directPeerIP(const Req& req);
bool isDirectCookieValid(const Req& req, const std::string& token);
void registerTailnetAuth(http::Server& server, HostState& state);
void registerDirectAuth(http::Server& srv, HostState& state);
void expireAuthFailures(HostState& state);
void registerAccessRoutes(http::Server& srv, bool direct, HostState& state);
void loadAccessSettings(HostState& state);
void loadUacPeers(HostState& state);
void registerUacRoutes(http::Server& srv, HostState& state);
Outcome waitForUac(HostState& state, uint64_t seen, uint64_t holdSeconds, const std::atomic<bool>* stop,
                   const std::function<bool()>& allowed);
Outcome answerUac(HostState& state, JsonVal body);
void writeLanList(MutJsonVal arr, const std::vector<LanInterface>& lans);
// What `POST /api/power` can do on this PC.
void writePowerActions(MutJsonVal arr);
Outcome changePower(HostState& state, JsonVal body);
Outcome systemInfo();
Outcome changeAwake(HostState& state, JsonVal body);
Outcome updateTailscale(HostState& state);
// Requests of the Android app in the local network.
void loadLink(HostState& state);
void registerLinkRoutes(http::Server& srv, HostState& state);
void registerPhoneRoutes(http::Server& srv, HostState& state);
// Without the phone that asks.
void writeSharedPhones(HostState& state, MutJsonVal arr, const std::string& except = {});
// 200, 401 or 429. Wrong passcodes count for the limit of this device.
int checkDirectToken(HostState& state, const Req& req, const std::string& token);
void writeAccessStatusLocked(HostState& state, MutJsonVal payload);
tr_viewer* viewerLocked(HostState& state, const Req& req, bool direct);
void registerSessionRoutes(http::Server& srv, bool isDirect, HostState& state);
void registerCommonRoutes(http::Server& srv, bool isDirect, HostState& state);
// The path a relayed request has on the other computer. Every other path stays as it is.
std::string withoutVia(const std::string& path);
void registerRelayRoutes(http::Server& srv, HostState& state);
void registerPathsRoute(http::Server& server, HostState& state);
void registerPeersRoute(http::Server& server, HostState& state, ProgressiveDiscovery& progDisc,
                        std::atomic<bool>& quitting, std::function<void()> onLocalRequest = {});
} // namespace tv::host_detail
