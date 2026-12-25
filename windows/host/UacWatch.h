#pragma once
#include "rtc/UacPrompt.h"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <mutex>
#include <string>

namespace tv {

// The open approval prompt as the user's other computers see it.
struct UacAsk {
    uint64_t revision = 0; // changes with every update, also across restarts of the host
    uint64_t id = 0;       // one number per prompt, so a reply cannot reach a later one
    DWORD pid = 0;
    UacPrompt prompt = UacPrompt::None;
    std::string image; // JPEG
};

// Tells waiting computers when Windows opens or closes an approval prompt.
class UacWatch {
public:
    UacWatch();

    // True while a computer waits, or asked a moment ago and is about to ask again.
    bool watched() const;

    // Called regularly with what is on screen. `capture` runs once per prompt.
    void update(UacPrompt prompt, DWORD pid, std::string (*capture)(DWORD pid));

    // Returns at once unless `seen` is the current revision. Then it waits for a change.
    // False when too many computers wait already.
    bool wait(uint64_t seen, std::chrono::milliseconds limit, const std::atomic<bool>* stop, UacAsk& out);

    // Call after a reply was typed. A prompt that is still open later gets a new revision and picture,
    // so the other computer learns that Windows did not accept the reply.
    void answered();

    UacAsk current() const;

private:
    static constexpr int kMaxWaiting = 16;

    mutable std::mutex mutex_;
    std::condition_variable changed_;
    UacAsk ask_;
    DWORD settlingPid_ = 0;
    uint64_t answeredAtMs_ = 0;
    int waiting_ = 0;
    std::atomic<uint64_t> lastAskedMs_{0};
};

} // namespace tv
