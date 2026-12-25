#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

namespace tv {

// Encrypted requests of the Android app in the local network, where HTTP itself has no protection.
//
// Both sides have a lasting P-256 key and make a new one for every session. The QR code carries the
// fingerprint of the PC's key, so nobody in between can take its place. The fingerprint of the
// phone's key is its id, which the user allows in the Hub.
//
//   hello     phone -> PC: phone key (64) | phone session key (64)
//             PC -> phone: PC key (64) | PC session key (64) | session id (16)
//   request   phone -> PC: session id (16) | number (8) | AES-256-GCM text | tag (16)
//             PC -> phone: AES-256-GCM text | tag (16), for the same number
//
//   salt = SHA256("tailremote-link-1" | PC key | phone key | phone session key | PC session key | session id)
//   key  = HMAC(HMAC(salt, SHA256(ee) | SHA256(es) | SHA256(se)), "phone" or "host", 0x01)
//   ee, es and se are the ECDH secrets of phone session x PC session, phone session x PC, phone x PC session.
class HostLink {
public:
    static constexpr size_t kPoint = 64;   // X | Y
    static constexpr size_t kPrivate = 96; // X | Y | d
    static constexpr size_t kSession = 16;
    static constexpr size_t kTag = 16;

    struct Message {
        std::string device; // fingerprint of the phone's key
        std::string text;
        std::array<uint8_t, kSession> session{};
        uint64_t number = 0;
    };

    // Takes the key from the settings, or makes one. `created` tells that it must be saved.
    bool load(std::string& hexKey, bool& created);
    // Empty until load() succeeded.
    std::string fingerprint() const;

    // The answer to a hello, or an empty string.
    std::string hello(std::string_view body);
    // False for unknown sessions, changed or repeated requests.
    bool open(std::string_view body, Message& out);
    std::string seal(const Message& request, std::string_view text);

    // Sessions whose request proved the passcode stay when others need the space.
    void trust(const Message& request);

    // For tests: the keys of both directions from fixed values.
    static bool deriveKeys(std::string_view hostPrivate, std::string_view hostSessionPrivate, std::string_view phone,
                           std::string_view phoneSession, std::string_view session,
                           std::array<uint8_t, 32>& fromPhone, std::array<uint8_t, 32>& fromHost);
    static std::string fingerprintOf(std::string_view point);

private:
    struct Entry {
        std::array<uint8_t, kSession> id{};
        std::array<uint8_t, 32> fromPhone{};
        std::array<uint8_t, 32> fromHost{};
        std::string device;
        uint64_t highest = 0;
        uint64_t window = 0; // the 64 numbers up to `highest`
        uint64_t usedAtMs = 0;
        bool trusted = false;
    };
    Entry* findLocked(const uint8_t* id);

    static constexpr size_t kMaxSessions = 32;

    mutable std::mutex mutex_;
    std::string key_; // X | Y | d
    std::vector<Entry> sessions_;
};

} // namespace tv
