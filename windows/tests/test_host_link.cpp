#include <winsock2.h>
#include <ws2tcpip.h>
#include "HostInternal.h"
#include <bcrypt.h>

#include <cstdio>
#include <cstdlib>
#include <cstring>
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

using Digest = std::array<uint8_t, 32>;

constexpr const char* kToken = "A3K9M7";

std::string fromHex(std::string_view text) {
    std::string out;
    for (size_t i = 0; i < text.size(); i += 2)
        out.push_back(static_cast<char>(std::strtoul(std::string(text.substr(i, 2)).c_str(), nullptr, 16)));
    return out;
}

std::string text(const Digest& d) { return {reinterpret_cast<const char*>(d.data()), d.size()}; }
UCHAR* bytes(const std::string& s) { return reinterpret_cast<UCHAR*>(const_cast<char*>(s.data())); }

Digest hash(BCRYPT_ALG_HANDLE alg, const std::string& key, const std::string& data) {
    Digest out;
    CHECK(BCryptHash(alg, key.empty() ? nullptr : bytes(key), static_cast<ULONG>(key.size()), bytes(data),
                     static_cast<ULONG>(data.size()), out.data(), 32) == 0);
    return out;
}

// Values made with another implementation (OpenSSL through Node.js).
void testVectors() {
    const std::string pc = fromHex(
        "d60cff3495fa8f493fc901e7a994e1ee0aaeae9a2e7fb476c570b148b0f154e5be0844cfae40e6b597ec9af2ea8fe76c1a07b3df958a0238"
        "72aee7133e748d16d8463bd3ba4b10e5916f65fa7b0c1f9f91f67ca40cc25b48810fb2f5a3340488");
    const std::string pcSession = fromHex(
        "7b49152cf4c3f3a5af0424ef48e2df2b2e4bc7949ce009d2b2e64b7cc2b9336195b5ff4589b38acfddbcaf883392d4895f9988c241e4fc91"
        "76525b2a75fb48109b33bf5f7c44bddc63f2df357e4e9ff3ccaf3e219028109d3d6b2abb7cefc966");
    const std::string phone = fromHex(
        "0074a11a8236dc999d980abbc86df228595cdbb1f75ffdde568c88e560b28d7bf854b4c35a7ccc8f29bb05e89a6c1a30535efcc7b6fd9e31"
        "08a15e198bad10c4");
    const std::string phoneSession = fromHex(
        "671eda63789a5057573fc5049aa62cd2d899197e661f850fdd52f0f130dacd98f7abae1e4377d9a67869cbe48aeb619ac33773a027b2fba1"
        "a1c5176c6913900e");
    const std::string session = fromHex("000102030405060708090a0b0c0d0e0f");
    Digest fromPhone, fromHost;
    CHECK(HostLink::deriveKeys(pc, pcSession, phone, phoneSession, session, fromPhone, fromHost));
    CHECK(text(fromPhone) == fromHex("41fc51ca8ece3710207f3b2f10ca2521beffdc532006534e2a39a073a7485a7c"));
    CHECK(text(fromHost) == fromHex("8f182af0eee75ff682f1d76db1e2e10d8f63df6e3c6cae5c85b281d5e03a0b86"));
    CHECK(HostLink::fingerprintOf(pc.substr(0, 64)) == "TGSYG3R9W3KRC87T5QPRKVV130VJAD2Z");
    CHECK(HostLink::fingerprintOf(phone) == "SSWVZHPCVGZPBS6ST2N3NJPA59G55EB5");

    // A point that is not on the curve could give away the PC's key.
    std::string wrong = phone;
    wrong[63] ^= 1;
    CHECK(!HostLink::deriveKeys(pc, pcSession, wrong, phoneSession, session, fromPhone, fromHost));
}

struct Reply {
    int status = 0;
    std::string head, body;
};

Reply ask(int port, const std::string& method, const std::string& path, const std::string& body = {}) {
    SOCKET fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<uint16_t>(port));
    inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
    CHECK(connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) == 0);
    const std::string request = method + " " + path + " HTTP/1.1\r\nHost: 127.0.0.1:" + std::to_string(port) +
                                "\r\nConnection: close\r\nContent-Length: " + std::to_string(body.size()) +
                                "\r\n\r\n" + body;
    CHECK(send(fd, request.data(), static_cast<int>(request.size()), 0) == static_cast<int>(request.size()));
    std::string raw;
    char buf[4096];
    for (int n; (n = recv(fd, buf, sizeof(buf), 0)) > 0;) raw.append(buf, static_cast<size_t>(n));
    closesocket(fd);
    Reply out;
    const size_t end = raw.find("\r\n\r\n");
    if (end == std::string::npos) return out;
    out.status = std::atoi(raw.c_str() + raw.find(' ') + 1);
    out.head = raw.substr(0, end);
    out.body = raw.substr(end + 4);
    return out;
}

// The part of the Android app.
class Phone {
public:
    explicit Phone(int port) : port_(port), key_(newKey()) {}
    ~Phone() { BCryptDestroyKey(key_); }

    std::string id() const { return "lan:" + HostLink::fingerprintOf(point(key_)); }

    void hello(const std::string& fingerprint) {
        const BCRYPT_KEY_HANDLE session = newKey();
        const Reply reply = ask(port_, "POST", "/api/link/hello", point(key_) + point(session));
        CHECK(reply.status == 200 && reply.body.size() == 144);
        const std::string pc = reply.body.substr(0, 64), pcSession = reply.body.substr(64, 64);
        CHECK(HostLink::fingerprintOf(pc) == fingerprint);
        id_ = reply.body.substr(128);
        const Digest salt = hash(BCRYPT_SHA256_ALG_HANDLE, {},
                                 "tailremote-link-1" + pc + point(key_) + point(session) + pcSession + id_);
        const Digest root = hash(BCRYPT_HMAC_SHA256_ALG_HANDLE, text(salt),
                                 agree(session, pcSession) + agree(session, pc) + agree(key_, pcSession));
        send_ = hash(BCRYPT_HMAC_SHA256_ALG_HANDLE, text(root), "phone\x01");
        receive_ = hash(BCRYPT_HMAC_SHA256_ALG_HANDLE, text(root), "host\x01");
        BCryptDestroyKey(session);
        number_ = 0;
    }

    std::string message(const std::string& json) {
        ++number_;
        std::string tag(16, '\0'), out;
        CHECK(gcm(send_, json, tag, true, out));
        return head() + out + tag;
    }

    // The inner answer.
    JsonDoc open(const Reply& reply) {
        CHECK(reply.status == 200 && reply.body.size() > 16);
        std::string tag = reply.body.substr(reply.body.size() - 16), out;
        CHECK(gcm(receive_, reply.body.substr(0, reply.body.size() - 16), tag, false, out));
        return JsonDoc::parse(out);
    }

    JsonDoc request(const std::string& action, const std::string& more = {}, const std::string& token = kToken) {
        return open(ask(port_, "POST", "/api/link",
                        message("{\"token\":\"" + token + "\",\"name\":\"Pixel\",\"action\":\"" + action + "\"" + more + "}")));
    }

private:
    static BCRYPT_KEY_HANDLE newKey() {
        BCRYPT_KEY_HANDLE key = nullptr;
        CHECK(BCryptGenerateKeyPair(BCRYPT_ECDH_P256_ALG_HANDLE, &key, 256, 0) == 0 && BCryptFinalizeKeyPair(key, 0) == 0);
        return key;
    }
    static std::string point(BCRYPT_KEY_HANDLE key) {
        std::string blob(sizeof(BCRYPT_ECCKEY_BLOB) + 64, '\0');
        ULONG size = 0;
        CHECK(BCryptExportKey(key, nullptr, BCRYPT_ECCPUBLIC_BLOB, bytes(blob), static_cast<ULONG>(blob.size()), &size, 0) == 0);
        return blob.substr(sizeof(BCRYPT_ECCKEY_BLOB));
    }
    static std::string agree(BCRYPT_KEY_HANDLE own, const std::string& other) {
        const BCRYPT_ECCKEY_BLOB header{BCRYPT_ECDH_PUBLIC_P256_MAGIC, 32};
        const std::string blob = std::string(reinterpret_cast<const char*>(&header), sizeof(header)) + other;
        BCRYPT_KEY_HANDLE key = nullptr;
        BCRYPT_SECRET_HANDLE secret = nullptr;
        CHECK(BCryptImportKeyPair(BCRYPT_ECDH_P256_ALG_HANDLE, nullptr, BCRYPT_ECCPUBLIC_BLOB, &key, bytes(blob),
                                  static_cast<ULONG>(blob.size()), 0) == 0);
        CHECK(BCryptSecretAgreement(own, key, &secret, 0) == 0);
        std::string raw(32, '\0');
        ULONG size = 0;
        CHECK(BCryptDeriveKey(secret, BCRYPT_KDF_RAW_SECRET, nullptr, bytes(raw), 32, &size, 0) == 0 && size == 32);
        BCryptDestroySecret(secret);
        BCryptDestroyKey(key);
        // Windows gives the number in little endian.
        return text(hash(BCRYPT_SHA256_ALG_HANDLE, {}, std::string(raw.rbegin(), raw.rend())));
    }
    std::string head() const {
        std::string out = id_;
        for (int i = 7; i >= 0; --i) out.push_back(static_cast<char>(number_ >> (8 * i)));
        return out;
    }
    bool gcm(const Digest& secret, const std::string& in, std::string& tag, bool encrypt, std::string& out) const {
        BCRYPT_KEY_HANDLE key = nullptr;
        CHECK(BCryptGenerateSymmetricKey(BCRYPT_AES_GCM_ALG_HANDLE, &key, nullptr, 0, const_cast<UCHAR*>(secret.data()), 32, 0) == 0);
        const std::string data = head(), nonce = std::string(4, '\0') + data.substr(16);
        BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info;
        BCRYPT_INIT_AUTH_MODE_INFO(info);
        info.pbNonce = bytes(nonce);
        info.cbNonce = 12;
        info.pbAuthData = bytes(data);
        info.cbAuthData = 24;
        info.pbTag = bytes(tag);
        info.cbTag = 16;
        out.assign(in.size(), '\0');
        ULONG size = 0;
        const auto run = encrypt ? BCryptEncrypt : BCryptDecrypt;
        const bool ok = run(key, bytes(in), static_cast<ULONG>(in.size()), &info, nullptr, 0, bytes(out),
                            static_cast<ULONG>(out.size()), &size, 0) == 0;
        BCryptDestroyKey(key);
        return ok;
    }

    int port_;
    BCRYPT_KEY_HANDLE key_;
    std::string id_;
    Digest send_{}, receive_{};
    uint64_t number_ = 0;
};

void testPhoneAsks() {
    PhoneAsks asks(std::chrono::milliseconds(400));
    const uint64_t first = asks.ask("a"), second = asks.ask("a");
    // A new question replaces the older one, and a cancelled one tells the phone at once.
    CHECK(second > first && asks.state(first) == PhoneAskState::Gone);
    uint64_t open = 0;
    CHECK(asks.wait("a", 0, std::chrono::seconds(5), nullptr, open) && open == second);
    asks.cancel(second);
    CHECK(asks.wait("a", second, std::chrono::seconds(5), nullptr, open) && !open);
    // It ends by itself, also for a phone that waits.
    const uint64_t third = asks.ask("a");
    const uint64_t started = GetTickCount64();
    CHECK(asks.wait("a", third, std::chrono::seconds(5), nullptr, open) && !open);
    CHECK(GetTickCount64() - started < 2000 && asks.state(third) == PhoneAskState::Gone);
    asks.decline("a", third);
    CHECK(asks.state(third) == PhoneAskState::Gone);
}

int code(const JsonDoc& doc) { return doc.root().i32("status"); }

void testRoutes() {
    HostState state;
    state.test = true;
    state.directCfg.enabled = true;
    state.directCfg.token = kToken;
    std::string saved;
    bool created = false;
    CHECK(state.link.fingerprint().empty() && state.link.hello(std::string(128, 'x')).empty());
    CHECK(state.link.load(saved, created) && created && saved.size() == 192);
    const std::string fingerprint = state.link.fingerprint();
    // The key stays the same after a restart, otherwise every phone would have to scan again.
    CHECK(state.link.load(saved, created) && !created && state.link.fingerprint() == fingerprint);
    CHECK(fingerprint.size() == 32);
    CHECK(directQRURL("192.168.1.42", 7444, kToken, fingerprint) == "HTTP://192.168.1.42:7444/T/A3K9M7." + fingerprint);
    CHECK(directQRURL("192.168.1.42", 7444, kToken) == "HTTP://192.168.1.42:7444/T/A3K9M7");

    http::Server srv;
    const int port = srv.bind_to_any_port("127.0.0.1");
    CHECK(port > 0);
    registerDirectAuth(srv, state);
    registerAccessRoutes(srv, true, state);
    registerLinkRoutes(srv, state);
    std::thread serving([&] { srv.listen_after_bind(); });

    // A browser can open the QR code as well.
    const Reply opened = ask(port, "GET", "/T/" + std::string(kToken) + "." + fingerprint);
    CHECK(opened.status == 302 && opened.head.find("Set-Cookie") != std::string::npos);
    CHECK(ask(port, "GET", "/T/WRONG1." + fingerprint).head.find("Set-Cookie") == std::string::npos);

    CHECK(ask(port, "POST", "/api/link/hello", "short").status == 400);
    CHECK(ask(port, "POST", "/api/link/hello", std::string(128, '\1')).status == 400);
    CHECK(ask(port, "POST", "/api/link", std::string(60, '\1')).status == 401);
    CHECK(ask(port, "POST", "/api/link").status == 401);
    CHECK(ask(port, "GET", "/api/uac").status == 401);

    Phone phone(port);
    phone.hello(fingerprint);
    const JsonDoc wrong = phone.request("status", {}, "B3K9M7");
    CHECK(code(wrong) == 401 && wrong.root()["body"].str("code") == "wrong-passcode");
    CHECK(state.lanPhones.empty());

    const JsonDoc status = phone.request("status");
    CHECK(code(status) == 200 && status.root()["body"].str("platform") == "windows");
    CHECK(!status.root()["body"]["update"].str("current").empty());
    CHECK(status.root()["body"]["lan"].isArray() && status.root()["body"]["power"].isArray());

    // The passcode opens sessions. Prompts and updates also need the user's consent.
    for (const char* action : {"uac", "answer", "check", "install", "power"}) {
        const JsonDoc refused = phone.request(action, ",\"id\":\"1\",\"allow\":true");
        CHECK(code(refused) == 403 && refused.root()["body"].str("code") == "uac-not-allowed");
    }
    CHECK(!state.uacWatch.watched());
    CHECK(state.lanPhones.size() == 1 && state.lanPhones[0].id == phone.id() && state.lanPhones[0].name == "Pixel");

    {
        std::lock_guard lock(state.mutex);
        state.uacPeers = {phone.id()};
    }
    Phone other(port);
    other.hello(fingerprint);

    // The PC asks the phone for its screen. Only that phone hears about it, and no consent in the Hub is needed.
    const auto asked = [](const JsonDoc& doc) { return doc.root()["body"].str("ask"); };
    CHECK(code(other.request("asks")) == 200 && asked(other.request("asks")).empty());
    uint64_t question = 0;
    std::thread asker([&] { Sleep(300); question = state.phoneAsks.ask(phone.id()); });
    const uint64_t askedAt = GetTickCount64();
    const std::string heard = asked(phone.request("asks", ",\"hold\":20"));
    asker.join();
    CHECK(question && heard == std::to_string(question) && GetTickCount64() - askedAt < 5000);
    CHECK(state.phoneAsks.state(question) == PhoneAskState::Waiting);
    CHECK(asked(phone.request("asks", ",\"seen\":\"" + heard + "\"")) == heard);
    CHECK(state.phoneAsks.state(question) == PhoneAskState::Seen);
    CHECK(asked(other.request("asks")).empty());
    CHECK(code(other.request("decline", ",\"ask\":\"" + heard + "\"")) == 200);
    CHECK(state.phoneAsks.state(question) == PhoneAskState::Seen);
    CHECK(code(phone.request("decline", ",\"ask\":\"" + heard + "\"")) == 200);
    CHECK(state.phoneAsks.state(question) == PhoneAskState::Declined);
    CHECK(asked(phone.request("asks")).empty());
    question = state.phoneAsks.ask(phone.id());
    CHECK(code(phone.request("share", ",\"port\":7444,\"code\":\"A3K9M7\"")) == 200);
    CHECK(state.phoneAsks.state(question) == PhoneAskState::Sharing);
    CHECK(code(phone.request("share", ",\"port\":0")) == 200);
    CHECK(code(other.request("uac")) == 403);

    const JsonDoc idle = phone.request("uac", ",\"hold\":5");
    CHECK(code(idle) == 200 && idle.root()["body"].str("prompt") == "none");
    std::thread opener([&] {
        Sleep(300);
        for (int i = 0; i < 2; ++i) state.uacWatch.update(UacPrompt::Credentials, 7, [](DWORD) { return std::string("jpg"); });
    });
    const uint64_t started = GetTickCount64();
    const JsonDoc prompt = phone.request("uac", ",\"hold\":20,\"seen\":\"" + idle.root()["body"].str("revision") + "\"");
    opener.join();
    CHECK(code(prompt) == 200 && GetTickCount64() - started < 5000);
    CHECK(prompt.root()["body"].str("prompt") == "credentials" && prompt.root()["body"].str("image") == "anBn");
    CHECK(code(phone.request("answer", ",\"id\":\"1\",\"allow\":true,\"code\":\"x\"")) == 409);
    CHECK(code(phone.request("answer", ",\"id\":\"1\"")) == 400);
    CHECK(code(phone.request("install")) == 409);
    CHECK(code(phone.request("format")) == 400);
    // state.test keeps this PC on.
    CHECK(code(phone.request("power", ",\"power\":{\"action\":\"sleep\"}")) == 200);
    CHECK(code(phone.request("power", ",\"power\":{\"action\":\"restart\"}")) == 400);
    CHECK(code(phone.request("power")) == 400);

    // Nobody can send a recorded message again, or change one.
    const std::string once = phone.message("{\"token\":\"A3K9M7\",\"action\":\"status\"}");
    std::string changed = once;
    changed[30] ^= 1;
    CHECK(ask(port, "POST", "/api/link", changed).status == 401);
    CHECK(code(phone.open(ask(port, "POST", "/api/link", once))) == 200);
    CHECK(ask(port, "POST", "/api/link", once).status == 401);
    // Messages may overtake each other.
    const std::string first = phone.message("{\"token\":\"A3K9M7\",\"action\":\"status\"}");
    CHECK(code(phone.request("status")) == 200);
    CHECK(ask(port, "POST", "/api/link", first).status == 200);
    CHECK(ask(port, "POST", "/api/link", first).status == 401);

    // Strangers who only say hello do not push out a phone that knows the passcode.
    for (int i = 0; i < 40; ++i) other.hello(fingerprint);
    CHECK(code(phone.request("status")) == 200);

    // A new passcode ends a request that still waits.
    std::thread rotate([&] {
        Sleep(300);
        {
            std::lock_guard lock(state.mutex);
            state.directCfg.token = "B4M7N9";
        }
        state.uacWatch.update(UacPrompt::None, 0, {});
    });
    CHECK(code(phone.request("uac", ",\"hold\":20,\"seen\":\"" + prompt.root()["body"].str("revision") + "\"")) == 403);
    rotate.join();
    CHECK(code(phone.request("status")) == 401);
    CHECK(code(phone.request("status", {}, "B4M7N9")) == 200);

    {
        std::lock_guard lock(state.mutex);
        CHECK(tr_access_block(&state.access, "127.0.0.1", "", 0));
    }
    CHECK(code(phone.request("status", {}, "B4M7N9")) == 403);

    srv.stop();
    serving.join();
}

} // namespace

int main() {
    testVectors();
    testPhoneAsks();
    testRoutes();
    std::puts("test_host_link: OK");
    return 0;
}
