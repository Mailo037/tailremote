#include "HostLink.h"
#include <windows.h>
#include <bcrypt.h>
#include <algorithm>
#include <cstring>

namespace tv {
namespace {

using Digest = std::array<uint8_t, 32>;

UCHAR* bytes(const void* data) { return static_cast<UCHAR*>(const_cast<void*>(data)); }

bool sha256(std::string_view data, Digest& out) {
    return BCryptHash(BCRYPT_SHA256_ALG_HANDLE, nullptr, 0, bytes(data.data()), static_cast<ULONG>(data.size()),
                      out.data(), static_cast<ULONG>(out.size())) == 0;
}

bool hmac(std::string_view key, std::string_view data, Digest& out) {
    return BCryptHash(BCRYPT_HMAC_SHA256_ALG_HANDLE, bytes(key.data()), static_cast<ULONG>(key.size()),
                      bytes(data.data()), static_cast<ULONG>(data.size()), out.data(),
                      static_cast<ULONG>(out.size())) == 0;
}

std::string_view view(const Digest& d) { return {reinterpret_cast<const char*>(d.data()), d.size()}; }

struct Key {
    BCRYPT_KEY_HANDLE handle = nullptr;
    ~Key() { if (handle) BCryptDestroyKey(handle); }
};

// Windows checks on import that the point is on the curve.
bool importPoint(std::string_view point, Key& out) {
    if (point.size() != HostLink::kPoint) return false;
    std::string blob(sizeof(BCRYPT_ECCKEY_BLOB), '\0');
    const BCRYPT_ECCKEY_BLOB header{BCRYPT_ECDH_PUBLIC_P256_MAGIC, 32};
    std::memcpy(blob.data(), &header, sizeof(header));
    blob += point;
    return BCryptImportKeyPair(BCRYPT_ECDH_P256_ALG_HANDLE, nullptr, BCRYPT_ECCPUBLIC_BLOB, &out.handle,
                               bytes(blob.data()), static_cast<ULONG>(blob.size()), 0) == 0;
}

bool importPrivate(std::string_view key, Key& out) {
    if (key.size() != HostLink::kPrivate) return false;
    std::string blob(sizeof(BCRYPT_ECCKEY_BLOB), '\0');
    const BCRYPT_ECCKEY_BLOB header{BCRYPT_ECDH_PRIVATE_P256_MAGIC, 32};
    std::memcpy(blob.data(), &header, sizeof(header));
    blob += key;
    const bool ok = BCryptImportKeyPair(BCRYPT_ECDH_P256_ALG_HANDLE, nullptr, BCRYPT_ECCPRIVATE_BLOB, &out.handle,
                                        bytes(blob.data()), static_cast<ULONG>(blob.size()), 0) == 0;
    SecureZeroMemory(blob.data(), blob.size());
    return ok;
}

std::string newKey() {
    Key key;
    if (BCryptGenerateKeyPair(BCRYPT_ECDH_P256_ALG_HANDLE, &key.handle, 256, 0) != 0 ||
        BCryptFinalizeKeyPair(key.handle, 0) != 0) return {};
    std::string blob(sizeof(BCRYPT_ECCKEY_BLOB) + HostLink::kPrivate, '\0');
    ULONG size = 0;
    if (BCryptExportKey(key.handle, nullptr, BCRYPT_ECCPRIVATE_BLOB, bytes(blob.data()),
                        static_cast<ULONG>(blob.size()), &size, 0) != 0 || size != blob.size()) return {};
    std::string out = blob.substr(sizeof(BCRYPT_ECCKEY_BLOB));
    SecureZeroMemory(blob.data(), blob.size());
    return out;
}

// SHA-256 of the shared secret, which Windows does not give out itself.
bool agree(const Key& own, const Key& other, Digest& out) {
    BCRYPT_SECRET_HANDLE secret = nullptr;
    if (BCryptSecretAgreement(own.handle, other.handle, &secret, 0) != 0) return false;
    wchar_t hash[] = BCRYPT_SHA256_ALGORITHM;
    BCryptBuffer buffer{sizeof(hash), KDF_HASH_ALGORITHM, hash};
    BCryptBufferDesc params{BCRYPTBUFFER_VERSION, 1, &buffer};
    ULONG size = 0;
    const bool ok = BCryptDeriveKey(secret, BCRYPT_KDF_HASH, &params, out.data(), static_cast<ULONG>(out.size()),
                                    &size, 0) == 0 && size == out.size();
    BCryptDestroySecret(secret);
    return ok;
}

struct Frame {
    std::array<uint8_t, 12> nonce{};
    std::array<uint8_t, HostLink::kSession + 8> data{};
};

Frame frame(const std::array<uint8_t, HostLink::kSession>& session, uint64_t number) {
    Frame out;
    std::copy(session.begin(), session.end(), out.data.begin());
    for (int i = 0; i < 8; ++i) {
        const auto b = static_cast<uint8_t>(number >> (56 - 8 * i));
        out.data[HostLink::kSession + i] = b;
        out.nonce[4 + i] = b;
    }
    return out;
}

// Encrypts or decrypts `text`. The tag is written or checked.
bool gcm(const Digest& secret, Frame head, std::string_view text, uint8_t* tag, bool encrypt, std::string& out) {
    Key key;
    if (BCryptGenerateSymmetricKey(BCRYPT_AES_GCM_ALG_HANDLE, &key.handle, nullptr, 0, bytes(secret.data()),
                                   static_cast<ULONG>(secret.size()), 0) != 0) return false;
    BCRYPT_AUTHENTICATED_CIPHER_MODE_INFO info;
    BCRYPT_INIT_AUTH_MODE_INFO(info);
    info.pbNonce = head.nonce.data();
    info.cbNonce = static_cast<ULONG>(head.nonce.size());
    info.pbAuthData = head.data.data();
    info.cbAuthData = static_cast<ULONG>(head.data.size());
    info.pbTag = tag;
    info.cbTag = HostLink::kTag;
    out.assign(text.size(), '\0');
    ULONG size = 0;
    const auto run = encrypt ? BCryptEncrypt : BCryptDecrypt;
    return run(key.handle, bytes(text.data()), static_cast<ULONG>(text.size()), &info, nullptr, 0, bytes(out.data()),
               static_cast<ULONG>(out.size()), &size, 0) == 0 && size == out.size();
}

int hexDigit(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    return c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1;
}

std::string fromHex(std::string_view text) {
    std::string out;
    if (text.size() % 2) return out;
    for (size_t i = 0; i < text.size(); i += 2) {
        const int high = hexDigit(text[i]), low = hexDigit(text[i + 1]);
        if (high < 0 || low < 0) return {};
        out.push_back(static_cast<char>(high << 4 | low));
    }
    return out;
}

std::string toHex(std::string_view data) {
    std::string out;
    for (const char c : data) {
        out.push_back("0123456789abcdef"[static_cast<uint8_t>(c) >> 4]);
        out.push_back("0123456789abcdef"[static_cast<uint8_t>(c) & 15]);
    }
    return out;
}
} // namespace

std::string HostLink::fingerprintOf(std::string_view point) {
    Digest hash;
    if (point.size() != kPoint || !sha256(point, hash)) return {};
    // 160 bits in the alphabet of the passcode, which keeps the QR code small.
    std::string out;
    uint32_t bits = 0;
    int have = 0;
    for (size_t i = 0; i < 20; ++i) {
        bits = bits << 8 | hash[i];
        for (have += 8; have >= 5; have -= 5) out.push_back("0123456789ABCDEFGHJKMNPQRSTVWXYZ"[bits >> (have - 5) & 31]);
    }
    return out;
}

bool HostLink::deriveKeys(std::string_view hostPrivate, std::string_view hostSessionPrivate, std::string_view phone,
                          std::string_view phoneSession, std::string_view session, Digest& fromPhone,
                          Digest& fromHost) {
    Key own, ownSession, other, otherSession;
    if (!importPrivate(hostPrivate, own) || !importPrivate(hostSessionPrivate, ownSession) ||
        !importPoint(phone, other) || !importPoint(phoneSession, otherSession)) return false;
    Digest ee, es, se, salt, root;
    if (!agree(ownSession, otherSession, ee) || !agree(own, otherSession, es) || !agree(ownSession, other, se))
        return false;
    std::string transcript = "tailremote-link-1";
    transcript.append(hostPrivate.substr(0, kPoint)).append(phone).append(phoneSession)
        .append(hostSessionPrivate.substr(0, kPoint)).append(session);
    std::string secrets = std::string(view(ee)) + std::string(view(es)) + std::string(view(se));
    const bool ok = sha256(transcript, salt) && hmac(view(salt), secrets, root) &&
                    hmac(view(root), "phone\x01", fromPhone) && hmac(view(root), "host\x01", fromHost);
    SecureZeroMemory(secrets.data(), secrets.size());
    return ok;
}

bool HostLink::load(std::string& hexKey, bool& created) {
    created = false;
    std::string key = fromHex(hexKey);
    Key check;
    if (!importPrivate(key, check)) {
        key = newKey();
        if (key.empty()) return false;
        hexKey = toHex(key);
        created = true;
    }
    std::lock_guard lock(mutex_);
    key_ = std::move(key);
    sessions_.clear();
    return true;
}

std::string HostLink::fingerprint() const {
    std::lock_guard lock(mutex_);
    return key_.empty() ? std::string() : fingerprintOf(std::string_view(key_).substr(0, kPoint));
}

std::string HostLink::hello(std::string_view body) {
    if (body.size() != 2 * kPoint) return {};
    std::string own;
    {
        std::lock_guard lock(mutex_);
        own = key_;
    }
    if (own.empty()) return {};
    const auto phone = body.substr(0, kPoint);
    std::string session = newKey();
    Entry entry;
    if (session.empty() || BCryptGenRandom(nullptr, entry.id.data(), kSession, BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0)
        return {};
    const std::string id(reinterpret_cast<const char*>(entry.id.data()), kSession);
    const bool ok = deriveKeys(own, session, phone, body.substr(kPoint), id, entry.fromPhone, entry.fromHost);
    std::string answer = own.substr(0, kPoint) + session.substr(0, kPoint) + id;
    SecureZeroMemory(own.data(), own.size());
    SecureZeroMemory(session.data(), session.size());
    if (!ok) return {};
    entry.device = fingerprintOf(phone);
    entry.usedAtMs = GetTickCount64();

    std::lock_guard lock(mutex_);
    if (sessions_.size() >= kMaxSessions) {
        // Anyone can say hello, so sessions that proved nothing go first.
        sessions_.erase(std::min_element(sessions_.begin(), sessions_.end(), [](const Entry& a, const Entry& b) {
            return a.trusted != b.trusted ? !a.trusted : a.usedAtMs < b.usedAtMs;
        }));
    }
    sessions_.push_back(std::move(entry));
    return answer;
}

HostLink::Entry* HostLink::findLocked(const uint8_t* id) {
    for (auto& entry : sessions_)
        if (std::memcmp(entry.id.data(), id, kSession) == 0) return &entry;
    return nullptr;
}

bool HostLink::open(std::string_view body, Message& out) {
    if (body.size() < kSession + 8 + kTag) return false;
    const auto* raw = reinterpret_cast<const uint8_t*>(body.data());
    uint64_t number = 0;
    for (int i = 0; i < 8; ++i) number = number << 8 | raw[kSession + i];
    std::array<uint8_t, kTag> tag;
    std::memcpy(tag.data(), raw + body.size() - kTag, kTag);
    const auto text = body.substr(kSession + 8, body.size() - kSession - 8 - kTag);

    std::lock_guard lock(mutex_);
    Entry* entry = findLocked(raw);
    if (!entry || !number) return false;
    if (number <= entry->highest &&
        (entry->highest - number >= 64 || entry->window >> (entry->highest - number) & 1)) return false;
    std::copy(entry->id.begin(), entry->id.end(), out.session.begin());
    if (!gcm(entry->fromPhone, frame(entry->id, number), text, tag.data(), false, out.text)) return false;
    // Only now is it certain that the number came from the phone.
    if (number > entry->highest) {
        const uint64_t step = number - entry->highest;
        entry->window = step < 64 ? entry->window << step : 0;
        entry->highest = number;
    }
    entry->window |= uint64_t{1} << (entry->highest - number);
    entry->usedAtMs = GetTickCount64();
    out.device = entry->device;
    out.number = number;
    return true;
}

std::string HostLink::seal(const Message& request, std::string_view text) {
    Digest key;
    {
        std::lock_guard lock(mutex_);
        const Entry* entry = findLocked(request.session.data());
        if (!entry) return {};
        key = entry->fromHost;
    }
    std::array<uint8_t, kTag> tag{};
    std::string out;
    if (!gcm(key, frame(request.session, request.number), text, tag.data(), true, out)) return {};
    out.append(reinterpret_cast<const char*>(tag.data()), kTag);
    return out;
}

void HostLink::trust(const Message& request) {
    std::lock_guard lock(mutex_);
    if (Entry* entry = findLocked(request.session.data())) entry->trusted = true;
}

} // namespace tv
